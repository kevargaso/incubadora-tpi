// Prueba de FreeRTOS en ESP32 — incubadora portátil
// Dos tareas con prioridades distintas, como será el firmware real:
// una simula el lazo de control (prioridad alta) y otra la UI (baja).

void tareaControl(void *pv) {
  TickType_t ultimoDespertar = xTaskGetTickCount();
  for (;;) {
    Serial.printf("[CONTROL] core=%d  t=%lu ms  (leer sensores + PID iría aquí)\n",
                  xPortGetCoreID(), millis());
    // periodo exacto de 500 ms, sin acumular deriva
    vTaskDelayUntil(&ultimoDespertar, pdMS_TO_TICKS(500));
  }
}

void tareaUI(void *pv) {
  for (;;) {
    Serial.printf("[UI]      core=%d  t=%lu ms  (refrescar OLED iría aquí)\n",
                  xPortGetCoreID(), millis());
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== ESP32 + FreeRTOS OK — incubadora TPI ===");

  // Core 1 para control (el core 0 atiende WiFi/BT), prioridad 3 > 1
  xTaskCreatePinnedToCore(tareaControl, "control", 4096, NULL, 3, NULL, 1);
  xTaskCreatePinnedToCore(tareaUI,      "ui",      4096, NULL, 1, NULL, 1);
}

void loop() {
  vTaskDelete(NULL); // no usamos loop(); todo vive en tareas
}
