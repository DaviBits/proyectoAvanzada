#pragma once
#include <Arduino.h>

enum Expresion : uint8_t {
  EXP_NORMAL,
  EXP_AVANCE,
  EXP_FRENO,
  EXP_SORPRESA,
  EXP_FELIZ
};

void ojosIniciar();
void ojosExpresion(Expresion e);
void ojosMirar(float x, float y);
void ojosParpadear();
void ojosPrueba();
bool ojosOk();
