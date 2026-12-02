#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <Wire.h>
#include <LittleFS.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "config.h"
#include "protocolo.h"
#include "mpu6050_min.h"
#include "motores.h"
#include "dfplayer.h"
#include "camara.h"
#include "ojos.h"

enum Fuente : uint8_t { FUENTE_WEB = 0, FUENTE_GUANTE = 1 };

AsyncWebServer servidor(80);
AsyncWebSocket ws("/ws");
Mpu6050 imu;
DFPlayer df;
bool fsOk = false;

volatile uint8_t fuente = FUENTE_WEB;
volatile int16_t webA = 0, webB = 0;
volatile uint32_t webUltimo = 0;
volatile bool pedirSecuencia = false;

portMUX_TYPE muxGuante = portMUX_INITIALIZER_UNLOCKED;
PaqueteGuante guanteRx = {};
uint8_t macRx[6] = {0};
volatile uint32_t guanteUltimo = 0;
volatile uint32_t guanteCuenta = 0;
volatile int8_t guanteRssi = 0;
uint8_t macPeer[6] = {0};
bool hayPeer = false;
uint32_t guantePps = 0, cuentaPrevia = 0;

bool avance = false;
uint8_t velocidad = 1;
int8_t giro = 0;
int16_t salidaA = 0, salidaB = 0;

volatile int pistaPendiente = 0;
volatile int volumenPendiente = -1;
volatile bool dfStopPendiente = false, dfInfoPendiente = false;

volatile uint16_t pingId = 0;
bool pongEnviado = true;

bool levantado = false;
uint32_t levantadas = 0, fueraDesde = 0, ultimoLevantar = 0;

float bateriaV = 0;
uint16_t bateriaMv = 0;

volatile int8_t ojosManual = -1;
volatile float ojosManualX = 0;
uint32_t ojosManualHasta = 0;

int secuenciaPaso = -1;
uint32_t secuenciaT = 0;

void logWeb(const char *fmt, ...) {
  char m[120];
  va_list a;
  va_start(a, fmt);
  vsnprintf(m, sizeof m, fmt, a);
  va_end(a);
  Serial.println(m);
  if (ws.count()) {
    char j[160];
    snprintf(j, sizeof j, "{\"ev\":\"log\",\"m\":\"%s\"}", m);
    ws.textAll(j);
  }
}

void alRecibir(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(PaqueteGuante) || data[0] != SB_MAGIC || data[1] != SB_PKT_GUANTE) return;
  portENTER_CRITICAL(&muxGuante);
  memcpy(&guanteRx, data, sizeof guanteRx);
  memcpy(macRx, info->src_addr, 6);
  guanteRssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
  guanteUltimo = millis();
  guanteCuenta = guanteCuenta + 1;
  portEXIT_CRITICAL(&muxGuante);
}

void comando(char *s, AsyncWebSocketClient *c) {
  char k[16] = {0}, a1[16] = {0};
  int v1 = 0, v2 = 0;
  int n = sscanf(s, "%15s %15s %d", k, a1, &v2);
  v1 = atoi(a1);

  if (!strcmp(k, "m") && n >= 3) {
    webA = constrain(v1, -255, 255);
    webB = constrain(v2, -255, 255);
    webUltimo = millis();
  } else if (!strcmp(k, "fuente")) {
    fuente = !strcmp(a1, "guante") ? FUENTE_GUANTE : FUENTE_WEB;
    webA = 0;
    webB = 0;
    secuenciaPaso = -1;
    logWeb("Control: %s", fuente == FUENTE_GUANTE ? "guante" : "web");
  } else if (!strcmp(k, "seq")) {
    pedirSecuencia = true;
  } else if (!strcmp(k, "pista")) {
    pistaPendiente = v1;
  } else if (!strcmp(k, "vol")) {
    volumenPendiente = v1;
  } else if (!strcmp(k, "dfstop")) {
    dfStopPendiente = true;
  } else if (!strcmp(k, "dfinfo")) {
    dfInfoPendiente = true;
  } else if (!strcmp(k, "ojos")) {
    ojosManualHasta = millis() + 4000;
    if (!strcmp(a1, "test")) ojosPrueba();
    else if (!strcmp(a1, "parpadeo")) ojosParpadear();
    else if (!strcmp(a1, "izq")) { ojosManual = EXP_NORMAL; ojosManualX = -1; }
    else if (!strcmp(a1, "der")) { ojosManual = EXP_NORMAL; ojosManualX = 1; }
    else if (!strcmp(a1, "feliz")) { ojosManual = EXP_FELIZ; ojosManualX = 0; }
    else if (!strcmp(a1, "sorpresa")) { ojosManual = EXP_SORPRESA; ojosManualX = 0; }
    else if (!strcmp(a1, "enojado")) { ojosManual = EXP_FRENO; ojosManualX = 0; }
    else { ojosManual = -1; ojosManualHasta = 0; }
  } else if (!strcmp(k, "cam") && n >= 3) {
    camaraAjuste(a1, v2);
  } else if (!strcmp(k, "ping")) {
    pingId = v1;
    pongEnviado = false;
  } else if (!strcmp(k, "t") && c) {
    char r[48];
    snprintf(r, sizeof r, "{\"ev\":\"t\",\"v\":%s}", a1);
    c->text(r);
  }
}

