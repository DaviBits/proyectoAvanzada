# Spin Ball: firmware de prueba e interfaz web

Robot esférico (carrito con ESP32-S3) controlado por un guante (ESP32-C3 SuperMini). Esta versión es de **prototipo**: sirve para comprobar que todo el hardware funciona y que los tres nodos (PC, carrito y guante) se comunican. No es el comportamiento final.

```
proyectoFinal/
├── carrito_s3/          Firmware del ESP32-S3 (PlatformIO)
├── guante_c3/           Firmware del ESP32-C3 SuperMini (PlatformIO)
├── web/                 Interfaz web; se sube a la flash del S3 (LittleFS)
├── common/              Código compartido: protocolo ESP-NOW y lector del MPU6050
└── SpinBall.code-workspace
```

## Cómo se comunican

```
PC (navegador) ──WiFi──► ESP32-S3 (SoftAP "SpinBall", canal 6) ◄──ESP-NOW──► ESP32-C3 (guante)
   http://192.168.4.1        puerto 80: página + WebSocket /ws
                             puerto 81: video MJPEG /stream y foto /capture
```

- El S3 crea la red WiFi **SpinBall** (contraseña `spinball123`) y sirve la página.
- El guante manda su estado por ESP-NOW (broadcast) 25 veces por segundo en el canal 6. El S3 aprende la MAC del guante con el primer paquete y le responde 10 veces por segundo con el estado del robot.
- El nombre de red, la contraseña y el canal están en `carrito_s3/src/config.h` y `common/protocolo.h`. Si cambias el canal, vuelve a compilar **las dos placas**.

## Requisitos

- VS Code con la extensión **PlatformIO IDE**.
- Internet la primera vez que compiles: PlatformIO descarga la plataforma (Arduino-ESP32 3.3.x de pioarduino) y las librerías (LovyanGFX, ESPAsyncWebServer y AsyncTCP).
- Driver del **CH343** en Windows para el USB-C del UART del S3, si Windows no lo reconoce solo (aparece como puerto COM en el Administrador de dispositivos).
- Tarjeta microSD en FAT32 para el DFPlayer.

## Abrir el proyecto

Abre `SpinBall.code-workspace` con *File → Open Workspace from File*. PlatformIO detecta los dos proyectos; en la barra inferior eliges cuál compilar (`env:carrito` o `env:guante`).

También puedes abrir solo la carpeta `carrito_s3` o `guante_c3` con *File → Open Folder*. No abras la carpeta `proyectoFinal` sola, porque PlatformIO busca el `platformio.ini` en la raíz.

## Carrito (ESP32-S3 N16R8)

1. Conecta el cable al USB-C marcado **UART / COM** (el del chip CH343), **no** al USB nativo: IO19 e IO20 están ocupados por el DFPlayer.
2. En PlatformIO, con `env:carrito` elegido:
   - **Build** para compilar.
   - **Upload** para subir el firmware.
   - **Upload Filesystem Image** (en *Project Tasks → carrito → Platform*) para subir la interfaz web de la carpeta `web/`. Hay que repetirlo cada vez que cambies algo en `web/`.
   - **Monitor** a 115200 baudios para ver el arranque.

   Desde terminal, dentro de `carrito_s3`:

   ```
   pio run -t upload
   pio run -t uploadfs
   pio device monitor
   ```

3. En el monitor debe aparecer la PSRAM (unos 8 MB), la cámara `OV3660`, el MPU6050, la batería y la IP `192.168.4.1`.

Si la subida no arranca, mantén **BOOT**, pulsa y suelta **RST** y suelta **BOOT**. Si tienes más de un puerto COM, fija el puerto con `upload_port = COM5` en `platformio.ini`.

### Ajustes del carrito (`carrito_s3/src/config.h`)

| Dato | Qué poner |
|---|---|
| `BAT_R_ARRIBA`, `BAT_R_ABAJO` | Resistencias de tu divisor. 1 celda: 100k/100k. 2 celdas: 220k/68k |
| `BAT_CELDAS` | Celdas de litio en serie (para el porcentaje) |
| `MOTOR_A_INVERTIDO`, `MOTOR_B_INVERTIDO` | `true` si ese motor gira al revés |
| `VELOCIDADES` | PWM (0-255) de las velocidades 1, 2 y 3 |
| `DF_VOLUMEN` | Volumen inicial del DFPlayer (0-30) |
| `LEVANTAR_*` | Umbrales para detectar que levantaron el robot |

### Tarjeta SD del DFPlayer

Crea una carpeta llamada `mp3` en la raíz de la SD y copia ahí los sonidos con nombre de cuatro dígitos:

```
SD:/mp3/0001.mp3   avanzar
SD:/mp3/0002.mp3   frenar
SD:/mp3/0003.mp3   levantar
```

Los siguientes sonidos van como `0004.mp3`, `0005.mp3`, etc., y se pueden probar desde la página.

## Guante (ESP32-C3 SuperMini)

