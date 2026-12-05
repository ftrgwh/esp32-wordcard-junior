#pragma once

#include <stdint.h>
#include <stddef.h>

// Minimal, dependency-free ST7735 driver (SPI, 16-bit colour, no framebuffer).
namespace lcd {

void init();
int  width();
int  height();

void fillScreen(uint16_t color);
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void drawHLine(int16_t x, int16_t y, int16_t w, uint16_t color);

// Address window + raw pixel push. Coordinates are always screen coordinates
// (rotation already applied by init()).
void setWindow(int16_t x, int16_t y, int16_t w, int16_t h);
void pushPixels(const uint16_t* px, size_t n);
void pushColor(uint16_t color, size_t n);

void backlight(bool on);
void setRotation(uint8_t r);

}  // namespace lcd
