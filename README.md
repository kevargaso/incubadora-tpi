# Incubadora Portátil para Neonatos — TPI (UNAL)

Prototipo académico a escala 1:2 de la electrónica de una incubadora neonatal de transporte. Proyecto de Taller de Proyectos Interdisciplinario, Universidad Nacional de Colombia.

> ⚠️ Prototipo educativo. No es un dispositivo médico ni debe usarse con pacientes.

## Arquitectura

- **Controlador**: ESP32-WROOM-32 (dual core) con FreeRTOS (Arduino core, `arduino-cli`)
- **Alimentación**: red 110 VAC → fuente conmutada 12 V → LM2596 → 5 V lógica (sin baterías, decisión de costo)
- **Calefacción**: resistencia PTC 12 V conmutada por MOSFET LR7843 (PWM/LEDC)
- **Seguridad en capas**: control por firmware + termostato independiente XH-W1209 + fusible térmico

## Avance actual (banco de pruebas)

| Subsistema | Estado |
|---|---|
| Bus I²C (GPIO 21/22) | ✅ Validado con escáner |
| RTC DS3231 + EEPROM AT24C32 | ✅ En hora, pila de respaldo verificada |
| Sensor de corriente ACS712 20 A (GPIO 34, divisor /2) | ✅ Calibración ratiométrica de offset |
| MOSFET LR7843 + PWM LEDC 5 kHz (GPIO 25) | ✅ Probado con carga LED |
| LCD 1602 I²C (PCF8574) | ✅ Funcionando |
| Integración multitarea (FreeRTOS) | ✅ Sketch `lazo`: control + UI |
| Ventilador 12 V, SHT40, DS18B20, microSD, buzzer | ⏳ Pendiente hardware |

## Estructura

```
firmware/
  test_freertos/   # prueba de tareas FreeRTOS (control 500 ms + UI)
  i2c_scanner/     # escáner del bus I²C (herramienta de diagnóstico)
  rtc_ds3231/      # lectura/ajuste del RTC por registros (BCD)
  acs712_test/     # lectura calibrada de corriente
  pwm_led/         # PWM con LEDC (rampa de duty)
  lcd_1602/        # prueba de la pantalla
  lazo/            # integración: 2 tareas, PWM + sensado + LCD + RTC
docs/
  pinout_esp32_wroom32.md   # pinout transcrito + asignación de pines del proyecto
```

## Comandos

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 firmware\<sketch>
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32 firmware\<sketch>
arduino-cli monitor -p COM3 --config 115200
```
