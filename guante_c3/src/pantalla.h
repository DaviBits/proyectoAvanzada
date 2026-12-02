#pragma once
#include <Arduino.h>

struct Vista {
  bool avance;
  uint8_t velocidad;
  int8_t giro;
  uint8_t dedos;
  bool enlace;
  bool confirmado;
  int8_t rssi;
  float bateriaRobot;
  bool fuenteGuante;
  bool levantado;
  bool ping;
};

void pantallaIniciar();
void pantallaMensaje(const char *l1, const char *l2);
void pantallaDibujar(const Vista &v);