void alEventoWs(AsyncWebSocket *s, AsyncWebSocketClient *c, AwsEventType t, void *arg, uint8_t *data, size_t len) {
  if (t == WS_EVT_CONNECT) {
    char j[200];
    snprintf(j, sizeof j,
             "{\"ev\":\"hola\",\"mac\":\"%s\",\"cam\":\"%s\",\"canal\":%d,\"psram\":%u}",
             WiFi.softAPmacAddress().c_str(), camaraModelo(), SB_CANAL, (unsigned)ESP.getPsramSize());
    c->text(j);
    Serial.printf("WS cliente %u conectado\n", c->id());
  } else if (t == WS_EVT_DISCONNECT) {
    webA = 0;
    webB = 0;
  } else if (t == WS_EVT_DATA) {
    AwsFrameInfo *i = (AwsFrameInfo *)arg;
    if (i->final && i->index == 0 && i->len == len && i->opcode == WS_TEXT) {
      char buf[96];
      size_t n = min(len, sizeof(buf) - 1);
      memcpy(buf, data, n);
      buf[n] = 0;
      comando(buf, c);
    }
  }
}

void fijarAvance(bool a) {
  if (a == avance) return;
  avance = a;
  pistaPendiente = a ? 1 : 2;
  logWeb(a ? "AVANZAR" : "FRENAR");
}

void leerBateria() {
  uint32_t suma = 0;
  for (int i = 0; i < 16; i++) suma += analogReadMilliVolts(PIN_BAT);
  float v = (suma / 16.0f) * (BAT_R_ARRIBA + BAT_R_ABAJO) / BAT_R_ABAJO / 1000.0f;
  bateriaV = bateriaV == 0 ? v : bateriaV * 0.8f + v * 0.2f;
  bateriaMv = bateriaV * 1000;
}

int bateriaPorcentaje() {
  float c = bateriaV / BAT_CELDAS;
  return constrain((int)((c - 3.3f) / (4.2f - 3.3f) * 100), 0, 100);
}

void revisarLevantar() {
  float g = imu.magnitud();
  uint32_t ahora = millis();
  if (g > LEVANTAR_G_ALTO || g < LEVANTAR_G_BAJO) {
    if (!fueraDesde) fueraDesde = ahora;
    if (ahora - fueraDesde > LEVANTAR_MS && ahora - ultimoLevantar > LEVANTAR_ESPERA_MS) {
      ultimoLevantar = ahora;
      levantado = true;
      levantadas++;
      pistaPendiente = 3;
      logWeb("Levantado (%.2f g)", g);
    }
  } else {
    fueraDesde = 0;
  }
  if (levantado && ahora - ultimoLevantar > 2000) levantado = false;
}

void actualizarSecuencia() {
  if (pedirSecuencia) {
    pedirSecuencia = false;
    fuente = FUENTE_WEB;
    secuenciaPaso = 0;
    secuenciaT = millis();
    logWeb("Secuencia de motores iniciada");
  }
  if (secuenciaPaso < 0) return;
  static const int16_t pasos[][2] = {{180, 0}, {-180, 0}, {0, 180}, {0, -180}, {180, 180}, {-180, -180}, {0, 0}};
  static const char *nombres[] = {"A adelante", "A atras", "B adelante", "B atras", "ambos adelante", "ambos atras", "fin"};
  if (millis() - secuenciaT > 1200) {
    secuenciaPaso++;
    secuenciaT = millis();
  }
  if (secuenciaPaso >= 7) {
    secuenciaPaso = -1;
    webA = 0;
    webB = 0;
    return;
  }
  static int ultimoPaso = -1;
  if (ultimoPaso != secuenciaPaso) {
    ultimoPaso = secuenciaPaso;
    logWeb("Motores: %s", nombres[secuenciaPaso]);
  }
  webA = pasos[secuenciaPaso][0];
  webB = pasos[secuenciaPaso][1];
  webUltimo = millis();
}

