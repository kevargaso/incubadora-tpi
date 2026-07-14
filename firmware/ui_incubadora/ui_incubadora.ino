// ============================================================
//  UI INCUBADORA NEONATAL — TFT 2.8" (ST7789 clon) + táctil XPT2046
//  Réplica del mockup en 320x240 (apaisado, rotación 3).
//  OJO: el módulo dice "ILI9341" pero el controlador real respondió
//  como clon; con el driver ST7789 rota bien (verificado con tft_diag2).
//
//  Pines (ver docs/pinout_esp32_wroom32.md):
//    SPI compartido : SCK=18  MISO=19  MOSI=23
//    TFT            : CS=17  DC=16  RST=4   (LED del TFT a 3.3 V)
//    Táctil XPT2046 : CS=33  IRQ=35
//    I2C            : SDA=21 SCL=22 (SHT40 0x44, DS3231 0x68,
//                     MPU6050 0x69, EEPROM AT24C32 0x57)
//    OneWire        : 32 (DS18B20, sonda tipo bala)
//    I2S INMP441    : SCK=14  WS=15  SD=39
//    Buzzer activo  : 27
//
//  Sensores integrados:
//    HUMEDAD %HR      <- SHT40
//    Temp. de cámara  <- SHT40 (junto a la barra; dispara alarma ±0.5 C)
//    TEMP. PIEL       <- DS18B20
//    RUIDO dB         <- INMP441 (aprox; calibrar offset si hace falta)
//    TEMP. EXTERIOR   <- termómetro interno del DS3231
//    Hora en cabecera <- DS3231
//    Setpoint         <- persistido en EEPROM AT24C32
//    ALARMA           <- temp fuera de rango o vibración alta (MPU6050)
//    BATERÍA          <- fija 85% (TODO: INA219 cuando se conecte)
// ============================================================

#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <XPT2046_Touchscreen.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ESP_I2S.h>

// ---------- Pines ----------
#define TFT_CS    17
#define TFT_DC    16
#define TFT_RST    4
#define TOUCH_CS  33
#define TOUCH_IRQ 35
#define PIN_BUZZER 27
#define PIN_ONEWIRE 32
#define I2S_SCK   14
#define I2S_WS    15
#define I2S_SD    39

// ---------- Direcciones I2C ----------
#define ADDR_SHT40  0x44
#define ADDR_EEPROM 0x57
#define ADDR_RTC    0x68
#define ADDR_MPU    0x69

// Pon en 1 para ver por serial los valores crudos del táctil
// (sirve para ajustar TS_MINX/MAXX/MINY/MAXY con el lápiz)
#define DEBUG_TOUCH 0

// ---------- Calibración del táctil (valores crudos 0..4095) ----------
// Ajustar tocando las 4 esquinas con DEBUG_TOUCH=1
#define TS_MINX  240
#define TS_MAXX  3800
#define TS_MINY  240
#define TS_MAXY  3800

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);
OneWire oneWire(PIN_ONEWIRE);
DallasTemperature ds18(&oneWire);
I2SClass i2s;

// ---------- Paleta (RGB565) ----------
#define C_FONDO    0xFFFF   // blanco
#define C_TEXTO    0x1946   // gris muy oscuro
#define C_GRIS     0x6B90   // gris medio (etiquetas)
#define C_BORDE    0xE73D   // gris claro (bordes)
#define C_TILE     0xF7BE   // gris casi blanco (fondo de tarjetas)
#define C_AZUL     0x231D   // azul primario
#define C_AZUL_CL  0xDF5F   // azul muy claro (tarjetas de estado)
#define C_VERDE    0x262B   // verde ok
#define C_ROJO     0xEA28   // rojo alarma
#define C_NARANJA  0xFB82   // naranja

// ---------- Distribución en pantalla (320x240) ----------
#define TEMP_X   4
#define TEMP_Y  24
#define TEMP_W 228
#define TEMP_H  92
#define COL_X  236
#define COL_W   80
#define TILE_W  75
#define SEN_Y  122
#define SEN_H   50
#define BTN_Y  178
#define BTN_H   58
static inline int tileX(int i) { return 4 + i * (TILE_W + 4); }

