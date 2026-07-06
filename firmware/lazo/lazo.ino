#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- Pines y constantes ----------
#define PIN_PWM   25
#define PIN_ACS   34
#define DS3231_ADDR 0x68

LiquidCrystal_I2C lcd(0x27, 16, 2);   // ajusta si tu escáner dijo 0x3F

// ---------- Estado compartido entre tareas ----------
volatile int   g_duty_pct = 0;    // escrito por control, leído por UI
volatile float g_amps     = 0;    // escrito por control, leído por UI
float offset_mv = 0;

// ---------- Utilidades ya conocidas ----------
byte bcd2dec(byte b) { return (b >> 4) * 10 + (b & 0x0F); }

float leerMilivolts(int n) {
  long suma = 0;
  for (int i = 0; i < n; i++) {
    suma += analogReadMilliVolts(PIN_ACS);
    delayMicroseconds(200);
  }
  return (suma / (float)n) * 2.0;   // deshacer divisor /2
}

// ---------- TAREA 1: control (prioridad alta) ----------
// Respira el LED con curva x2 y mide corriente en cada paso
void tareaControl(void *pv) {
  int duty = 0, paso = 8;
  float mv_por_amp = offset_mv / 25.0;   // sensibilidad ratiométrica

  for (;;) {
    duty += paso;
    if (duty >= 1023 || duty <= 0) paso = -paso;   // rebota en los extremos

    ledcWrite(PIN_PWM, (duty * duty) / 1023);      // tu gamma x2
    g_duty_pct = duty * 100 / 1023;

    g_amps = (leerMilivolts(50) - offset_mv) / mv_por_amp;
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}

// ---------- TAREA 2: UI (prioridad baja) ----------
// Dueña EXCLUSIVA del bus I2C: lee el RTC y escribe la LCD
void tareaUI(void *pv) {
  char linea[17];
  for (;;) {
    // hora del DS3231
    Wire.beginTransmission(DS3231_ADDR);
    Wire.write(0x00);
    Wire.endTransmission();
    Wire.requestFrom(DS3231_ADDR, 3);              // solo seg, min, hora
    byte s = bcd2dec(Wire.read() & 0x7F);
    byte m = bcd2dec(Wire.read());
    byte h = bcd2dec(Wire.read() & 0x3F);

    // temperatura interna del RTC
    Wire.beginTransmission(DS3231_ADDR);
    Wire.write(0x11);
    Wire.endTransmission();
    Wire.requestFrom(DS3231_ADDR, 2);
    int8_t tE = Wire.read();
    float temp = tE + (Wire.read() >> 6) * 0.25;

    snprintf(linea, 17, "%02u:%02u:%02u   %4.1fC", h, m, s, temp);
    lcd.setCursor(0, 0);
    lcd.print(linea);

    snprintf(linea, 17, "P=%3d%%  I=%.3fA", g_duty_pct, g_amps);
    lcd.setCursor(0, 1);
    lcd.print(linea);

    vTaskDelay(pdMS_TO_TICKS(250));
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  ledcAttach(PIN_PWM, 5000, 10);
  ledcWrite(PIN_PWM, 0);                 // LED apagado ANTES de calibrar
  analogSetPinAttenuation(PIN_ACS, ADC_11db);

  lcd.print("Calibrando ACS..");
  delay(200);                            // deja asentar la salida del sensor
  offset_mv = leerMilivolts(500);
  Serial.printf("Offset: %.1f mV\n", offset_mv);

  xTaskCreatePinnedToCore(tareaControl, "control", 4096, NULL, 3, NULL, 1);
  xTaskCreatePinnedToCore(tareaUI,      "ui",      4096, NULL, 1, NULL, 1);
}

void loop() { vTaskDelete(NULL); }