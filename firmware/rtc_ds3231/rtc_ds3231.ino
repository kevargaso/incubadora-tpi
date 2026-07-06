#include <Wire.h>

#define DS3231_ADDR 0x68

byte dec2bcd(byte n) { return ((n / 10) << 4) | (n % 10); }
byte bcd2dec(byte b) { return (b >> 4) * 10 + (b & 0x0F); }

// Escribe los 7 registros de tiempo de una sola vez
void ponerEnHora(byte h, byte m, byte s, byte dia, byte mes, byte anio) {
  Wire.beginTransmission(DS3231_ADDR);
  Wire.write(0x00);          // empezar en el registro 0
  Wire.write(dec2bcd(s));
  Wire.write(dec2bcd(m));
  Wire.write(dec2bcd(h));    // bit 6 en 0 => formato 24h
  Wire.write(1);             // día de semana (no lo usamos)
  Wire.write(dec2bcd(dia));
  Wire.write(dec2bcd(mes));
  Wire.write(dec2bcd(anio)); // solo 2 dígitos: 26 = 2026
  Wire.endTransmission();
}

void tareaRTC(void *pv) {
  for (;;) {
    Wire.beginTransmission(DS3231_ADDR);
    Wire.write(0x00);
    Wire.endTransmission();
    Wire.requestFrom(DS3231_ADDR, 7);

    byte s    = bcd2dec(Wire.read() & 0x7F);
    byte m    = bcd2dec(Wire.read());
    byte h    = bcd2dec(Wire.read() & 0x3F);
    Wire.read();                        // día de semana, lo ignoramos
    byte dia  = bcd2dec(Wire.read());
    byte mes  = bcd2dec(Wire.read() & 0x1F);
    byte anio = bcd2dec(Wire.read());

    // bonus: temperatura interna (registros 0x11-0x12)
    Wire.beginTransmission(DS3231_ADDR);
    Wire.write(0x11);
    Wire.endTransmission();
    Wire.requestFrom(DS3231_ADDR, 2);
    int8_t tEntera = Wire.read();       // parte entera con signo
    float temp = tEntera + (Wire.read() >> 6) * 0.25;  // 2 bits = cuartos de grado

    Serial.printf("20%02u-%02u-%02u %02u:%02u:%02u | %.2f C\n",
                  anio, mes, dia, h, m, s, temp);
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  // ⚠️ SOLO LA PRIMERA VEZ: descomenta, ajusta a la hora actual, flashea.
  // Luego coméntala de nuevo y vuelve a flashear (o quedará fija en cada reset).
  //ponerEnHora(5, 1, 0, 5, 7, 26);   // 2026-07-05 04:54:00

  xTaskCreatePinnedToCore(tareaRTC, "rtc", 4096, NULL, 1, NULL, 1);
}

void loop() { vTaskDelete(NULL); }