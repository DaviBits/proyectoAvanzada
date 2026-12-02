#pragma once
#include <Arduino.h>
#include <Wire.h>

class Mpu6050 {
public:
  float ax = 0, ay = 0, az = 0;
  float gx = 0, gy = 0, gz = 0;
  float temp = 0;
  float pitch = 0, roll = 0;
  uint8_t id = 0;

  bool begin(TwoWire &w, uint8_t dir = 0x68) {
    _w = &w;
    _dir = dir;
    _ok = escribir(0x6B, 0x00);
    if (!_ok) return false;
    delay(10);
    escribir(0x1A, 0x03);
    escribir(0x1B, 0x08);
    escribir(0x1C, 0x08);
    id = leer8(0x75);
    _primera = true;
    _t = micros();
    return true;
  }

  bool ok() const { return _ok; }

  bool actualizar() {
    if (!_ok) {
      if (millis() - _reintento > 1000) {
        _reintento = millis();
        begin(*_w, _dir);
      }
      return false;
    }
    uint8_t b[14];
    _w->beginTransmission(_dir);
    _w->write(0x3B);
    if (_w->endTransmission(false) != 0 || _w->requestFrom(_dir, (uint8_t)14) != 14) {
      _ok = false;
      _reintento = millis();
      return false;
    }
    for (int i = 0; i < 14; i++) b[i] = _w->read();
    auto v = [&](int i) { return (int16_t)((b[i] << 8) | b[i + 1]); };
    ax = v(0) / 8192.0f;
    ay = v(2) / 8192.0f;
    az = v(4) / 8192.0f;
    temp = v(6) / 340.0f + 36.53f;
    gx = v(8) / 65.5f;
    gy = v(10) / 65.5f;
    gz = v(12) / 65.5f;

    uint32_t ahora = micros();
    float dt = (ahora - _t) / 1e6f;
    _t = ahora;
    float rAcc = atan2f(ay, az) * RAD_TO_DEG;
    float pAcc = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
    if (_primera || dt > 0.5f) {
      roll = rAcc;
      pitch = pAcc;
      _primera = false;
    } else {
      roll = 0.96f * (roll + gx * dt) + 0.04f * rAcc;
      pitch = 0.96f * (pitch + gy * dt) + 0.04f * pAcc;
    }
    return true;
  }

  float magnitud() const { return sqrtf(ax * ax + ay * ay + az * az); }

private:
  TwoWire *_w = nullptr;
  uint8_t _dir = 0x68;
  bool _ok = false;
  bool _primera = true;
  uint32_t _t = 0;
  uint32_t _reintento = 0;

  bool escribir(uint8_t reg, uint8_t val) {
    _w->beginTransmission(_dir);
    _w->write(reg);
    _w->write(val);
    return _w->endTransmission() == 0;
  }

  uint8_t leer8(uint8_t reg) {
    _w->beginTransmission(_dir);
    _w->write(reg);
    if (_w->endTransmission(false) != 0) return 0;
    if (_w->requestFrom(_dir, (uint8_t)1) != 1) return 0;
    return _w->read();
  }
};