1. Conecta el USB-C del SuperMini.
2. En PlatformIO, con `env:guante` elegido: **Build**, **Upload** y **Monitor**. Desde terminal, dentro de `guante_c3`:

   ```
   pio run -t upload
   pio device monitor
   ```

3. Al encender aparece "Calibrando": deja la mano plana un segundo. Esa posición queda como cero de la inclinación. Para recalibrar, pulsa RST.

Si Windows no ve el puerto o la subida falla, mantén **BOOT**, conecta el USB (o pulsa RST) y suelta **BOOT**. Después de subir así, pulsa RST para que arranque el programa.

### Gestos

| Gesto | Acción |
|---|---|
| Pulgar con índice | Alterna entre avanzar y frenar |
| Pulgar con medio | Velocidad 1 |
| Pulgar con anular | Velocidad 2 |
| Pulgar con meñique | Velocidad 3 |
| Inclinar la mano | Girar (solo mientras avanza) |

La pantalla redonda muestra: la velocidad en los tres arcos de arriba, el giro en el arco de abajo, una esfera que gira más rápido con más velocidad, AVANCE o FRENO, los dedos que tocan el pulgar, y el enlace con el S3 (señal y batería del robot). "VEL" se ve en blanco cuando el robot confirmó el mismo estado.

### Ajustes del guante (`guante_c3/src/config.h`)

| Dato | Qué poner |
|---|---|
| `PIN_INDICE` ... `PIN_MENIQUE` | Se asumió dedo A = índice (IO21), B = medio (IO20), C = anular (IO1), D = meñique (IO0). Cámbialo si tus cables van en otro orden |
| `GIRO_USA_ROLL` | `false` si al inclinar la mano a los lados el giro no responde (usa el otro eje) |
| `GIRO_SIGNO` | `-1` si el giro sale al revés |
| `GIRO_ZONA_MUERTA`, `GIRO_MAXIMO` | Grados donde empieza el giro y donde llega al máximo |

## Interfaz web

1. Enciende el carrito y conecta la PC a la red **SpinBall** (`spinball123`).
2. Abre **http://192.168.4.1** en el navegador.

| Sección | Qué prueba |
|---|---|
| Nodos | Enlace PC↔S3 (latencia del WebSocket) y S3↔guante (paquetes por segundo y RSSI). **Ping 3 nodos** manda un ping que recorre PC → S3 → guante → S3 → PC; el guante muestra "PING WEB" al recibirlo |
| Cámara | Video MJPEG en vivo, foto, resolución, calidad, volteo, espejo y brillo |
| Motores | **Control web**: sliders por motor, botones de dirección y una secuencia que prueba cada motor en ambos sentidos. **Control guante**: el robot obedece al guante. La barra espaciadora para los motores |
| Guante | Dedos en vivo, avance o freno, velocidad, giro, inclinación, paquetes por segundo |
| MPU6050 carrito | Horizonte artificial, aceleración, giroscopio, temperatura y detección de levantado |
| DFPlayer | Reproducir 0001-0003 o cualquier número, volumen, detener, contar archivos, estado de BUSY |
| Ojos ILI9341 | Mirar a los lados, parpadear, expresiones y barras de color |
| Batería y sistema | Voltaje, porcentaje, memoria libre y clientes conectados |
| Registro | Eventos del robot: enlace del guante, sonidos, levantado, etc. |

Seguridad: en control web los motores se detienen si la página deja de mandar órdenes por 1 segundo. En control guante se detienen si el guante deja de transmitir por 0.5 segundos.

## Prueba sugerida

1. Sube el firmware del carrito y el filesystem. Revisa el monitor serie.
2. Conéctate a SpinBall, abre la página: debe decir "conectado" y verse la telemetría.
3. Inicia el video, prueba ojos, sonidos y la secuencia de motores (con las ruedas al aire).
4. Sube el firmware del guante. En la página, el nodo del guante se pone verde y los dedos se encienden al tocarlos.
5. Pulsa **Ping 3 nodos**.
6. Cambia a **Control guante**: el índice alterna avanzar o frenar (suenan 0001 y 0002), los otros dedos cambian la velocidad y la inclinación gira.
7. Levanta el carrito: suena 0003, los ojos se sorprenden y el guante muestra "LEVANTADO".

## Pinout del carrito (placa digital, ESP32-S3 WROOM N16R8 con cámara)

La cámara ocupa IO4-IO13 e IO15-IO18, y la PSRAM octal bloquea IO35-IO37. Se dejan libres a propósito IO0 (BOOT), IO45 e IO46 (strapping), IO48 (LED RGB) e IO43/IO44 (UART de programación).

