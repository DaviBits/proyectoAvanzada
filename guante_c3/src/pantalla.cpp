#include "pantalla.h"
#include "config.h"
#include <LovyanGFX.hpp>

class LGFX_Guante : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 _panel;
  lgfx::Bus_SPI _bus;

public:
  LGFX_Guante() {
    auto b = _bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = PIN_TFT_SCK;
    b.pin_mosi = PIN_TFT_MOSI;
    b.pin_miso = -1;
    b.pin_dc = PIN_TFT_DC;
    _bus.config(b);
    _panel.setBus(&_bus);

    auto p = _panel.config();
    p.pin_cs = -1;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 240;
    p.readable = false;
    p.invert = true;
    p.rgb_order = false;
    p.bus_shared = false;
    _panel.config(p);
    setPanel(&_panel);
  }
};

static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static const uint16_t C_FONDO = rgb(0, 0, 0);
static const uint16_t C_APAGADO = rgb(45, 45, 55);
static const uint16_t C_VERDE = rgb(0, 220, 110);
static const uint16_t C_AMARILLO = rgb(255, 200, 0);
static const uint16_t C_ROJO = rgb(255, 60, 50);
static const uint16_t C_AZUL = rgb(0, 150, 255);
static const uint16_t C_GRIS = rgb(140, 140, 150);
static const uint16_t C_BLANCO = rgb(255, 255, 255);

static LGFX_Guante tft;
static LGFX_Sprite spr(&tft);
static float fase = 0;

void pantallaIniciar() {
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(C_FONDO);
  spr.setColorDepth(8);
  spr.createSprite(240, 240);
}

void pantallaMensaje(const char *l1, const char *l2) {
  spr.fillSprite(C_FONDO);
  spr.setTextDatum(middle_center);
  spr.setTextColor(C_BLANCO);
  spr.setFont(&fonts::FreeSansBold12pt7b);
  spr.drawString(l1, 120, 105);
  spr.setFont(&fonts::Font2);
  spr.setTextColor(C_GRIS);
  spr.drawString(l2, 120, 140);
  spr.pushSprite(0, 0);
}

static void dibujarEsfera(int cx, int cy, int r, const Vista &v) {
  uint16_t base = v.avance ? rgb(0, 90, 170) : rgb(70, 70, 80);
  uint16_t linea = v.avance ? rgb(120, 200, 255) : rgb(150, 150, 160);
  spr.fillCircle(cx, cy, r, base);
  spr.fillCircle(cx - r / 3, cy - r / 3, r / 2, v.avance ? rgb(20, 120, 210) : rgb(95, 95, 105));
  spr.fillCircle(cx - r / 2 + 4, cy - r / 2 + 4, r / 7, rgb(220, 235, 255));
  for (int k = 0; k < 3; k++) {
    float a = fase + k * PI / 3;
    int rx = abs((int)(r * cosf(a)));
    if (rx > 1) spr.drawEllipse(cx, cy, rx, r, linea);
    else spr.drawFastVLine(cx, cy - r, 2 * r, linea);
  }
  spr.drawEllipse(cx, cy, r, r / 4, linea);
  spr.drawCircle(cx, cy, r, linea);
}

void pantallaDibujar(const Vista &v) {
  if (v.avance) fase += 0.06f * v.velocidad;
  if (fase > TWO_PI) fase -= TWO_PI;

  spr.fillSprite(C_FONDO);

  const uint16_t cVel[3] = {C_VERDE, C_AMARILLO, C_ROJO};
  for (int i = 0; i < 3; i++) {
    float a0 = 205 + i * 45, a1 = a0 + 38;
    spr.fillArc(120, 120, 104, 118, a0, a1, i < v.velocidad ? cVel[i] : C_APAGADO);
  }

  spr.fillArc(120, 120, 108, 116, 35, 145, C_APAGADO);
  float ag = 90 - v.giro * 0.5f;
  spr.fillArc(120, 120, 104, 119, ag - 5, ag + 5, C_BLANCO);

  int dx = v.giro * 12 / 100;
  dibujarEsfera(120 + dx, 108, 44, v);

  spr.setTextDatum(middle_center);
  spr.setFont(&fonts::Font2);
  char linea[32];
  if (v.enlace) {
    snprintf(linea, sizeof linea, "S3 %ddBm  %.1fV", v.rssi, v.bateriaRobot);
    spr.setTextColor(C_VERDE);
  } else {
    snprintf(linea, sizeof linea, "SIN ENLACE");
    spr.setTextColor(C_ROJO);
  }
  spr.drawString(linea, 120, 42);

  spr.setFont(&fonts::FreeSansBold12pt7b);
  spr.setTextColor(v.avance ? C_VERDE : C_ROJO);
  spr.drawString(v.avance ? "AVANCE" : "FRENO", 120, 170);

  spr.setFont(&fonts::Font2);
  spr.setTextColor(v.confirmado ? C_BLANCO : C_GRIS);
  snprintf(linea, sizeof linea, "VEL %u%s", v.velocidad, v.enlace && !v.fuenteGuante ? "  (web)" : "");
  spr.drawString(linea, 120, 193);

  for (int i = 0; i < 4; i++) {
    bool on = v.dedos & (1 << i);
    int x = 120 - 33 + i * 22;
    if (on) spr.fillCircle(x, 212, 6, C_AZUL);
    else spr.drawCircle(x, 212, 6, C_GRIS);
  }

  if (v.levantado) {
    spr.setTextColor(C_AMARILLO);
    spr.drawString("LEVANTADO", 120, 62);
  }
  if (v.ping) {
    spr.drawCircle(120, 120, 100, C_AMARILLO);
    spr.drawCircle(120, 120, 99, C_AMARILLO);
    spr.setTextColor(C_AMARILLO);
    spr.drawString("PING WEB", 120, 62);
  }
  spr.pushSprite(0, 0);
}
