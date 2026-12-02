#pragma once
#include <Arduino.h>

#define AP_SSID "SpinBall"
#define AP_PASS "spinball123"

#define PIN_BAT 1
#define PIN_TFT_DC 2
#define PIN_TFT_SCK 21
#define PIN_TFT_MOSI 47
#define PIN_MPU_SDA 38
#define PIN_MPU_SCL 14
#define PIN_DF_TX 19
#define PIN_DF_RX 20
#define PIN_DF_BUSY 3
#define PIN_IN1 42
#define PIN_IN2 41
#define PIN_IN3 40
#define PIN_IN4 39

// Resistencias del divisor de batería (mismas unidades) y número de celdas en serie
#define BAT_R_ARRIBA 100.0f
#define BAT_R_ABAJO 100.0f
#define BAT_CELDAS 1

// Cambia a true si un motor gira al revés
#define MOTOR_A_INVERTIDO false
#define MOTOR_B_INVERTIDO false
#define PWM_FREQ 20000

static const uint8_t VELOCIDADES[4] = {0, 150, 200, 255};
#define GIRO_FACTOR 0.6f

#define DF_VOLUMEN 20

#define LEVANTAR_G_ALTO 1.35f
#define LEVANTAR_G_BAJO 0.65f
#define LEVANTAR_MS 60
#define LEVANTAR_ESPERA_MS 3000

#define GUANTE_TIMEOUT_MS 500
#define WEB_TIMEOUT_MS 1000