| GPIO | Va a | Función | Nota |
|---|---|---|---|
| IO1 | Bornera J1-8 | BAT_SENSE (ADC1_CH0) | 100 nF a GND en la placa digital |
| IO2 | TFT DC | Dato/comando | El LED de IO2 parpadea con la pantalla, es normal |
| IO3 | DFPlayer BUSY (16) | Entrada, bajo = sonando | |
| IO14 | MPU6050 SCL | I2C propio | No es el bus de la cámara |
| IO38 | MPU6050 SDA | I2C propio | El GY-521 ya trae pull-ups |
| IO19 | DFPlayer RX (2) vía 1k | UART1 TX | La 1k quita el zumbido |
| IO20 | DFPlayer TX (3) | UART1 RX | |
| IO21 | TFT SCK | SPI reloj | |
| IO47 | TFT SDI (MOSI) | SPI datos | MISO de la TFT sin conectar |
| IO42 | Bornera J1-4 | IN1 (PWM) | Mini-L298, motor A |
| IO41 | Bornera J1-5 | IN2 (PWM) | Mini-L298, motor A |
| IO40 | Bornera J1-6 | IN3 (PWM) | Mini-L298, motor B |
| IO39 | Bornera J1-7 | IN4 (PWM) | Mini-L298, motor B |

Cámara OV3660 (conector del módulo, fijo): SDA IO4, SCL IO5, VSYNC IO6, HREF IO7, PCLK IO13, XCLK IO15, D0-D7 = IO11, IO9, IO8, IO10, IO12, IO18, IO17, IO16.

Conexiones sin GPIO:

| Pin del módulo | Va a |
|---|---|
| TFT CS | GND |
| TFT RESET | 10k a 3V3 y 1 µF a GND |
| TFT LED | 3V3 |
| TFT VCC | V_LOGIC |
| TFT touch y SDO | Sin conectar |
| MPU VCC / AD0 | 3V3 / GND (dirección 0x68) |
| DFPlayer VCC | V_LOGIC con 100 µF y 100 nF |
| DFPlayer SPK1 / SPK2 | Bocina 4-8 Ω, hasta 3 W |
| Pin 5V del S3 | V_LOGIC, con 470 µF y 100 nF en la bornera |

Bornera J1 entre placa de potencia y placa digital:

| J1 | Señal | Placa digital |
|---|---|---|
| 1 | V_LOGIC (menos de 5 V) | Pin 5V del S3, DFPlayer, TFT |
| 2 | GND | GND común |
| 3 | GND | GND común |
| 4 | IN1 | IO42 |
| 5 | IN2 | IO41 |
| 6 | IN3 | IO40 |
| 7 | IN4 | IO39 |
| 8 | BAT_SENSE | IO1 |

El divisor de batería va en la placa de potencia y debe dejar menos de 2.5 V en IO1 con la batería llena.

## Pinout del guante (ESP32-C3 SuperMini)

| GPIO | Va a | Nota |
|---|---|---|
| IO5 | GC9A01 DC | |
| IO6 | GC9A01 SDA (MOSI) | |
| IO7 | GC9A01 SCL (SCK) | |
| IO3 | MPU6050 SDA | |
| IO4 | MPU6050 SCL | |
| IO21 | Dedo A (índice) | `INPUT_PULLDOWN`, toque = HIGH |
| IO20 | Dedo B (medio) | `INPUT_PULLDOWN`, toque = HIGH |
| IO1 | Dedo C (anular) | `INPUT_PULLDOWN`, toque = HIGH |
| IO0 | Dedo D (meñique) | `INPUT_PULLDOWN`, toque = HIGH |
| IO2, IO8, IO9, IO10 | Libres | IO2, IO8 e IO9 son strapping |
| 3V3 | MPU VCC, GC9A01 VCC y RST, resistencia del pulgar (1k-4.7k) | |
| GND | Batería −, MPU GND, GC9A01 GND y CS | |
| 5V | Batería + | |

El pulgar está a 3V3 por la resistencia, así que tocar un dedo pone su pin en HIGH. La GC9A01 tiene CS a GND y RST a 3V3, por eso el firmware la configura con CS = -1 y RST = -1.

## Problemas comunes

| Síntoma | Qué revisar |
|---|---|
| La página dice "no se encontró la interfaz" | Falta **Upload Filesystem Image** del carrito |
| Cámara "no detectada" | Flex bien insertado y con el seguro cerrado. Reinicia el S3 |
| PSRAM en 0 | La placa debe ser N16R8; revisa `memory_type = qio_opi` en `platformio.ini` |
| El guante dice SIN ENLACE | Mismo canal en las dos placas, carrito encendido, monitor del guante muestra "ESP-NOW listo" |
| La pantalla redonda se ve en negativo | Cambia `p.invert` a `false` en `guante_c3/src/pantalla.cpp` |
| Los ojos se ven con colores invertidos | Cambia `p.invert` a `true` en `carrito_s3/src/ojos.cpp` |
| El DFPlayer no suena | Carpeta `mp3` con `0001.mp3`, SD en FAT32, la resistencia de 1k en RX y bocina conectada |
| MPU "no responde" | SDA y SCL invertidos o sin alimentación |
| Detecta "levantado" al andar | Sube `LEVANTAR_G_ALTO` o `LEVANTAR_MS` |