void actualizarControl() {
  PaqueteGuante g;
  uint32_t ultimo, cuenta;
  portENTER_CRITICAL(&muxGuante);
  g = guanteRx;
  ultimo = guanteUltimo;
  cuenta = guanteCuenta;
  portEXIT_CRITICAL(&muxGuante);
  bool enlace = cuenta > 0 && millis() - ultimo < GUANTE_TIMEOUT_MS;

  if (!pongEnviado && enlace && g.eco == pingId) {
    pongEnviado = true;
    char j[48];
    snprintf(j, sizeof j, "{\"ev\":\"pong\",\"id\":%u}", pingId);
    ws.textAll(j);
  }

  actualizarSecuencia();

  if (fuente == FUENTE_GUANTE) {
    if (enlace) {
      velocidad = constrain(g.velocidad, 1, 3);
      giro = g.giro;
      fijarAvance(g.avance);
    }
    if (enlace && avance) {
      int base = VELOCIDADES[velocidad];
      float t = giro / 100.0f;
      salidaA = constrain((int)(base * (1 + t * GIRO_FACTOR)), -255, 255);
      salidaB = constrain((int)(base * (1 - t * GIRO_FACTOR)), -255, 255);
    } else {
      salidaA = salidaB = 0;
    }
  } else {
    if (millis() - webUltimo < WEB_TIMEOUT_MS) {
      salidaA = webA;
      salidaB = webB;
    } else {
      salidaA = salidaB = 0;
    }
  }
  motoresFijar(salidaA, salidaB);
}

void actualizarPeer() {
  uint8_t mac[6];
  uint32_t cuenta;
  portENTER_CRITICAL(&muxGuante);
  memcpy(mac, macRx, 6);
  cuenta = guanteCuenta;
  portEXIT_CRITICAL(&muxGuante);
  if (!cuenta) return;
  if (hayPeer && !memcmp(mac, macPeer, 6)) return;
  if (hayPeer) esp_now_del_peer(macPeer);
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;
  p.ifidx = WIFI_IF_AP;
  p.encrypt = false;
  if (esp_now_add_peer(&p) == ESP_OK) {
    memcpy(macPeer, mac, 6);
    hayPeer = true;
    logWeb("Guante enlazado %02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  }
}

void enviarEstadoGuante() {
  if (!hayPeer) return;
  static uint32_t seq = 0;
  PaqueteEstado e = {};
  e.magic = SB_MAGIC;
  e.tipo = SB_PKT_ESTADO;
  e.seq = seq++;
  e.avance = avance;
  e.velocidad = velocidad;
  e.fuente = fuente;
  e.levantado = levantado;
  e.bateria_mv = bateriaMv;
  e.rssi = guanteRssi;
  e.ping = pingId;
  esp_now_send(macPeer, (uint8_t *)&e, sizeof e);
}

void actualizarOjos() {
  if (millis() < ojosManualHasta) {
    if (ojosManual >= 0) {
      ojosExpresion((Expresion)ojosManual);
      ojosMirar(ojosManualX, 0);
    }
    return;
  }
  Expresion e = levantado ? EXP_SORPRESA : avance && fuente == FUENTE_GUANTE ? EXP_AVANCE : EXP_NORMAL;
  ojosExpresion(e);
  float x = (salidaA - salidaB) / 255.0f;
  if (fuente == FUENTE_GUANTE) x = giro / 100.0f;
  ojosMirar(x, 0);
}

void enviarTelemetria() {
  if (!ws.count() || !ws.availableForWriteAll()) return;
  PaqueteGuante g;
  uint32_t ultimo, cuenta;
  portENTER_CRITICAL(&muxGuante);
  g = guanteRx;
  ultimo = guanteUltimo;
  cuenta = guanteCuenta;
  portEXIT_CRITICAL(&muxGuante);
  uint32_t edad = cuenta ? millis() - ultimo : 99999;
  char j[900];
  snprintf(j, sizeof j,
           "{\"ev\":\"tel\",\"up\":%lu,\"heap\":%u,\"psramLibre\":%u,\"cli\":%u,"
           "\"bat\":%.2f,\"batp\":%d,"
           "\"imu\":{\"ok\":%d,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"gx\":%.1f,\"gy\":%.1f,\"gz\":%.1f,\"p\":%.1f,\"r\":%.1f,\"t\":%.1f,\"g\":%.2f},"
           "\"cam\":{\"ok\":%d,\"mod\":\"%s\",\"fps\":%.1f,\"on\":%d},"
           "\"df\":{\"ok\":%d,\"busy\":%d,\"arch\":%d,\"vol\":%u,\"ev\":\"%s\"},"
           "\"mot\":{\"a\":%d,\"b\":%d,\"src\":\"%s\",\"seq\":%d},"
           "\"avance\":%d,\"vel\":%u,\"lev\":%d,\"nlev\":%lu,\"fs\":%d,"
           "\"g\":{\"link\":%d,\"edad\":%lu,\"pps\":%lu,\"rssi\":%d,\"dedos\":%u,\"avance\":%u,\"vel\":%u,\"giro\":%d,\"p\":%.1f,\"r\":%.1f,\"seq\":%lu}}",
           (unsigned long)(millis() / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram(), (unsigned)ws.count(),
           bateriaV, bateriaPorcentaje(),
           imu.ok(), imu.ax, imu.ay, imu.az, imu.gx, imu.gy, imu.gz, imu.pitch, imu.roll, imu.temp, imu.magnitud(),
           camaraOk(), camaraModelo(), camaraFps(), camaraTransmitiendo(),
           df.respondio, df.ocupado(), df.archivos, df.volumen, df.evento,
           salidaA, salidaB, fuente == FUENTE_GUANTE ? "guante" : "web", secuenciaPaso,
           avance, velocidad, levantado, (unsigned long)levantadas, fsOk,
           edad < GUANTE_TIMEOUT_MS, (unsigned long)edad, (unsigned long)guantePps, guanteRssi, g.dedos, g.avance, g.velocidad, g.giro,
           g.pitch / 10.0f, g.roll / 10.0f, (unsigned long)g.seq);
  ws.textAll(j);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n== Spin Ball carrito: prueba de hardware ==");

  motoresIniciar();
  motoresFijar(0, 0);

  df.begin(Serial1, PIN_DF_RX, PIN_DF_TX, PIN_DF_BUSY);

  ojosIniciar();
  ojosExpresion(EXP_SORPRESA);

  Serial.printf("PSRAM: %u bytes\n", (unsigned)ESP.getPsramSize());
  Serial.printf("Camara: %s\n", camaraIniciar() ? camaraModelo() : "ERROR al iniciar");

  Wire.begin(PIN_MPU_SDA, PIN_MPU_SCL, 400000);
  Serial.printf("MPU6050: %s (WHO_AM_I 0x%02X)\n", imu.begin(Wire) ? "ok" : "no responde", imu.id);

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BAT, ADC_11db);
  leerBateria();
  Serial.printf("Bateria: %.2f V\n", bateriaV);

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS, SB_CANAL, 0, 4);
  WiFi.setSleep(false);
  Serial.printf("AP \"%s\" en canal %d, IP %s, MAC AP %s\n", AP_SSID, SB_CANAL,
                WiFi.softAPIP().toString().c_str(), WiFi.softAPmacAddress().c_str());

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(alRecibir);
    Serial.println("ESP-NOW listo");
  } else {
    Serial.println("ESP-NOW ERROR");
  }

  fsOk = LittleFS.begin(false);
  Serial.printf("LittleFS: %s\n", fsOk ? "ok" : "sin interfaz web (sube el filesystem)");

  ws.onEvent(alEventoWs);
  servidor.addHandler(&ws);
  if (fsOk) {
    servidor.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  }
  servidor.onNotFound([](AsyncWebServerRequest *r) {
    r->send(404, "text/plain",
            "Spin Ball: no se encontro la interfaz. Sube la carpeta web con 'Upload Filesystem Image'.");
  });
  servidor.begin();
  Serial.println("Servidor web en http://192.168.4.1  |  video en :81/stream");
}

