#pragma once
#include <Arduino.h>

#define PIN_TFT_DC 5
#define PIN_TFT_MOSI 6
#define PIN_TFT_SCK 7
#define PIN_MPU_SDA 3
#define PIN_MPU_SCL 4

// Dedo A = IO21, B = IO20, C = IO1, D = IO0. Cambia el orden si tus cables van distinto
#define PIN_INDICE 21
#define PIN_MEDIO 20
#define PIN_ANULAR 1
#define PIN_MENIQUE 0

// Eje de inclinación para girar según cómo quede montado el MPU: true = roll, false = pitch
#define GIRO_USA_ROLL true
#define GIRO_SIGNO 1
#define GIRO_ZONA_MUERTA 8.0f
#define GIRO_MAXIMO 35.0f

#define ANTIRREBOTE_MS 25
#define ENVIO_MS 40
#define PANTALLA_MS 60
#define ENLACE_TIMEOUT_MS 700