// ---------- Zonas táctiles ----------
// contiene() va dentro del struct para que el preprocesador de Arduino
// no genere prototipos con un tipo aún no declarado
struct Zona {
  int x, y, w, h;
  bool contiene(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};
const Zona Z_SUBIR = { TEMP_X + 10, 44, 48, 48 };
const Zona Z_BAJAR = { TEMP_X + TEMP_W - 58, 44, 48, 48 };
const Zona Z_MODO  = { COL_X, 58, COL_W, 28 };
const Zona Z_BTN[4] = {          // fila inferior
  { tileX(0), BTN_Y, TILE_W, BTN_H },   // ENCENDIDO
  { tileX(1), BTN_Y, TILE_W, BTN_H },   // LUZ
  { tileX(2), BTN_Y, TILE_W, BTN_H },   // SILENCIO
  { tileX(3), BTN_Y, TILE_W, BTN_H },   // CONFIG
};

// ---------- Estado de la incubadora ----------
float setpoint  = 37.0;    // consigna (persistida en EEPROM)
bool  encendido = true;
bool  modoAuto  = true;
bool  luzOn     = false;
bool  silencio  = false;

// Lecturas reales (NAN = sensor sin respuesta -> muestra "--")
float tempCamara = NAN;    // SHT40
float humedad    = NAN;    // SHT40
float tempPiel   = NAN;    // DS18B20
float tempExt    = NAN;    // DS3231 interno
float ruidoDb    = NAN;    // INMP441
float vibraG     = 0;      // MPU6050, desviación de 1 g (filtrada)
int   bateria    = 85;     // TODO: INA219
bool  enAlarma   = false;
byte  horaH = 255, horaM = 255;   // 255 = sin leer aún

// EEPROM: guardar el setpoint 2 s después del último cambio
uint32_t tGuardarSetpoint = 0;

// ============================================================
//  EEPROM AT24C32 — persistencia del setpoint
//  Formato en addr 0: 'S', float (4 bytes), checksum (XOR de los 4)
// ============================================================
bool eepromEscribir(uint16_t addr, const uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR_EEPROM);
  Wire.write(addr >> 8); Wire.write(addr & 0xFF);
  Wire.write(d, n);
  bool ok = (Wire.endTransmission() == 0);
  delay(6);                        // tiempo de escritura interna
  return ok;
}

bool eepromLeer(uint16_t addr, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR_EEPROM);
  Wire.write(addr >> 8); Wire.write(addr & 0xFF);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((int)ADDR_EEPROM, (int)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
  return true;
}

void guardarSetpoint() {
  uint8_t buf[6] = { 'S' };
  memcpy(buf + 1, &setpoint, 4);
  buf[5] = buf[1] ^ buf[2] ^ buf[3] ^ buf[4];
  if (eepromEscribir(0, buf, 6)) Serial.printf("Setpoint %.1f guardado en EEPROM\n", setpoint);
}

void cargarSetpoint() {
  uint8_t buf[6];
  if (!eepromLeer(0, buf, 6) || buf[0] != 'S') return;
  if ((buf[1] ^ buf[2] ^ buf[3] ^ buf[4]) != buf[5]) return;
  float v; memcpy(&v, buf + 1, 4);
  if (v >= 30.0 && v <= 38.0) { setpoint = v; Serial.printf("Setpoint %.1f leido de EEPROM\n", v); }
}

// ============================================================
//  Iconos sencillos con primitivas GFX
// ============================================================
void iconoFlecha(int cx, int cy, bool arriba, uint16_t color) {
  if (arriba) tft.fillTriangle(cx - 9, cy + 5, cx + 9, cy + 5, cx, cy - 7, color);
  else        tft.fillTriangle(cx - 9, cy - 5, cx + 9, cy - 5, cx, cy + 7, color);
}

