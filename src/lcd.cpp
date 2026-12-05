// Minimal ST7735 driver: SPI, 16-bit colour, no framebuffer, no libraries
// beyond the Arduino core.  Written for the 1.8" 128x160 "red tab" modules but
// the usual variants are supported through the defines in config.h.
#include "lcd.h"

#include <Arduino.h>
#include <SPI.h>

#include "config.h"

namespace {

// ST7735 command set (only what we use)
constexpr uint8_t CMD_SWRESET = 0x01;
constexpr uint8_t CMD_SLPOUT  = 0x11;
constexpr uint8_t CMD_NORON   = 0x13;
constexpr uint8_t CMD_INVOFF  = 0x20;
constexpr uint8_t CMD_INVON   = 0x21;
constexpr uint8_t CMD_DISPON  = 0x29;
constexpr uint8_t CMD_CASET   = 0x2A;
constexpr uint8_t CMD_RASET   = 0x2B;
constexpr uint8_t CMD_RAMWR   = 0x2C;
constexpr uint8_t CMD_MADCTL  = 0x36;
constexpr uint8_t CMD_COLMOD  = 0x3A;
constexpr uint8_t CMD_FRMCTR1 = 0xB1;
constexpr uint8_t CMD_FRMCTR2 = 0xB2;
constexpr uint8_t CMD_FRMCTR3 = 0xB3;
constexpr uint8_t CMD_INVCTR  = 0xB4;
constexpr uint8_t CMD_PWCTR1  = 0xC0;
constexpr uint8_t CMD_PWCTR2  = 0xC1;
constexpr uint8_t CMD_PWCTR3  = 0xC2;
constexpr uint8_t CMD_PWCTR4  = 0xC3;
constexpr uint8_t CMD_PWCTR5  = 0xC4;
constexpr uint8_t CMD_VMCTR1  = 0xC5;
constexpr uint8_t CMD_GMCTRP1 = 0xE0;
constexpr uint8_t CMD_GMCTRN1 = 0xE1;

constexpr uint8_t MADCTL_MY  = 0x80;
constexpr uint8_t MADCTL_MX  = 0x40;
constexpr uint8_t MADCTL_MV  = 0x20;
constexpr uint8_t MADCTL_BGR = 0x08;

uint8_t s_rotation = 0;
int16_t s_w = SCREEN_W;
int16_t s_h = SCREEN_H;
int16_t s_xstart = 0;
int16_t s_ystart = 0;

inline void csLow()  { digitalWrite(TFT_CS, LOW); }
inline void csHigh() { digitalWrite(TFT_CS, HIGH); }

void cmd(uint8_t c) {
  csLow();
  digitalWrite(TFT_DC, LOW);
  SPI.write(c);
  csHigh();
}

void data(const uint8_t* d, size_t n) {
  csLow();
  digitalWrite(TFT_DC, HIGH);
  SPI.writeBytes(d, n);
  csHigh();
}

void data1(uint8_t d) { data(&d, 1); }

void cmdData(uint8_t c, const uint8_t* d, size_t n) {
  csLow();
  digitalWrite(TFT_DC, LOW);
  SPI.write(c);
  digitalWrite(TFT_DC, HIGH);
  SPI.writeBytes(d, n);
  csHigh();
}

void cmdData1(uint8_t c, uint8_t d) { cmdData(c, &d, 1); }

}  // namespace

