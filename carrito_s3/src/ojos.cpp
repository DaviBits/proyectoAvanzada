#include "ojos.h"
#include "config.h"
#include <LovyanGFX.hpp>

class LGFX_Ojos : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _panel;
  lgfx::Bus_SPI _bus;

public:
  LGFX_Ojos() {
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
    p.panel_height = 320;
    p.readable = false;
    p.invert = false;
    p.rgb_order = false;
    p.bus_shared = false;
    _panel.config(p);
    setPanel(&_panel);
  }
};

static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static LGFX_Ojos tft;
static LGFX_Sprite spr(&tft);
static bool ok = false;
static volatile Expresion expresion = EXP_NORMAL;
static volatile float objX = 0, objY = 0;
static volatile bool pedirParpadeo = false;
static volatile bool pedirPrueba = false;

static void dibujarOjo(int cx, int cy, float apertura, float mx, float my, Expresion e) {
  const int w = 96, hMax = 120;
  int h = max(6, (int)(hMax * apertura));
  uint16_t blanco = rgb(235, 245, 255);
  uint16_t iris = rgb(0, 170, 255);
  if (e == EXP_AVANCE) iris = rgb(0, 230, 120);
  if (e == EXP_FRENO) iris = rgb(255, 80, 60);
  if (e == EXP_SORPRESA) iris = rgb(255, 210, 0);

  spr.fillRoundRect(cx - w / 2, cy - h / 2, w, h, min(40, h / 2), blanco);
  if (h > 20) {
    int rIris = e == EXP_SORPRESA ? 20 : 30;
    int px = cx + (int)(mx * 22);
    int py = cy + (int)(my * min(30, h / 2 - rIris));
    spr.setClipRect(cx - w / 2, cy - h / 2, w, h);
    spr.fillCircle(px, py, rIris, iris);
    spr.fillCircle(px, py, rIris / 2, TFT_BLACK);
    spr.fillCircle(px - rIris / 3, py - rIris / 3, rIris / 5 + 2, blanco);
    spr.clearClipRect();
  }
  if (e == EXP_FELIZ) {
    spr.fillRect(cx - w / 2 - 2, cy + h / 6, w + 4, h, TFT_BLACK);
    spr.fillCircle(cx, cy + h / 6 + w / 2 + 8, w / 2 + 14, TFT_BLACK);
  }
  if (e == EXP_AVANCE) {
    spr.fillTriangle(cx - w / 2 - 4, cy - h / 2 - 4, cx + w / 2 + 4, cy - h / 2 - 4,
                     cx + (cx < 160 ? w / 2 + 4 : -w / 2 - 4), cy - h / 2 + 26, TFT_BLACK);
  }
}

static void pantallaPrueba() {
  const uint16_t c[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW, TFT_CYAN, TFT_MAGENTA, TFT_WHITE, TFT_BLACK};
  for (int i = 0; i < 8; i++) tft.fillRect(i * 40, 0, 40, 240, c[i]);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(middle_center);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  tft.drawString("ILI9341 OK", 160, 120);
  delay(2500);
}

static void tareaOjos(void *) {
  float mx = 0, my = 0, apertura = 1;
  uint32_t proxParpadeo = millis() + 3000;
  uint32_t inicioParpadeo = 0;
  bool parpadeando = false;
  for (;;) {
    if (pedirPrueba) {
      pedirPrueba = false;
      pantallaPrueba();
    }
    uint32_t ahora = millis();
    if (pedirParpadeo || (!parpadeando && ahora > proxParpadeo)) {
      pedirParpadeo = false;
      parpadeando = true;
      inicioParpadeo = ahora;
    }
    Expresion e = expresion;
    float abierto = e == EXP_SORPRESA ? 1.15f : e == EXP_FRENO ? 0.55f : e == EXP_AVANCE ? 0.8f : 1.0f;
    if (parpadeando) {
      uint32_t t = ahora - inicioParpadeo;
      if (t < 90) apertura = abierto * (1 - t / 90.0f);
      else if (t < 180) apertura = abierto * ((t - 90) / 90.0f);
      else {
        parpadeando = false;
        proxParpadeo = ahora + 2500 + random(3000);
      }
    }
    if (!parpadeando) apertura += (abierto - apertura) * 0.3f;
    mx += (objX - mx) * 0.25f;
    my += (objY - my) * 0.25f;

    spr.fillSprite(TFT_BLACK);
    dibujarOjo(90, 120, apertura, mx, my, e);
    dibujarOjo(230, 120, apertura, mx, my, e);
    spr.pushSprite(0, 0);
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}

void ojosIniciar() {
  ok = tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  spr.setPsram(true);
  spr.setColorDepth(16);
  if (!spr.createSprite(320, 240)) {
    spr.setColorDepth(8);
    spr.createSprite(320, 240);
  }
  xTaskCreatePinnedToCore(tareaOjos, "ojos", 4096, nullptr, 1, nullptr, 1);
}

void ojosExpresion(Expresion e) { expresion = e; }
void ojosMirar(float x, float y) {
  objX = constrain(x, -1.0f, 1.0f);
  objY = constrain(y, -1.0f, 1.0f);
}
void ojosParpadear() { pedirParpadeo = true; }
void ojosPrueba() { pedirPrueba = true; }
bool ojosOk() { return ok; }