void iconoPower(int cx, int cy, uint16_t color) {
  tft.drawCircle(cx, cy, 9, color);
  tft.drawCircle(cx, cy, 8, color);
  tft.fillRect(cx - 1, cy - 12, 3, 9, C_TILE);   // "muesca" superior
  tft.fillRoundRect(cx - 1, cy - 12, 3, 10, 1, color);
}

void iconoLuz(int cx, int cy, uint16_t color) {
  tft.fillCircle(cx, cy - 2, 7, color);
  tft.fillRect(cx - 3, cy + 4, 7, 3, color);     // base del bombillo
  tft.drawFastHLine(cx - 2, cy + 8, 5, color);
}

void iconoCampana(int cx, int cy, uint16_t color, bool tachada) {
  tft.fillTriangle(cx - 8, cy + 4, cx + 8, cy + 4, cx, cy - 8, color);
  tft.fillCircle(cx, cy - 7, 3, color);
  tft.fillRect(cx - 8, cy + 3, 17, 2, color);
  tft.fillCircle(cx, cy + 8, 2, color);          // badajo
  if (tachada) {
    tft.drawLine(cx - 10, cy + 9, cx + 10, cy - 10, C_ROJO);
    tft.drawLine(cx - 9,  cy + 9, cx + 11, cy - 10, C_ROJO);
  }
}

void iconoEngranaje(int cx, int cy, uint16_t color) {
  tft.fillCircle(cx, cy, 7, color);
  tft.fillCircle(cx, cy, 3, C_TILE);             // agujero central
  for (int a = 0; a < 360; a += 45) {            // 8 dientes
    float r = a * DEG_TO_RAD;
    tft.fillRect(cx + (int)(9 * cos(r)) - 1, cy + (int)(9 * sin(r)) - 1, 3, 3, color);
  }
}

void iconoBateria(int x, int y, int pct, uint16_t color) {
  tft.drawRoundRect(x, y, 26, 12, 2, C_TEXTO);
  tft.fillRect(x + 26, y + 3, 3, 6, C_TEXTO);    // borne
  int w = map(pct, 0, 100, 0, 22);
  tft.fillRect(x + 2, y + 2, w, 8, color);
}

// ============================================================
//  Dibujo de la interfaz
// ============================================================
void dibujarCabecera() {
  tft.fillRect(0, 0, 320, 22, C_FONDO);
  // corazoncito del logo
  tft.fillCircle(72, 9, 3, C_AZUL);
  tft.fillCircle(78, 9, 3, C_AZUL);
  tft.fillTriangle(69, 11, 81, 11, 75, 18, C_AZUL);
  tft.setTextColor(C_GRIS);
  tft.setTextSize(1);
  tft.setCursor(90, 7);
  tft.print("INCUBADORA NEONATAL");
  tft.drawFastHLine(0, 21, 320, C_BORDE);
}

// Hora del RTC en la esquina superior derecha (solo si cambió)
void dibujarReloj() {
  static byte h0 = 254, m0 = 254;
  if (horaH == h0 && horaM == m0) return;
  h0 = horaH; m0 = horaM;
  tft.fillRect(276, 3, 42, 14, C_FONDO);
  tft.setTextColor(C_TEXTO); tft.setTextSize(1);
  tft.setCursor(280, 7);
  if (horaH == 255) tft.print("--:--");
  else              tft.printf("%02u:%02u", horaH, horaM);
}

// Botones circulares SUBIR/BAJAR del panel de temperatura
void dibujarBotonFlecha(bool arriba) {
  const Zona &z = arriba ? Z_SUBIR : Z_BAJAR;
  int cx = z.x + z.w / 2, cy = z.y + z.h / 2;
  tft.fillCircle(cx, cy, 21, C_FONDO);
  tft.drawCircle(cx, cy, 21, C_BORDE);
  tft.drawCircle(cx, cy, 20, C_BORDE);
  iconoFlecha(cx, cy, arriba, C_AZUL);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  tft.setCursor(cx - 14, cy + 26);
  tft.print(arriba ? "SUBIR" : "BAJAR");
}

