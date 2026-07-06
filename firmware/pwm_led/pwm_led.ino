#define PIN_PWM 25
#define FREQ_HZ 5000   // 5 kHz: invisible al ojo, silencioso en cargas
#define RES_BITS 10    // 1024 niveles de duty (0 a 1023)

void setup() {
  Serial.begin(115200);
  // API del core 3.x: un solo llamado asigna pin + frecuencia + resolución
  ledcAttach(PIN_PWM, FREQ_HZ, RES_BITS);
}

void loop() {
  // Rampa de subida: 0% → 100%
  for (int duty = 0; duty <= 1023; duty += 8) {
    int duty_percibido = (duty * duty) / 1023;
    ledcWrite(PIN_PWM, duty_percibido);
    Serial.printf("duty = %4d / 1023  (%.1f %%)\n", duty_percibido, duty_percibido * 100.0 / 1023);
    delay(40);
  }
  // Rampa de bajada: 100% → 0%
  for (int duty = 1023; duty >= 0; duty -= 8) {
    int duty_percibido = (duty * duty) / 1023;
    ledcWrite(PIN_PWM, duty_percibido);
    Serial.printf("duty = %4d / 1023  (%.1f %%)\n", duty_percibido, duty_percibido * 100.0 / 1023);
    delay(40);
  }
  delay(500);
}