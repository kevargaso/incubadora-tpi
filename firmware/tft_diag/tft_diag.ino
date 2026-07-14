// Diagnóstico del controlador del TFT: lee registros de ID por SPI
// y hace un patrón de prueba para ver cobertura y colores.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

#define TFT_CS  17
#define TFT_DC  16
#define TFT_RST  4

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);

void setup() {
  Serial.begin(115200);
  delay(500);
  tft.begin();

  // 0xD3 = RDDID ILI9341 (espera 00 93 41). 0x04 = RDDID genérico (ST7789 responde aquí).
  Serial.println("=== DIAGNOSTICO TFT ===");
  for (uint8_t i = 0; i < 4; i++)
    Serial.printf("reg 0xD3 byte %u: 0x%02X\n", i, tft.readcommand8(0xD3, i));
  for (uint8_t i = 0; i < 4; i++)
    Serial.printf("reg 0x04 byte %u: 0x%02X\n", i, tft.readcommand8(0x04, i));
  Serial.printf("reg 0x09 (status): 0x%02X 0x%02X 0x%02X 0x%02X\n",
    tft.readcommand8(0x09, 0), tft.readcommand8(0x09, 1),
    tft.readcommand8(0x09, 2), tft.readcommand8(0x09, 3));

  // Patrón: 4 rotaciones, banda de color con marco y numero de rotacion
  for (uint8_t r = 0; r < 4; r++) {
    tft.setRotation(r);
    tft.fillScreen(ILI9341_BLACK);
    tft.fillRect(0, 0, tft.width(), 30, ILI9341_RED);
    tft.fillRect(0, tft.height() - 30, tft.width(), 30, ILI9341_BLUE);
    tft.drawRect(0, 0, tft.width(), tft.height(), ILI9341_WHITE);
    tft.setTextColor(ILI9341_WHITE); tft.setTextSize(3);
    tft.setCursor(10, 40);
    tft.printf("rot %u %ux%u", r, tft.width(), tft.height());
    Serial.printf("rotacion %u: %ux%u\n", r, tft.width(), tft.height());
    delay(2500);
  }

  // se queda en rotacion 1 con blanco puro para evaluar el color de fondo
  tft.setRotation(1);
  tft.fillScreen(ILI9341_WHITE);
  tft.setTextColor(ILI9341_BLACK); tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.print("BLANCO rot1 - fin");
  Serial.println("=== FIN ===");
}

void loop() { delay(1000); }