void dibujarValorSetpoint() {
  // solo la zona del número, para refrescar sin parpadeo
  tft.fillRect(TEMP_X + 62, 46, 126, 34, C_FONDO);
  tft.setTextColor(encendido ? C_TEXTO : C_GRIS);
  tft.setTextSize(4);
  tft.setCursor(TEMP_X + 62, 48);
  tft.printf("%.1f", setpoint);
  tft.setTextSize(1);
  tft.drawCircle(TEMP_X + 164, 50, 2, C_TEXTO);   // símbolo de grado
  tft.setTextSize(2);
  tft.setCursor(TEMP_X + 169, 50);
  tft.print("C");

  // barra tricolor: frío / rango ok / caliente, con marcador
  tft.fillRect(50, 90, 140, 10, C_FONDO);
  tft.fillRoundRect(50, 93, 46, 5, 2, C_AZUL);
  tft.fillRect(96, 93, 47, 5, C_VERDE);
  tft.fillRoundRect(143, 93, 46, 5, 2, C_NARANJA);
  int mx = map((int)(setpoint * 10), 360, 380, 52, 186);
  mx = constrain(mx, 52, 186);
  tft.fillCircle(mx, 95, 4, C_TEXTO);

  dibujarLineaCamara();
}

// Línea bajo la barra: temperatura real de la cámara (SHT40) + rango
void dibujarLineaCamara() {
  char buf[40];
  tft.fillRect(TEMP_X + 2, 103, TEMP_W - 4, 11, C_FONDO);
  tft.setTextSize(1);
  if (isnan(tempCamara)) snprintf(buf, sizeof buf, "Cam --.- C  (%.1f - %.1f C)", setpoint - 0.5, setpoint + 0.5);
  else snprintf(buf, sizeof buf, "Cam %.1f C  (%.1f - %.1f C)", tempCamara, setpoint - 0.5, setpoint + 0.5);
  bool fuera = !isnan(tempCamara) && fabs(tempCamara - setpoint) > 0.5;
  tft.setTextColor(fuera ? C_ROJO : C_GRIS);
  int lw = strlen(buf) * 6;
  tft.setCursor(TEMP_X + (TEMP_W - lw) / 2, 105);
  tft.print(buf);
}

void dibujarPanelTemp() {
  tft.drawRoundRect(TEMP_X, TEMP_Y, TEMP_W, TEMP_H, 8, C_BORDE);
  tft.setTextColor(C_TEXTO); tft.setTextSize(1);
  tft.setCursor(TEMP_X + (TEMP_W - 72) / 2, TEMP_Y + 5);
  tft.print("TEMPERATURA");
  // termometrito
  tft.drawCircle(TEMP_X + 52, 60, 3, C_ROJO);
  tft.drawFastVLine(TEMP_X + 52, 50, 8, C_ROJO);

  dibujarBotonFlecha(true);
  dibujarBotonFlecha(false);
  dibujarValorSetpoint();
}

void dibujarEstado() {
  bool alarma = encendido && enAlarma;
  tft.fillRoundRect(COL_X, 24, COL_W, 30, 4, C_AZUL_CL);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  tft.setCursor(COL_X + 22, 28); tft.print("ESTADO");
  if (!encendido) {
    tft.fillCircle(COL_X + 8, 44, 3, C_GRIS);
    tft.setTextColor(C_GRIS);
    tft.setCursor(COL_X + 15, 40); tft.print("Apagado");
  } else if (alarma) {
    tft.fillCircle(COL_X + 8, 44, 3, C_ROJO);
    tft.setTextColor(C_ROJO);
    tft.setCursor(COL_X + 15, 40); tft.print("ALARMA");
  } else {
    tft.fillCircle(COL_X + 8, 44, 3, C_VERDE);
    tft.setTextColor(C_VERDE);
    tft.setCursor(COL_X + 15, 40); tft.print("Estable");
  }
}

