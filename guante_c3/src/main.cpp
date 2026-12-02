#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <Wire.h>
#include "config.h"
#include "protocolo.h"
#include "mpu6050_min.h"
#include "pantalla.h"

struct Dedo {
  uint8_t pin;
  bool estable;
  bool crudo;
  uint32_t t;
};

Dedo dedos[4] = {{PIN_INDICE}, {PIN_MEDIO}, {PIN_ANULAR}, {PIN_MENIQUE}};
const char *nombres[4] = {"indice", "medio", "anular", "menique"};

Mpu6050 imu;
const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

bool avance = false;
uint8_t velocidad = 1;
int8_t giro = 0;
float cero = 0;
float inclinacion = 0;

portMUX_TYPE muxEstado = portMUX_INITIALIZER_UNLOCKED;
PaqueteEstado estadoRx = {};
volatile uint32_t estadoUltimo = 0;
volatile uint32_t estadoCuenta = 0;
uint16_t eco = 0;
uint32_t pingHasta = 0;

void alRecibir(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(PaqueteEstado) || data[0] != SB_MAGIC || data[1] != SB_PKT_ESTADO) return;
  portENTER_CRITICAL(&muxEstado);
  memcpy(&estadoRx, data, sizeof estadoRx);
  estadoUltimo = millis();
  estadoCuenta = estadoCuenta + 1;
  portEXIT_CRITICAL(&muxEstado);
}

bool flancoSubida(Dedo &d) {
  bool lectura = digitalRead(d.pin);
  uint32_t ahora = millis();
  if (lectura != d.crudo) {
    d.crudo = lectura;
    d.t = ahora;
  }
  if (d.crudo != d.estable && ahora - d.t >= ANTIRREBOTE_MS) {
    d.estable = d.crudo;
    return d.estable;
  }
  return false;
}

uint8_t mascaraDedos() {
  uint8_t m = 0;
  for (int i = 0; i < 4; i++)
    if (dedos[i].estable) m |= 1 << i;
  return m;
}

float leerInclinacion() { return GIRO_USA_ROLL ? imu.roll : imu.pitch; }

void calibrar() {
  pantallaMensaje("Calibrando", "Deja la mano plana");
  float suma = 0;
  int n = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < 1200) {
    if (imu.actualizar()) {
      suma += leerInclinacion();
      n++;
    }
    delay(10);
  }
  cero = n ? suma / n : 0;
  Serial.printf("Cero de inclinacion: %.1f grados (%d muestras)\n", cero, n);
}

void iniciarEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(SB_CANAL, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_ps(WIFI_PS_NONE);
  // SuperMini: con potencia alta la antena suele fallar
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW ERROR");
    return;
  }
  esp_now_register_recv_cb(alRecibir);
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, BROADCAST, 6);
  p.channel = SB_CANAL;
  p.ifidx = WIFI_IF_STA;
  p.encrypt = false;
  esp_now_add_peer(&p);
  Serial.printf("ESP-NOW listo en canal %d, MAC %s\n", SB_CANAL, WiFi.macAddress().c_str());
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n== Spin Ball guante: prueba de gestos ==");

  for (auto &d : dedos) {
    pinMode(d.pin, INPUT_PULLDOWN);
    d.estable = d.crudo = digitalRead(d.pin);
  }

  pantallaIniciar();
  pantallaMensaje("Spin Ball", "Guante");

  Wire.begin(PIN_MPU_SDA, PIN_MPU_SCL, 400000);
  bool mpu = imu.begin(Wire);
  Serial.printf("MPU6050: %s (WHO_AM_I 0x%02X)\n", mpu ? "ok" : "no responde", imu.id);
  if (!mpu) {
    pantallaMensaje("MPU6050", "no responde");
    delay(1500);
  }

  iniciarEspNow();
  calibrar();
}

void loop() {
  static uint32_t tImu = 0, tEnvio = 0, tPantalla = 0, tLog = 0;
  static uint32_t seq = 0;
  uint32_t ahora = millis();

  for (int i = 0; i < 4; i++) {
    if (!flancoSubida(dedos[i])) continue;
    Serial.printf("Dedo %s\n", nombres[i]);
    if (i == 0) {
      avance = !avance;
    } else {
      velocidad = i;
    }
  }

  if (ahora - tImu >= 10) {
    tImu = ahora;
    if (imu.actualizar()) {
      inclinacion = (leerInclinacion() - cero) * GIRO_SIGNO;
      float a = fabsf(inclinacion);
      float g = a < GIRO_ZONA_MUERTA ? 0 : (a - GIRO_ZONA_MUERTA) / (GIRO_MAXIMO - GIRO_ZONA_MUERTA) * 100;
      g = min(g, 100.0f);
      giro = (int8_t)(inclinacion < 0 ? -g : g);
    }
  }

  PaqueteEstado e;
  uint32_t ultimo, cuenta;
  portENTER_CRITICAL(&muxEstado);
  e = estadoRx;
  ultimo = estadoUltimo;
  cuenta = estadoCuenta;
  portEXIT_CRITICAL(&muxEstado);
  bool enlace = cuenta > 0 && ahora - ultimo < ENLACE_TIMEOUT_MS;
  if (enlace && e.ping != eco) {
    eco = e.ping;
    pingHasta = ahora + 1000;
    Serial.printf("Ping web %u\n", eco);
  }

  if (ahora - tEnvio >= ENVIO_MS) {
    tEnvio = ahora;
    PaqueteGuante p = {};
    p.magic = SB_MAGIC;
    p.tipo = SB_PKT_GUANTE;
    p.seq = seq++;
    p.dedos = mascaraDedos();
    p.avance = avance;
    p.velocidad = velocidad;
    p.giro = giro;
    p.pitch = imu.pitch * 10;
    p.roll = imu.roll * 10;
    p.eco = eco;
    esp_now_send(BROADCAST, (uint8_t *)&p, sizeof p);
  }

  if (ahora - tPantalla >= PANTALLA_MS) {
    tPantalla = ahora;
    Vista v;
    v.avance = avance;
    v.velocidad = velocidad;
    v.giro = giro;
    v.dedos = mascaraDedos();
    v.enlace = enlace;
    v.fuenteGuante = e.fuente == 1;
    v.confirmado = enlace && e.fuente == 1 && e.avance == avance && e.velocidad == velocidad;
    v.rssi = e.rssi;
    v.bateriaRobot = e.bateria_mv / 1000.0f;
    v.levantado = enlace && e.levantado;
    v.ping = ahora < pingHasta;
    pantallaDibujar(v);
  }

  if (ahora - tLog >= 1000) {
    tLog = ahora;
    Serial.printf("dedos=%X avance=%d vel=%u giro=%d incl=%.1f enlace=%d\n", mascaraDedos(), avance, velocidad, giro,
                  inclinacion, enlace);
  }
}
