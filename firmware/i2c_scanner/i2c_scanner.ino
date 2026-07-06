#include <Wire.h>

void setup() {
    Serial.begin(115200);
    Wire.begin(21,22); // Pines SDA, SCL del ESP32
}

void loop() {
    byte encontrados = 0;
    Serial.println("Escaneando I2C...");
    for (byte dir = 1; dir < 127; dir++) {
        Wire.beginTransmission(dir); // Intenta hablarle a la direccion del for
        if (Wire.endTransmission() == 0) { // 0 significa que la comunicacion fue exitosa
            Serial.printf("Dispositivo encontrado en direccion 0x%02X\n", dir);
            encontrados++;
        }
    }
    if (encontrados == 0) {
        Serial.println("No se encontraron dispositivos I2C, revisa los cables y el conexionado");        }
    delay(3000);
}

// Que esperar? conexion en la direcion 0x68 del RTX DS3231 y 0x57 EEPROM AT24C32