void dibujarModo() {
  tft.fillRoundRect(COL_X, 58, COL_W, 28, 4, C_TILE);
  tft.drawRoundRect(COL_X, 58, COL_W, 28, 4, C_BORDE);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  tft.setCursor(COL_X + 27, 61); tft.print("MODO");
  tft.setTextColor(C_AZUL);
  if (modoAuto) { tft.setCursor(COL_X + 10, 73); tft.print("Automatico"); }
  else          { tft.setCursor(COL_X + 20, 73); tft.print("Manual"); }
}

void dibujarTempPiel() {
  tft.fillRoundRect(COL_X, 90, COL_W, 26, 4, C_TILE);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  tft.setCursor(COL_X + 10, 93); tft.print("TEMP. PIEL");
  tft.setTextColor(C_TEXTO);
  tft.setCursor(COL_X + 19, 104);
  if (isnan(tempPiel)) tft.print("--.- C");
  else                 tft.printf("%.1f C", tempPiel);
}

// Tarjeta de sensor: etiqueta arriba, valor grande abajo
void dibujarTileSensor(int i, const char *etiq, const char *unidad) {
  int x = tileX(i);
  tft.drawRoundRect(x, SEN_Y, TILE_W, SEN_H, 6, C_BORDE);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  int lw = strlen(etiq) * 6;
  tft.setCursor(x + (TILE_W - lw) / 2, SEN_Y + 5);
  tft.print(etiq);
  lw = strlen(unidad) * 6;
  tft.setCursor(x + (TILE_W - lw) / 2, SEN_Y + 15);
  tft.print(unidad);
}

void valorTileSensor(int i, const char *txt) {
  int x = tileX(i);
  tft.fillRect(x + 3, SEN_Y + 26, TILE_W - 6, 18, C_FONDO);
  tft.setTextColor(C_TEXTO); tft.setTextSize(2);
  int lw = strlen(txt) * 12;
  tft.setCursor(x + (TILE_W - lw) / 2, SEN_Y + 28);
  tft.print(txt);
}

// ¿cambió el valor lo suficiente para redibujar? (maneja NAN)
bool cambio(float a, float b, float umbral) {
  if (isnan(a) && isnan(b)) return false;
  if (isnan(a) || isnan(b)) return true;
  return fabs(a - b) >= umbral;
}

void fmtValor(char *buf, size_t n, float v, int decimales) {
  if (isnan(v)) snprintf(buf, n, "--");
  else if (decimales == 0) snprintf(buf, n, "%.0f", v);
  else snprintf(buf, n, "%.1f", v);
}

void refrescarSensores(bool forzar) {
  static float h0 = -99, r0 = -99, e0 = -99; static int b0 = -1;
  char buf[10];
  if (forzar || cambio(humedad, h0, 0.5)) {
    h0 = humedad; fmtValor(buf, sizeof buf, humedad, 0);
    valorTileSensor(0, buf);
  }
  if (forzar || cambio(ruidoDb, r0, 1.0)) {
    r0 = ruidoDb; fmtValor(buf, sizeof buf, ruidoDb, 0);
    valorTileSensor(1, buf);
  }
  if (forzar || cambio(tempExt, e0, 0.2)) {
    e0 = tempExt; fmtValor(buf, sizeof buf, tempExt, 1);
    valorTileSensor(2, buf);
  }
  if (forzar || bateria != b0) {
    b0 = bateria;
    int x = tileX(3);
    tft.fillRect(x + 3, SEN_Y + 26, TILE_W - 6, 18, C_FONDO);
    uint16_t c = bateria > 30 ? C_VERDE : (bateria > 15 ? C_NARANJA : C_ROJO);
    iconoBateria(x + 6, SEN_Y + 29, bateria, c);
    tft.setTextColor(C_TEXTO); tft.setTextSize(1);
    tft.setCursor(x + 40, SEN_Y + 31);
    tft.printf("%d%%", bateria);
  }
}

