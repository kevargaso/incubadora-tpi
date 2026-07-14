# Conexionado de componentes — Incubadora neonatal TPI

Controlador: ESP32-WROOM-32 DevKit, 38 pines, USB Type-C (CH340). Referencia de pines: [pinout_esp32_wroom32.md](pinout_esp32_wroom32.md).

Regla general de alimentación: todos los sensores se alimentan del pin **3.3V** de la placa. **VIN es exclusivamente entrada de alimentación** (5 V desde el buck LM2596). Conectar un sensor a VIN destruyó un SHT40 y un ESP32 cuando un LDO defectuoso inyectó 12 V (2026-07-14).

## Pantalla TFT 2.8" táctil (módulo "TPM408-2.8", SPI)

El módulo se vende como ILI9341 pero el controlador real es un clon: responde ID inválido (0x3C 0xFF...) e ignora la rotación por hardware con el driver ILI9341. **Usar driver Adafruit_ST7789**, `init(240, 320)`, `setRotation(3)` (apaisado). Verificado con `firmware/tft_diag2`.

| Pin módulo | ESP32 | Función |
|---|---|---|
| VCC | 3.3V | |
| GND | GND | |
| CS | GPIO17 | chip select TFT |
| RESET | GPIO4 | |
| DC | GPIO16 | dato/comando |
| SDI (MOSI) | GPIO23 | SPI compartido |
| SCK | GPIO18 | SPI compartido |
| LED | 3.3V | retroiluminación siempre encendida |
| SDO (MISO) | GPIO19 | SPI compartido |
| T_CLK | GPIO18 | táctil, mismo SPI |
| T_CS | GPIO33 | chip select táctil (XPT2046) |
| T_DIN | GPIO23 | táctil, mismo SPI |
| T_DO | GPIO19 | táctil, mismo SPI |
| T_IRQ | GPIO35 | interrupción táctil (entrada) |

## Bus I²C — SDA=GPIO21, SCL=GPIO22

Pull-ups: las provee el módulo del DS3231. Si se retira ese módulo, agregar 4.7 kΩ de SDA y SCL a 3.3 V.

| Dirección | Módulo | Función | Alimentación |
|---|---|---|---|
| 0x40 | INA219 | corriente/voltaje riel 5 V | 3.3V |
| 0x44 | SHT40 | temperatura + humedad de cámara (sensor principal) | 3.3V **estricto** |
| 0x57 | EEPROM AT24C32 | setpoint y calibraciones persistentes | 3.3V (a bordo del módulo RTC) |
| 0x68 | RTC DS3231 | hora real + temperatura interna | 3.3V |
| 0x69 | MPU6050 (GY-521) | vibración/inclinación; **AD0 puenteado a VCC** (sin puente cae a 0x68 y choca con el RTC) | 3.3V |

Estado: el SHT40 original está dañado (no responde tras el evento de 12 V). Reemplazo pendiente.

## Sonda de temperatura DS18B20 (OneWire)

| Cable sonda | ESP32 | Nota |
|---|---|---|
| VCC (rojo) | 3.3V | |
| GND (negro) | GND | |
| DATA (amarillo) | GPIO32 | **pull-up 4.7 kΩ entre DATA y 3.3 V, obligatorio** |

Serial de la sonda actual: `2824997054250B63`. Temperatura redundante de cámara / piel.

## Micrófono INMP441 (I²S)

| Pin módulo | ESP32 | Nota |
|---|---|---|
| VDD | 3.3V | nunca 5 V |
| GND | GND | |
| SCK | GPIO14 | reloj de bits |
| WS | GPIO15 | word select — pin de strapping: si el flasheo falla, desconectar |
| SD | GPIO39 | marcado **VN** en la placa; solo-entrada |
| L/R | GND | canal izquierdo; si flota, el micrófono no entrega datos |

Estado: en diagnóstico — entrega línea muerta en ambos slots. Verificar continuidad de L/R y posible corto VCC-GND del módulo.

## Analógico

| Señal | ESP32 | Nota |
|---|---|---|
| ACS712 20 A (línea del PTC) | GPIO34 (ADC1) | vía divisor 10k/10k (el sensor sale a ~2.5 V con 5 V); calibración ratiométrica en firmware |

ADC2 no se usa: queda inutilizable si se activa WiFi.

## Actuadores y potencia

| GPIO | Elemento | Nota |
|---|---|---|
| 25 | PWM (LEDC 5 kHz) → driver LR7843 → PTC | pin sin pulso en boot: el calefactor no se enciende solo |
| 13 | Relé de corte maestro (bornera NO, fail-safe) | bobina al 5 V del buck |
| 27 | Buzzer activo | alarmas y feedback táctil |
| — | Ventiladores ×2 | directo a 12 V, siempre encendidos |

Cadena de seguridad del PTC: 12V+ → fusible térmico → relé W1209 (autónomo) → relé ESP32 (GPIO13) → ACS712 → PTC → LR7843 → GND.

## Alimentación

Fuente 12 V → LM2596 (ajustado a 5.0 V, **verificar con multímetro sin carga antes de conectar**) → VIN del ESP32. Pendiente: fuente de 12 V 10 A para el PTC.

Pines libres: GPIO36 (VP, solo-entrada), GPIO26, GPIO5 (reservado CS microSD), GPIO1/3 (reservados consola UART0).

## Firmware (`firmware/`, un directorio por sketch)

| Sketch | Propósito |
|---|---|
| `ui_incubadora` | **Firmware principal.** Interfaz táctil completa (driver ST7789) con lectura de SHT40, DS18B20, RTC, MPU6050, INMP441, setpoint persistente en EEPROM y alarmas por temperatura/vibración |
| `test_perifericos` | Diagnóstico de los 3 buses de sensores: scan I²C, sondas OneWire, nivel I²S del micrófono. Primer sketch a flashear ante cualquier problema de sensores |
| `i2c_scanner` | Scan simple del bus I²C |
| `tft_diag` / `tft_diag2` | Diagnóstico de pantalla: ID del controlador y patrones de rotación (ILI9341 / ST7789) |
| `rtc_ds3231` | Ajuste y lectura del RTC |
| `acs712_test`, `pwm_led`, `lcd_1602`, `lazo`, `test_freertos` | Pruebas unitarias históricas del banco |

### Compilar y flashear

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 .\firmware\<sketch>\
arduino-cli upload -p <COM> --fqbn esp32:esp32:esp32 .\firmware\<sketch>\
arduino-cli monitor -p <COM> --config baudrate=115200,dtr=on,rts=off
```

Librerías requeridas: `Adafruit GFX Library`, `Adafruit ST7735 and ST7789 Library`, `XPT2046_Touchscreen`, `OneWire`, `DallasTemperature` (instalar con `arduino-cli lib install`).

Particularidades del flasheo de esta placa:

- Si esptool falla con `Wrong boot mode detected (0x13)`: mantener **BOOT** presionado mientras se hace un power cycle (desconectar/reconectar USB); la placa queda en modo descarga esperando.
- El CH340 deja la línea DTR pegada tras usar el puerto serie: el botón EN manda a modo descarga en vez de reiniciar. Reiniciar siempre con power cycle.
- Con todo el cableado conectado el modo descarga puede no entrar; desconectar periféricos (empezando por GPIO15/WS) si el flasheo se resiste.
