#pragma once
#include <Arduino.h>

class DFPlayer {
public:
  int archivos = -1;
  uint8_t volumen = 0;
  bool respondio = false;
  char evento[40] = "sin respuesta";

  void begin(HardwareSerial &s, int rx, int tx, int busy) {
    _s = &s;
    _busy = busy;
    pinMode(tx, OUTPUT);
    pinMode(rx, INPUT);
    pinMode(busy, INPUT);
    _s->begin(9600, SERIAL_8N1, rx, tx);
  }

  bool ocupado() const { return digitalRead(_busy) == LOW; }

  void reproducir(uint16_t n) {
    enviar(0x12, n);
    snprintf(evento, sizeof evento, "reproduciendo %04u", n);
  }
  void fijarVolumen(uint8_t v) {
    volumen = v > 30 ? 30 : v;
    enviar(0x06, volumen);
  }
  void detener() { enviar(0x16, 0); }
  void consultarArchivos() { enviar(0x48, 0); }
  void reiniciar() { enviar(0x0C, 0); }

  bool actualizar() {
    bool nuevo = false;
    while (_s->available()) {
      uint8_t c = _s->read();
      if (_n == 0 && c != 0x7E) continue;
      _buf[_n++] = c;
      if (_n == 10) {
        _n = 0;
        if (_buf[9] == 0xEF) {
          procesar(_buf[3], (_buf[5] << 8) | _buf[6]);
          nuevo = true;
        }
      }
    }
    return nuevo;
  }

private:
  HardwareSerial *_s = nullptr;
  int _busy = -1;
  uint8_t _buf[10];
  uint8_t _n = 0;

  void enviar(uint8_t cmd, uint16_t param) {
    uint8_t f[10] = {0x7E, 0xFF, 0x06, cmd, 0x00, (uint8_t)(param >> 8), (uint8_t)param, 0, 0, 0xEF};
    uint16_t suma = 0;
    for (int i = 1; i < 7; i++) suma += f[i];
    suma = 0 - suma;
    f[7] = suma >> 8;
    f[8] = suma & 0xFF;
    _s->write(f, 10);
  }

  void procesar(uint8_t cmd, uint16_t p) {
    respondio = true;
    switch (cmd) {
      case 0x3F: snprintf(evento, sizeof evento, "listo (dispositivos %u)", p); break;
      case 0x3A: snprintf(evento, sizeof evento, "SD insertada"); break;
      case 0x3B: snprintf(evento, sizeof evento, "SD retirada"); break;
      case 0x3D: snprintf(evento, sizeof evento, "termino pista %u", p); break;
      case 0x40: snprintf(evento, sizeof evento, "error %u", p); break;
      case 0x41: break;
      case 0x48:
        archivos = p;
        snprintf(evento, sizeof evento, "%u archivos en SD", p);
        break;
      default: snprintf(evento, sizeof evento, "resp 0x%02X = %u", cmd, p); break;
    }
  }
};