void dibujarSensores() {
  dibujarTileSensor(0, "HUMEDAD", "%HR");
  dibujarTileSensor(1, "RUIDO", "dB");
  dibujarTileSensor(2, "TEMP.", "EXTERIOR");
  // batería se dibuja distinto (icono + %)
  int x = tileX(3);
  tft.drawRoundRect(x, SEN_Y, TILE_W, SEN_H, 6, C_BORDE);
  tft.setTextColor(C_GRIS); tft.setTextSize(1);
  tft.setCursor(x + 16, SEN_Y + 5); tft.print("NIVEL");
  tft.setCursor(x + 10, SEN_Y + 15); tft.print("BATERIA");
  refrescarSensores(true);
}

// Botón inferior. `activo` invierte los colores (toggle encendido)
void dibujarBoton(int i, const char *etiq, bool activo) {
  const Zona &z = Z_BTN[i];
  uint16_t fondo = activo ? C_AZUL : C_TILE;
  uint16_t tinta = activo ? C_FONDO : C_TEXTO;
  tft.fillRoundRect(z.x, z.y, z.w, z.h, 8, fondo);
  tft.drawRoundRect(z.x, z.y, z.w, z.h, 8, C_BORDE);
  int cx = z.x + z.w / 2, cy = z.y + 22;
  switch (i) {
    case 0: iconoPower(cx, cy, encendido ? (activo ? C_FONDO : C_VERDE) : C_ROJO); break;
    case 1: iconoLuz(cx, cy - 2, tinta); break;
    case 2: iconoCampana(cx, cy, tinta, silencio); break;
    case 3: iconoEngranaje(cx, cy, tinta); break;
  }
  tft.setTextColor(tinta); tft.setTextSize(1);
  int lw = strlen(etiq) * 6;
  tft.setCursor(cx - lw / 2, z.y + z.h - 13);
  tft.print(etiq);
}

void dibujarBotones() {
  dibujarBoton(0, "ENCENDIDO", false);
  dibujarBoton(1, "LUZ", luzOn);
  dibujarBoton(2, "SILENCIO", silencio);
  dibujarBoton(3, "CONFIG.", false);
}

void dibujarTodo() {
  tft.fillScreen(C_FONDO);
  dibujarCabecera();
  dibujarReloj();
  dibujarPanelTemp();
  dibujarEstado();
  dibujarModo();
  dibujarTempPiel();
  dibujarSensores();
  dibujarBotones();
}

// ============================================================
//  Lectura de sensores reales
// ============================================================

// SHT40: comando 0xFD (alta precisión), 10 ms después 6 bytes
void leerSHT40() {
  Wire.beginTransmission(ADDR_SHT40);
  Wire.write(0xFD);
  if (Wire.endTransmission() != 0) { tempCamara = NAN; humedad = NAN; return; }
  delay(10);
  if (Wire.requestFrom((int)ADDR_SHT40, 6) != 6) { tempCamara = NAN; humedad = NAN; return; }
  uint16_t rt = (Wire.read() << 8) | Wire.read(); Wire.read();   // CRC ignorado
  uint16_t rh = (Wire.read() << 8) | Wire.read(); Wire.read();
  tempCamara = -45.0 + 175.0 * rt / 65535.0;
  humedad    = constrain(-6.0 + 125.0 * rh / 65535.0, 0.0, 100.0);
}

// DS3231: hora (regs 0-2) y temperatura interna (regs 0x11-0x12)
byte bcd2dec(byte b) { return (b >> 4) * 10 + (b & 0x0F); }

void leerRTC() {
  Wire.beginTransmission(ADDR_RTC);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) { tempExt = NAN; horaH = 255; return; }
  Wire.requestFrom((int)ADDR_RTC, 3);
  Wire.read();                                   // segundos (no se muestran)
  horaM = bcd2dec(Wire.read());
  horaH = bcd2dec(Wire.read() & 0x3F);

  Wire.beginTransmission(ADDR_RTC);
  Wire.write(0x11);
  if (Wire.endTransmission() != 0) { tempExt = NAN; return; }
  Wire.requestFrom((int)ADDR_RTC, 2);
  int8_t e = Wire.read();
  tempExt = e + (Wire.read() >> 6) * 0.25;
}

