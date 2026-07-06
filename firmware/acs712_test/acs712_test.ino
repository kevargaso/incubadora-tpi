#define PIN_ACS 34
#define MV_POR_AMP 100.0   // ACS712-20A: 100 mV por amperio
#define FACTOR_DIVISOR 2.0 // el divisor parte la señal a la mitad

float offset_mv = 0;  // voltaje real en OUT con 0 A (se calibra al arrancar)

// Promedia n lecturas para aplastar el ruido
float leerMilivolts(int n) {
  long suma = 0;
  for (int i = 0; i < n; i++) {
    suma += analogReadMilliVolts(PIN_ACS);
    delayMicroseconds(200);
  }
  return (suma / (float)n) * FACTOR_DIVISOR;  // deshacer el divisor
}

void setup() {
  Serial.begin(115200);
  analogSetPinAttenuation(PIN_ACS, ADC_11db);  // rango completo ~0-3.1 V

  // Calibración de cero: al arrancar NO debe circular corriente por el bornero
  Serial.println("Calibrando offset (no conectes carga)...");
  offset_mv = leerMilivolts(500);
  Serial.printf("Offset = %.1f mV (teorico: 2500)\n", offset_mv);
}

void loop() {
  float mv = leerMilivolts(100);
  float amps = (mv - offset_mv) / MV_POR_AMP;
  Serial.printf("OUT = %.1f mV | I = %.3f A\n", mv, amps);
  delay(500);
}