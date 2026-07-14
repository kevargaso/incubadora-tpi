// Diagnóstico 2: mismo patrón de rotaciones pero con driver ST7789
// (sospecha: el controlador es un clon ST7789V, no ILI9341).
// En cada rotación: marco blanco, franja roja arriba, azul abajo.
// La rotación buena = marco tocando los 4 bordes, sin nieve, rojo arriba.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#define TFT_CS  17
#define TFT_DC  16
#define TFT_RST  4

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);

void patron(uint8_t r) {
  tft.setRotation(r);
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, tft.width(), 30, ST77XX_RED);
  tft.fillRect(0, tft.height() - 30, tft.width(), 30, ST77XX_BLUE);
  tft.drawRect(0, 0, tft.width(), tft.height(), ST77XX_WHITE);
  tft.setTextColor(ST77XX_WHITE); tft.setTextSize(3);
  tft.setCursor(10, 40);
  tft.printf("ST rot %u", r);
  tft.setCursor(10, 70);
  tft.printf("%ux%u", tft.width(), tft.height());
  Serial.printf("ST7789 rotacion %u: %ux%u\n", r, tft.width(), tft.height());
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== DIAG 2: driver ST7789 ===");
  tft.init(240, 320);          // panel nativo 240x320
  tft.setSPISpeed(40000000);

  for (uint8_t r = 0; r < 4; r++) { patron(r); delay(4000); }

  // queda fijo en rotacion 1 (horizontal) con fondo blanco
  tft.setRotation(1);
  tft.fillScreen(ST77XX_WHITE);
  tft.drawRect(0, 0, tft.width(), tft.height(), ST77XX_BLACK);
  tft.setTextColor(ST77XX_BLACK); tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.print("ST7789 rot1 blanco - fin");
  Serial.println("=== FIN ===");
}

void loop() { delay(1000); }