// DS18B20: conversión asíncrona (se pide y se recoge al ciclo siguiente)
void leerDS18B20() {
  static bool pedida = false;
  static uint32_t tPedida = 0;
  if (!pedida) { ds18.requestTemperatures(); pedida = true; tPedida = millis(); return; }
  if (millis() - tPedida < 400) return;          // 11 bits ~ 375 ms
  float t = ds18.getTempCByIndex(0);
  tempPiel = (t <= -100) ? NAN : t;              // -127 = sonda desconectada
  pedida = false;
}

// INMP441: RMS de un bloque -> dB SPL aproximado
// (sensibilidad -26 dBFS @ 94 dB SPL => SPL ~ dBFS + 120; calibrar si hace falta)
void leerRuido() {
  static int32_t buf[256];
  size_t n = i2s.readBytes((char *)buf, sizeof(buf));
  int cnt = n / 4;
  if (cnt < 32) return;                          // sin datos suficientes, conserva valor
  double suma = 0;
  for (int i = 0; i < cnt; i++) {
    int32_t s = buf[i] >> 8;                     // dato útil: 24 bits altos
    suma += (double)s * s;
  }
  double rms = sqrt(suma / cnt);
  if (rms < 1) rms = 1;
  float db = 20.0 * log10(rms / 8388608.0) + 120.0;
  ruidoDb = constrain(db, 20.0f, 120.0f);
}

// MPU6050: magnitud de aceleración; vibración = desviación de 1 g filtrada
void leerVibracion() {
  Wire.beginTransmission(ADDR_MPU);
  Wire.write(0x3B);
  if (Wire.endTransmission() != 0) { vibraG = 0; return; }
  if (Wire.requestFrom((int)ADDR_MPU, 6) != 6) { vibraG = 0; return; }
  int16_t ax = (Wire.read() << 8) | Wire.read();
  int16_t ay = (Wire.read() << 8) | Wire.read();
  int16_t az = (Wire.read() << 8) | Wire.read();
  float g = sqrt((float)ax * ax + (float)ay * ay + (float)az * az) / 16384.0;
  vibraG = 0.7 * vibraG + 0.3 * fabs(g - 1.0);   // filtro simple
}

void leerSensores() {
  leerSHT40();
  leerRTC();
  leerDS18B20();
  leerRuido();
  leerVibracion();

  // Alarma: cámara fuera de rango o vibración fuerte (transporte)
  bool tempMal = !isnan(tempCamara) && fabs(tempCamara - setpoint) > 0.5;
  bool vibMal  = vibraG > 0.25;
  enAlarma = tempMal || vibMal;
}

// ============================================================
//  Táctil
// ============================================================
void bip(int ms) {
  if (silencio) return;
  digitalWrite(PIN_BUZZER, HIGH);
  delay(ms);
  digitalWrite(PIN_BUZZER, LOW);
}

// Convierte lectura cruda a coordenadas de pantalla
bool leerToque(int &sx, int &sy) {
  if (!ts.touched()) return false;
  TS_Point p = ts.getPoint();
#if DEBUG_TOUCH
  Serial.printf("raw x=%d y=%d z=%d\n", p.x, p.y, p.z);
#endif
  sx = map(p.x, TS_MINX, TS_MAXX, 0, 320);
  sy = map(p.y, TS_MINY, TS_MAXY, 0, 240);
  sx = constrain(sx, 0, 319);
  sy = constrain(sy, 0, 239);
  return true;
}

