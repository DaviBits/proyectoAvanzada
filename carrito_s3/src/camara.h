#pragma once
#include <Arduino.h>

bool camaraIniciar();
bool camaraOk();
const char *camaraModelo();
float camaraFps();
bool camaraTransmitiendo();
void camaraAjuste(const char *clave, int valor);