namespace lcd {

void setRotation(uint8_t r) {
  s_rotation = r & 3;
  uint8_t madctl = 0;
  switch (s_rotation) {
    case 0: madctl = MADCTL_MX | MADCTL_MY; s_w = 128; s_h = 160; break;
    case 1: madctl = MADCTL_MY | MADCTL_MV; s_w = 160; s_h = 128; break;
    case 2: madctl = 0;                     s_w = 128; s_h = 160; break;
    default: madctl = MADCTL_MX | MADCTL_MV; s_w = 160; s_h = 128; break;
  }
  if (TFT_COLOR_BGR) madctl |= MADCTL_BGR;
  s_xstart = TFT_OFFSET_X;
  s_ystart = TFT_OFFSET_Y;
  cmdData1(CMD_MADCTL, madctl);
}

void init() {
  pinMode(TFT_CS, OUTPUT);
  pinMode(TFT_DC, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(TFT_DC, HIGH);

  if (TFT_RST >= 0) {
    pinMode(TFT_RST, OUTPUT);
    digitalWrite(TFT_RST, HIGH);
    delay(5);
    digitalWrite(TFT_RST, LOW);
    delay(20);
    digitalWrite(TFT_RST, HIGH);
    delay(120);
  }

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, -1);
  SPI.beginTransaction(SPISettings(SPI_FREQUENCY, MSBFIRST, SPI_MODE0));

  cmd(CMD_SWRESET);
  delay(150);

  cmd(CMD_SLPOUT);
  delay(120);

  const uint8_t frmctr1[] = {0x01, 0x2C, 0x2D};
  cmdData(CMD_FRMCTR1, frmctr1, sizeof(frmctr1));
  cmdData(CMD_FRMCTR2, frmctr1, sizeof(frmctr1));
  const uint8_t frmctr3[] = {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D};
  cmdData(CMD_FRMCTR3, frmctr3, sizeof(frmctr3));

  cmdData1(CMD_INVCTR, 0x07);

  const uint8_t pwctr1[] = {0xA2, 0x02, 0x84};
  cmdData(CMD_PWCTR1, pwctr1, sizeof(pwctr1));
  cmdData1(CMD_PWCTR2, 0xC5);
  const uint8_t pwctr3[] = {0x0A, 0x00};
  cmdData(CMD_PWCTR3, pwctr3, sizeof(pwctr3));
  const uint8_t pwctr4[] = {0x8A, 0x2A};
  cmdData(CMD_PWCTR4, pwctr4, sizeof(pwctr4));
  const uint8_t pwctr5[] = {0x8A, 0xEE};
  cmdData(CMD_PWCTR5, pwctr5, sizeof(pwctr5));
  cmdData1(CMD_VMCTR1, 0x0E);

  if (TFT_INVERT) cmd(CMD_INVON); else cmd(CMD_INVOFF);

  setRotation(TFT_ROTATION);
  cmdData1(CMD_COLMOD, 0x05);  // 16 bit / pixel

  const uint8_t gmctrp1[] = {0x0F, 0x1A, 0x0F, 0x18, 0x2F, 0x28, 0x20, 0x22,
                             0x1F, 0x1B, 0x23, 0x37, 0x00, 0x07, 0x02, 0x10};
  cmdData(CMD_GMCTRP1, gmctrp1, sizeof(gmctrp1));
  const uint8_t gmctrn1[] = {0x0F, 0x1B, 0x0F, 0x17, 0x33, 0x2C, 0x29, 0x2E,
                             0x30, 0x30, 0x39, 0x3F, 0x00, 0x07, 0x03, 0x10};
  cmdData(CMD_GMCTRN1, gmctrn1, sizeof(gmctrn1));

  cmd(CMD_NORON);
  delay(10);
  cmd(CMD_DISPON);
  delay(100);

  fillScreen(COL_BG);
}

int width()  { return s_w; }
int height() { return s_h; }

void setWindow(int16_t x, int16_t y, int16_t w, int16_t h) {
  if (w <= 0 || h <= 0) return;
  int16_t x0 = x + s_xstart;
  int16_t y0 = y + s_ystart;
  int16_t x1 = x + w - 1 + s_xstart;
  int16_t y1 = y + h - 1 + s_ystart;

  const uint8_t caset[] = {(uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF),
                           (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF)};
  cmdData(CMD_CASET, caset, sizeof(caset));
  const uint8_t raset[] = {(uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
                           (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF)};
  cmdData(CMD_RASET, raset, sizeof(raset));
  cmd(CMD_RAMWR);
}

void pushPixels(const uint16_t* px, size_t n) {
  // ST7735 wants 16-bit big-endian; convert in small chunks to keep memory flat.
  uint8_t buf[128];
  while (n) {
    size_t c = n > (sizeof(buf) / 2) ? (sizeof(buf) / 2) : n;
    for (size_t i = 0; i < c; ++i) {
      uint16_t v = px[i];
      buf[2 * i] = (uint8_t)(v >> 8);
      buf[2 * i + 1] = (uint8_t)(v & 0xFF);
    }
    csLow();
    digitalWrite(TFT_DC, HIGH);
    SPI.writeBytes(buf, c * 2);
    csHigh();
    px += c;
    n -= c;
  }
}

void pushColor(uint16_t color, size_t n) {
  uint8_t buf[128];
  const uint8_t hi = (uint8_t)(color >> 8);
  const uint8_t lo = (uint8_t)(color & 0xFF);
  for (size_t i = 0; i < sizeof(buf); i += 2) {
    buf[i] = hi;
    buf[i + 1] = lo;
  }
  while (n) {
    size_t c = n > (sizeof(buf) / 2) ? (sizeof(buf) / 2) : n;
    csLow();
    digitalWrite(TFT_DC, HIGH);
    SPI.writeBytes(buf, c * 2);
    csHigh();
    n -= c;
  }
}

void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > s_w) w = s_w - x;
  if (y + h > s_h) h = s_h - y;
  if (w <= 0 || h <= 0) return;
  setWindow(x, y, w, h);
  pushColor(color, (size_t)w * (size_t)h);
}

void drawHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  fillRect(x, y, w, 1, color);
}

void fillScreen(uint16_t color) { fillRect(0, 0, s_w, s_h, color); }

void backlight(bool on) {
#if TFT_BL >= 0
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, (TFT_BL_ON ? on : !on) ? HIGH : LOW);
#else
  (void)on;
#endif
}

}  // namespace lcd
