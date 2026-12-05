#include "gfx.h"

#include "config.h"
#include "lcd.h"

namespace gfx {

uint16_t missingGlyphs = 0;

namespace {

// Biggest glyph we ever generate: 24x24.
uint16_t s_buf[24 * 24];

int decodeUtf8(const char* s, uint32_t* cp) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(s);
  if (p[0] < 0x80) { *cp = p[0]; return 1; }
  if ((p[0] & 0xE0) == 0xC0 && p[1]) {
    *cp = ((uint32_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
    return 2;
  }
  if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
    *cp = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) |
          (p[2] & 0x3F);
    return 3;
  }
  if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
    *cp = ((uint32_t)(p[0] & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
          ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F);
    return 4;
  }
  *cp = '?';
  return 1;
}

void blitGlyph(const FontSet& f, int x, int y, const FontGlyph& g, uint16_t fg,
               uint16_t bg) {
  if (g.w == 0 || g.h == 0 || g.w > 24 || g.h > 24) return;
  const int stride = (g.w + 7) / 8;
  const uint8_t* bits = f.bits + g.off;
  for (int row = 0; row < g.h; ++row) {
    const uint8_t* rp = bits + row * stride;
    uint16_t* op = s_buf + row * g.w;
    for (int col = 0; col < g.w; ++col) {
      const bool on = (rp[col >> 3] >> (7 - (col & 7))) & 1;
      op[col] = on ? fg : bg;
    }
  }
  lcd::setWindow(x, y, g.w, g.h);
  lcd::pushPixels(s_buf, (size_t)g.w * g.h);
}

// Draws one character, returns its advance. Unknown characters become a red
// '?' so a stale font table is visible instead of silent blanks.
int drawChar(const FontSet& f, int x, int y, uint32_t cp, uint16_t fg,
             uint16_t bg) {
  const FontGlyph* g = findGlyph(f, cp);
  if (g) {
    blitGlyph(f, x, y, *g, fg, bg);
    return g->w;
  }
  if (cp != ' ') ++missingGlyphs;
  const FontGlyph* q = findGlyph(f, '?');
  if (!q) {
    lcd::fillRect(x, y + 2, 8, 12, COL_MISSING);
    return 10;
  }
  blitGlyph(f, x, y, *q, COL_MISSING, bg);
  return q->w;
}

}  // namespace

int textWidth(const FontSet& f, const char* utf8) {
  const FontGlyph* fallback = findGlyph(f, '?');
  int w = 0;
  const char* p = utf8;
  while (*p && *p != '\n') {
    uint32_t cp;
    p += decodeUtf8(p, &cp);
    const FontGlyph* g = findGlyph(f, cp);
    if (!g) g = fallback;
    w += g ? g->w : 10;
  }
  return w;
}

int drawText(const FontSet& f, int x, int y, const char* utf8, uint16_t fg,
             uint16_t bg) {
  const int x0 = x;
  const char* p = utf8;
  while (*p && *p != '\n') {
    uint32_t cp;
    p += decodeUtf8(p, &cp);
    x += drawChar(f, x, y, cp, fg, bg);
  }
  return x - x0;
}

int drawTextMax(const FontSet& f, int x, int y, const char* utf8, int maxW,
                uint16_t fg, uint16_t bg) {
  const FontGlyph* fallback = findGlyph(f, '?');
  const int x0 = x;
  const char* p = utf8;
  while (*p && *p != '\n') {
    uint32_t cp;
    p += decodeUtf8(p, &cp);
    const FontGlyph* g = findGlyph(f, cp);
    if (!g) g = fallback;
    const int adv = g ? g->w : 10;
    if (x + adv - x0 > maxW) break;
    x += drawChar(f, x, y, cp, fg, bg);
  }
  return x - x0;
}

int fitWidth(const FontSet& f, const char* utf8, int maxW) {
  int w = 0;
  const char* p = utf8;
  while (*p && *p != '\n') {
    uint32_t cp;
    p += decodeUtf8(p, &cp);
    const FontGlyph* g = findGlyph(f, cp);
    const int adv = g ? g->w : 10;
    if (w + adv > maxW) break;
    w += adv;
  }
  return w;
}

int drawWrapped(const FontSet& f, int x0, int y0, int maxW, int lineH,
                int maxLines, const char* utf8, uint16_t fg, uint16_t bg) {
  int line = 0;
  int x = x0;
  int y = y0;
  const char* p = utf8;

  while (*p && line < maxLines) {
    uint32_t cp;
    const int len = decodeUtf8(p, &cp);

    if (cp == '\n') {
      ++line;
      x = x0;
      y += lineH;
      p += len;
      continue;
    }
    // No leading spaces on a fresh line.
    if (cp == ' ' && x == x0) {
      p += len;
      continue;
    }
    const FontGlyph* g = findGlyph(f, cp);
    const int adv = g ? g->w : 10;
    if (x > x0 && x + adv > x0 + maxW) {
      ++line;
      x = x0;
      y += lineH;
      continue;  // re-process this character on the next line
    }
    x += drawChar(f, x, y, cp, fg, bg);
    p += len;
  }

  // Everything after the last visible line -> ellipsis.
  while (*p == ' ' || *p == '\n') p += 1;
  if (*p && line == maxLines - 1) {
    const FontGlyph* e = findGlyph(f, 0x2026);
    const FontGlyph* d = findGlyph(f, '.');
    if (e && x + e->w <= x0 + maxW) {
      drawChar(f, x, y, 0x2026, fg, bg);
    } else if (d && x + 3 * d->w <= x0 + maxW) {
      drawChar(f, x, y, '.', fg, bg);
      drawChar(f, x + d->w, y, '.', fg, bg);
      drawChar(f, x + 2 * d->w, y, '.', fg, bg);
    }
  }
  return line + 1;
}

}  // namespace gfx