void loop() {
  static uint32_t tImu = 0, tBat = 0, tTel = 0, tEst = 0, tSeg = 0;
  static bool dfConfigurado = false;
  uint32_t ahora = millis();

  if (ahora - tImu >= 10) {
    tImu = ahora;
    if (imu.actualizar()) revisarLevantar();
  }

  if (!dfConfigurado && ahora > 2000) {
    dfConfigurado = true;
    df.fijarVolumen(DF_VOLUMEN);
    delay(50);
    df.consultarArchivos();
  }
  if (df.actualizar()) logWeb("DFPlayer: %s", df.evento);
  if (volumenPendiente >= 0) {
    df.fijarVolumen(volumenPendiente);
    volumenPendiente = -1;
  }
  if (pistaPendiente > 0) {
    df.reproducir(pistaPendiente);
    logWeb("DFPlayer: pista %04d", pistaPendiente);
    pistaPendiente = 0;
  }
  if (dfStopPendiente) {
    dfStopPendiente = false;
    df.detener();
  }
  if (dfInfoPendiente) {
    dfInfoPendiente = false;
    df.consultarArchivos();
  }

  actualizarPeer();
  actualizarControl();
  actualizarOjos();

  if (ahora - tEst >= 100) {
    tEst = ahora;
    enviarEstadoGuante();
  }
  if (ahora - tBat >= 500) {
    tBat = ahora;
    leerBateria();
  }
  if (ahora - tTel >= 100) {
    tTel = ahora;
    enviarTelemetria();
  }
  if (ahora - tSeg >= 1000) {
    tSeg = ahora;
    uint32_t c = guanteCuenta;
    guantePps = c - cuentaPrevia;
    cuentaPrevia = c;
    ws.cleanupClients();
  }
  delay(1);
}
