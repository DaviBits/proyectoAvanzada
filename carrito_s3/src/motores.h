#pragma once
#include <Arduino.h>
#include "config.h"

inline void motoresIniciar() {
  const uint8_t pines[4] = {PIN_IN1, PIN_IN2, PIN_IN3, PIN_IN4};
  for (uint8_t p : pines) {
    ledcAttach(p, PWM_FREQ, 8);
    ledcWrite(p, 0);
  }
}

inline void motorFijar(uint8_t pinA, uint8_t pinB, int v, bool invertido) {
  v = constrain(v, -255, 255);
  if (invertido) v = -v;
  if (v >= 0) {
    ledcWrite(pinA, v);
    ledcWrite(pinB, 0);
  } else {
    ledcWrite(pinA, 0);
    ledcWrite(pinB, -v);
  }
}

inline void motoresFijar(int a, int b) {
  motorFijar(PIN_IN1, PIN_IN2, a, MOTOR_A_INVERTIDO);
  motorFijar(PIN_IN3, PIN_IN4, b, MOTOR_B_INVERTIDO);
}
