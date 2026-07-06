#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);  // dirección, columnas, filas — ajusta 0x27 si te salió 0x3F

void setup() {
  lcd.init();
  lcd.backlight();            // enciende la luz de fondo
  lcd.setCursor(0, 0);        // columna 0, fila 0 (arriba)
  lcd.print("Incubadora TPI");
  lcd.setCursor(0, 1);        // fila 1 (abajo)
  lcd.print("LCD OK");
}

void loop() {}