#pragma once

#include <stdint.h>

#include "font.h"

// Text helpers. All strings are UTF-8.  `bg` is painted inside every glyph
// cell, so text drawn over a known-colour area needs no pre-clearing.
namespace gfx {

extern uint16_t missingGlyphs;  // increments for every character not in the font

int textWidth(const FontSet& f, const char* utf8);

// Draws one line (no wrapping, '\n' ignored). Returns the advance in pixels.
int drawText(const FontSet& f, int x, int y, const char* utf8, uint16_t fg,
             uint16_t bg);

// Same as drawText but stops before exceeding maxW pixels (no wrapping).
int drawTextMax(const FontSet& f, int x, int y, const char* utf8, int maxW,
                uint16_t fg, uint16_t bg);

// Greedy wrap at `maxW` pixels. Returns the number of lines drawn.
int drawWrapped(const FontSet& f, int x, int y, int maxW, int lineH,
                int maxLines, const char* utf8, uint16_t fg, uint16_t bg);

// Total advance of the widest prefix that fits maxW (used to pick a font size).
int fitWidth(const FontSet& f, const char* utf8, int maxW);

}  // namespace gfx
