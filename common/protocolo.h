#pragma once
#include <stdint.h>

#define SB_CANAL 6
#define SB_MAGIC 0x5B

enum : uint8_t {
  SB_PKT_GUANTE = 1,
  SB_PKT_ESTADO = 2
};

enum : uint8_t {
  SB_DEDO_INDICE = 1 << 0,
  SB_DEDO_MEDIO = 1 << 1,
  SB_DEDO_ANULAR = 1 << 2,
  SB_DEDO_MENIQUE = 1 << 3
};

typedef struct __attribute__((packed)) {
  uint8_t magic;
  uint8_t tipo;
  uint32_t seq;
  uint8_t dedos;
  uint8_t avance;
  uint8_t velocidad;
  int8_t giro;
  int16_t pitch;
  int16_t roll;
  uint16_t eco;
} PaqueteGuante;

typedef struct __attribute__((packed)) {
  uint8_t magic;
  uint8_t tipo;
  uint32_t seq;
  uint8_t avance;
  uint8_t velocidad;
  uint8_t fuente;
  uint8_t levantado;
  uint16_t bateria_mv;
  int8_t rssi;
  uint16_t ping;
} PaqueteEstado;