void manejarToque(int x, int y) {
  if (Z_SUBIR.contiene(x, y)) {
    if (setpoint < 38.0) setpoint += 0.1;
    bip(15); dibujarValorSetpoint();
    tGuardarSetpoint = millis() + 2000;
    Serial.printf("Setpoint: %.1f C\n", setpoint);
  }
  else if (Z_BAJAR.contiene(x, y)) {
    if (setpoint > 30.0) setpoint -= 0.1;
    bip(15); dibujarValorSetpoint();
    tGuardarSetpoint = millis() + 2000;
    Serial.printf("Setpoint: %.1f C\n", setpoint);
  }
  else if (Z_MODO.contiene(x, y)) {
    modoAuto = !modoAuto;
    bip(15); dibujarModo();
    Serial.printf("Modo: %s\n", modoAuto ? "AUTO" : "MANUAL");
  }
  else if (Z_BTN[0].contiene(x, y)) {          // ENCENDIDO
    encendido = !encendido;
    bip(30);
    // TODO: al apagar, cortar el rele maestro (GPIO13) y PWM del PTC
    dibujarBoton(0, "ENCENDIDO", false);
    dibujarEstado(); dibujarValorSetpoint();
    Serial.printf("Sistema: %s\n", encendido ? "ON" : "OFF");
  }
  else if (Z_BTN[1].contiene(x, y)) {          // LUZ
    luzOn = !luzOn;
    bip(15); dibujarBoton(1, "LUZ", luzOn);
    // TODO: encender la luz de la camara
    Serial.printf("Luz: %s\n", luzOn ? "ON" : "OFF");
  }
  else if (Z_BTN[2].contiene(x, y)) {          // SILENCIO
    silencio = !silencio;
    bip(15);                                   // bip() ya respeta el flag
    dibujarBoton(2, "SILENCIO", silencio);
    Serial.printf("Silencio: %s\n", silencio ? "ON" : "OFF");
  }
  else if (Z_BTN[3].contiene(x, y)) {          // CONFIG
    bip(15);
    Serial.println("Config: pantalla pendiente");
    // TODO: pantalla de configuracion (hora RTC, calibraciones...)
  }
#if DEBUG_TOUCH
  tft.fillCircle(x, y, 2, C_ROJO);             // marca donde registro el toque
#endif
}

// ============================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(21, 22);
  Wire.setClock(100000);

  // MPU6050: sacarlo de sleep
  Wire.beginTransmission(ADDR_MPU);
  Wire.write(0x6B); Wire.write(0x00);
  Wire.endTransmission();

  // DS18B20: 11 bits (~375 ms), conversión sin bloqueo
  ds18.begin();
  ds18.setResolution(11);
  ds18.setWaitForConversion(false);

  // INMP441 por I2S (solo RX)
  i2s.setPins(I2S_SCK, I2S_WS, -1, I2S_SD);
  if (!i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("I2S (INMP441) no inicializo");
  }

  cargarSetpoint();                            // consigna desde EEPROM

  tft.init(240, 320);          // panel nativo 240x320
  tft.setSPISpeed(40000000);
  tft.setRotation(3);          // apaisado (verificado con tft_diag2)
  ts.begin();
  ts.setRotation(3);           // misma orientacion que la pantalla

  leerSensores();              // primera lectura antes de pintar
  dibujarTodo();
  Serial.println("UI incubadora lista. Toca la pantalla.");
}

void loop() {
  static uint32_t tSensores = 0, tToque = 0, tAlarma = 0;
  uint32_t ahora = millis();

  // --- táctil, con anti-rebote de 200 ms ---
  int x, y;
  if (ahora - tToque > 200 && leerToque(x, y)) {
    tToque = ahora;
    manejarToque(x, y);
  }

  // --- refresco de lecturas cada 500 ms ---
  if (ahora - tSensores > 500) {
    tSensores = ahora;
    bool alarmaAntes = enAlarma;
    float camaraAntes = tempCamara;
    float pielAntes = tempPiel;
    leerSensores();
    refrescarSensores(false);
    if (cambio(tempPiel, pielAntes, 0.1)) dibujarTempPiel();
    if (cambio(tempCamara, camaraAntes, 0.1)) dibujarLineaCamara();
    if (enAlarma != alarmaAntes) dibujarEstado();
    dibujarReloj();
  }

  // --- guardar setpoint en EEPROM 2 s después del último cambio ---
  if (tGuardarSetpoint && ahora > tGuardarSetpoint) {
    tGuardarSetpoint = 0;
    guardarSetpoint();
  }

  // --- pitido de alarma cada 2 s si no está silenciada ---
  if (encendido && enAlarma && !silencio && ahora - tAlarma > 2000) {
    tAlarma = ahora;
    bip(80);
  }
}
