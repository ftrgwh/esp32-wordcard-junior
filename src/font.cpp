#include "font.h"

const FontGlyph* findGlyph(const FontSet& f, uint32_t cp) {
  uint16_t lo = 0;
  uint16_t hi = f.count;
  while (lo < hi) {
    const uint16_t mid = (uint16_t)(lo + (hi - lo) / 2);
    const uint32_t c = f.glyphs[mid].cp;
    if (c == cp) return &f.glyphs[mid];
    if (c < cp) lo = (uint16_t)(mid + 1); else hi = mid;
  }
  return nullptr;
}
