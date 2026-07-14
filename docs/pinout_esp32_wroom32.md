# Pinout — ESP32-WROOM-32 DevKit (38 pines, USB Type-C, CH340)

Transcrito de `PINOUT_esp32-wroom-32-type-c.jpg`. Fuente física: placa en COM3 (ESP32-D0WD-V3).

## Lado izquierdo (de arriba hacia abajo)

| Pin físico | GPIO | ADC | Otras funciones | Notas |
|---|---|---|---|---|
| — | EN | — | Reset (activo bajo) | Botón EN |
| 5 | GPIO36 (VP) | ADC1_0 | SensVP, RTC GPIO0 | **Solo entrada**, sin pull-up interno |
| 8 | GPIO39 (VN) | ADC1_3 | SensVN, RTC GPIO3 | **Solo entrada**, sin pull-up interno |
| 10 | GPIO34 | ADC1_6 | RTC GPIO4 | **Solo entrada**, sin pull-up interno |
| 11 | GPIO35 | ADC1_7 | RTC GPIO5 | **Solo entrada**, sin pull-up interno |
| 12 | GPIO32 | ADC1_4 | Touch9, XTAL32P, RTC GPIO9 | PWM ✓ |
| 13 | GPIO33 | ADC1_5 | Touch8, XTAL32N, RTC GPIO8 | PWM ✓ |
| 14 | GPIO25 | ADC2_8 | DAC1, RTC GPIO6 | PWM ✓ |
| 15 | GPIO26 | ADC2_9 | DAC2, RTC GPIO7 | PWM ✓ |
| 16 | GPIO27 | ADC2_7 | Touch7, RTC GPIO17 | PWM ✓ |
| 17 | GPIO14 | ADC2_6 | Touch6, HSPI_CLK, RTC GPIO16 | PWM ✓; emite pulso breve en boot |
| 18 | GPIO12 | ADC2_5 | Touch5, HSPI_Q, RTC GPIO15 | ⚠️ **Strapping**: debe estar LOW en boot (no poner pull-up) |
| 20 | GPIO13 | ADC2_4 | Touch4, HSPI_ID, RTC GPIO14 | PWM ✓ |
| — | GND | — | — | |
| — | VIN | — | — | Entrada 5 V (desde buck LM2596) |

## Lado derecho (de arriba hacia abajo)

| Pin físico | GPIO | ADC | Otras funciones | Notas |
|---|---|---|---|---|
| 36 | GPIO23 | — | V_SPI_D (**MOSI**) | PWM ✓ |
| 39 | GPIO22 | — | V_SPI_WP, **SCL** (I²C por defecto) | PWM ✓ |
| 41 | GPIO1 (TX0) | — | TXD0, CLK3 | ⚠️ Reservado: serial USB/debug |
| 40 | GPIO3 (RX0) | — | RXD0, CLK2 | ⚠️ Reservado: serial USB/debug |
| 42 | GPIO21 | — | VSPI_HD, **SDA** (I²C por defecto) | PWM ✓ |
| 38 | GPIO19 | — | V_SPI_Q (**MISO**), CTS0 | PWM ✓ |
| 35 | GPIO18 | — | V_SPI_CLK (**SCK**) | PWM ✓ |
| 34 | GPIO5 | — | V_SPI_CS0 (**SS**) | ⚠️ Strapping (leve): pulso en boot |
| 27 | GPIO17 | — | TXD2 | PWM ✓, libre |
| 25 | GPIO16 | — | RXD2 | PWM ✓, libre |
| 24 | GPIO4 | ADC2_0 | Touch0, HSPI_HD, RTC GPIO10 | PWM ✓ |
| 22 | GPIO2 | ADC2_2 | Touch2, HSPI_WP0, RTC GPIO12 | ⚠️ Strapping; LED interno en muchas placas |
| 21 | GPIO15 | ADC2_3 | Touch3, HSPI_CS0, RTC GPIO13 | ⚠️ Strapping (leve); pulso en boot |
| — | GND | — | — | |
| — | 3.3V | — | — | Salida del regulador de la placa (máx ~500 mA) |

## Reglas clave para este proyecto

1. **ADC2 (GPIO 0,2,4,12–15,25–27) NO funciona con WiFi activo.** Si usaremos WiFi, toda lectura analógica (ACS712) debe ir a **ADC1**: GPIO 32, 33, 34, 35, 36, 39.
2. **GPIO 34, 35, 36, 39 son solo entrada** — perfectos para sensores analógicos, inútiles para PWM/salidas.
3. **Pines strapping (0, 2, 5, 12, 15)**: definen el modo de arranque. Evitarlos para cargas que puedan forzar nivel en boot (ej. gate del MOSFET del calefactor — un pulso en boot encendería el PTC un instante).
4. **GPIO 1 y 3**: dejarlos para el USB-serial (logs y flasheo).
5. Cualquier GPIO de salida puede hacer PWM (LEDC tiene 16 canales, se enrutan por matriz a casi cualquier pin).

## ⚠️ Flasheo con periféricos conectados

Visto el 2026-07-14: con todo el cableado puesto, esptool falla con `Wrong boot mode detected (0x13)` — el chip no entra en modo descarga (ni siquiera con el botón BOOT). **Si el upload falla así, desconectar los periféricos y flashear con la placa pelada**, luego reconectar por grupos para identificar el cable que interfiere. Principal sospechoso: módulos sobre pines de strapping (GPIO15 = WS del INMP441).

## Asignación propuesta — incubadora (borrador para discutir)

| Señal | GPIO | Justificación |
|---|---|---|
| I²C SDA (SHT40, OLED, DS3231/AT24C32) | 21 | Default del core, todos son I²C |
| I²C SCL | 22 | Default del core |
| OneWire DS18B20 | 4 | Digital simple con pull-up externo 4.7 kΩ |
| PWM calefactor (LR7843) | 25 | No-strapping, sin pulso en boot → PTC nunca se enciende solo |
| PWM ventilador | 26 | Igual que arriba |
| ACS712 (analógico) | 34 | ADC1, solo-entrada (ideal para sensor) |
| Buzzer | 27 | Salida digital libre |
| microSD (VSPI): SCK/MISO/MOSI/CS | 18/19/23/5 | Bus SPI por defecto; CS en GPIO5 es tolerable (SD ignora pulso de boot) |
| Libres de reserva | 16, 17, 32, 33 | Botones, humidificador, LED de estado |
