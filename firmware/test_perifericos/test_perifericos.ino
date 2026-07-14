// ============================================================
//  TEST DE PERIFÉRICOS — verifica los 3 buses de sensores a la vez
//  Cada 2 s imprime:
//   - I2C  (21/22): direcciones que responden (esperado 0x44,0x57,0x68,0x69)
//   - OneWire (32): sondas DS18B20 encontradas (serial + temperatura)
//   - I2S (14/15/39): nivel de audio del INMP441 (min/max/rms -> debe
//     moverse al hablar; clavado en 0 = no llegan datos)
// ============================================================
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ESP_I2S.h>

#define PIN_ONEWIRE 32
#define I2S_SCK   14
#define I2S_WS    15
#define I2S_SD    39

OneWire oneWire(PIN_ONEWIRE);
DallasTemperature ds18(&oneWire);
I2SClass i2s;
bool i2sOk = false;

void setup() {
  Serial.begin(115200);
  delay(300);
  Wire.begin(21, 22);
  Wire.setClock(100000);

  ds18.begin();
  ds18.setResolution(11);

  i2s.setPins(I2S_SCK, I2S_WS, -1, I2S_SD);
  // Estéreo: captura AMBOS slots para ver en cuál habla el micrófono
  i2sOk = i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
  Serial.printf("\nI2S inicializado: %s\n", i2sOk ? "OK" : "FALLO");
}

void testI2C() {
  Serial.print("I2C: ");
  int n = 0;
  for (byte dir = 1; dir < 127; dir++) {
    Wire.beginTransmission(dir);
    if (Wire.endTransmission() == 0) { Serial.printf("0x%02X ", dir); n++; }
  }
  if (n == 0) Serial.print("ninguno");
  Serial.println();
}

void testOneWire() {
  ds18.begin();                                  // re-descubre por si conectaste en caliente
  int n = ds18.getDeviceCount();
  Serial.printf("OneWire: %d sonda(s)", n);
  if (n > 0) {
    ds18.requestTemperatures();                  // bloqueante (~400 ms a 11 bits)
    for (int i = 0; i < n; i++) {
      DeviceAddress a;
      if (!ds18.getAddress(a, i)) continue;
      Serial.print("  [");
      for (int b = 0; b < 8; b++) Serial.printf("%02X", a[b]);
      Serial.printf("] %.1f C", ds18.getTempC(a));
    }
  }
  Serial.println();
}

void statsSlot(const char *nombre, int32_t *buf, int cnt, int desde) {
  int32_t mn = INT32_MAX, mx = INT32_MIN;
  double suma = 0; int n = 0;
  for (int i = desde; i < cnt; i += 2) {         // muestras intercaladas L,R,L,R...
    int32_t s = buf[i] >> 8;                     // dato útil: 24 bits altos
    if (s < mn) mn = s;
    if (s > mx) mx = s;
    suma += (double)s * s; n++;
  }
  if (n == 0) { Serial.printf("  %s: sin muestras\n", nombre); return; }
  double rms = sqrt(suma / n);
  Serial.printf("  %s: min=%ld max=%ld rms=%.0f %s\n", nombre, (long)mn, (long)mx, rms,
                (mn == mx) ? "<- linea muerta" : "<- HAY SENAL");
}

void testMicrofono() {
  if (!i2sOk) { Serial.println("I2S: no inicializado"); return; }
  static int32_t buf[512];
  size_t bytes = i2s.readBytes((char *)buf, sizeof(buf));
  int cnt = bytes / 4;
  if (cnt == 0) { Serial.println("I2S: 0 muestras (sin datos)"); return; }
  Serial.printf("I2S: %d muestras\n", cnt);
  statsSlot("slot A (izq)", buf, cnt, 0);
  statsSlot("slot B (der)", buf, cnt, 1);
  // Si ambos slots dan "linea muerta" con valores fijos (-1 o 0):
  // el mic no entrega nada -> revisar SD en el pin marcado VN (=GPIO39),
  // SCK en D14, WS en D15, VDD 3.3V. Si un slot tiene senal, usar ese.
}

void loop() {
  Serial.println("================================");
  testI2C();
  testOneWire();
  testMicrofono();
  delay(2000);
}
