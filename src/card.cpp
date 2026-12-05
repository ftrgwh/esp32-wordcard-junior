#include "card.h"

#include <Arduino.h>
#include <Preferences.h>
#include <stdio.h>

#include "config.h"
#include "font.h"
#include "gfx.h"
#include "lcd.h"
#include "words.h"

namespace card {
namespace {

int s_index = 0;
bool s_pendingSave = false;
uint32_t s_lastSave = 0;
Preferences s_prefs;

void drawErrorScreen(const char* line1, const char* line2) {
  lcd::fillScreen(COL_BG);
  gfx::drawText(fontWord, MARGIN_X, 8, "No words", COL_MISSING, COL_BG);
  gfx::drawWrapped(fontBody, MARGIN_X, 44, SCREEN_W - 2 * MARGIN_X, 18, 3, line1,
                   COL_MEAN, COL_BG);
  gfx::drawWrapped(fontBody, MARGIN_X, 96, SCREEN_W - 2 * MARGIN_X, 16, 1, line2,
                   COL_PHON, COL_BG);
}

// Position of a word inside the current page (5 left, then 5 right).
void pageSlot(int idx, int* x, int* y) {
  const int first = (s_index / LIST_WORDS) * LIST_WORDS;
  const int slot = idx - first;           // 0..9
  const int col = slot / LIST_ROWS;       // 0 = left, 1 = right
  const int row = slot % LIST_ROWS;
  *x = (col == 0) ? LIST_COL_X1 : LIST_COL_X2;
  *y = LIST_TOP + row * LIST_ROW_H;
}

void drawListCell(int idx) {
  Word w;
  if (!words.get(idx, w)) return;
  int x = 0;
  int y = 0;
  pageSlot(idx, &x, &y);
  const bool selected = (idx == s_index);
  const uint16_t bg = selected ? COL_ACCENT : COL_BG;
  const uint16_t fg = selected ? COL_SEL_TEXT : COL_MEAN;
  lcd::fillRect(x - 3, y, LIST_COL_W + 6, LIST_ROW_H, bg);

  const int dy = (LIST_ROW_H - 14) / 2;   // fontList is a 14 px cell
  gfx::drawTextMax(fontList, x, y + dy, w.word, LIST_COL_W, fg, bg);
}

}  // namespace

void begin() {
#if SAVE_INDEX
  s_prefs.begin("wordcard", false);
  s_index = s_prefs.getInt("idx", 0);
#endif
  if (s_index < 0 || s_index >= words.count()) s_index = 0;
}

int index() { return s_index; }
int count() { return words.count(); }

void setIndex(int idx) {
  const int n = words.count();
  if (n <= 0) return;
  if (idx < 0) {
#if WRAP_AROUND
    idx = n - 1;
#else
    idx = 0;
#endif
  }
  if (idx >= n) {
#if WRAP_AROUND
    idx = 0;
#else
    idx = n - 1;
#endif
  }
  if (idx == s_index) return;
  s_index = idx;
  s_pendingSave = true;
}

void next() { setIndex(s_index + 1); }
void prev() { setIndex(s_index - 1); }

// Only redraw the two rows that changed while scrolling inside one page, so
// holding K1/K2 pages smoothly.
// K1/K2 short press in the list: move the cursor one word (page follows).
void move(int delta) {
  const int n = words.count();
  if (n <= 0) return;
  const int oldIndex = s_index;
  setIndex(oldIndex + delta);
  if (s_index == oldIndex) return;
  if (oldIndex / LIST_WORDS == s_index / LIST_WORDS) {
    drawListCell(oldIndex);
    drawListCell(s_index);
  } else {
    renderList();
  }
}

// K1/K2 in the list: one whole page (10 words) at a time.
void pagePrev() {
  const int n = words.count();
  if (n <= 0) return;
  const int pages = (n + LIST_WORDS - 1) / LIST_WORDS;
  int page = s_index / LIST_WORDS - 1;
  if (page < 0) {
#if WRAP_AROUND
    page = pages - 1;
#else
    return;
#endif
  }
  s_index = page * LIST_WORDS;
  s_pendingSave = true;
  renderList();
}

void pageNext() {
  const int n = words.count();
  if (n <= 0) return;
  const int pages = (n + LIST_WORDS - 1) / LIST_WORDS;
  int page = s_index / LIST_WORDS + 1;
  if (page >= pages) {
#if WRAP_AROUND
    page = 0;
#else
    return;
#endif
  }
  s_index = page * LIST_WORDS;
  s_pendingSave = true;
  renderList();
}

// 10 words at once, English only. Header: "1-10/3500" (page range / total).
void renderList() {
  const int n = words.count();
  if (n <= 0) {
    drawErrorScreen("cannot read the word list", "");
    return;
  }
  lcd::fillScreen(COL_BG);

  const int first = (s_index / LIST_WORDS) * LIST_WORDS;
  int last = first + LIST_WORDS;
  if (last > n) last = n;

  char hdr[32];
  snprintf(hdr, sizeof(hdr), "%d-%d/%d", first + 1, last, n);
  gfx::drawText(fontList, 3, 1, hdr, COL_COUNT, COL_BG);

  for (int i = 0; i < LIST_WORDS; ++i) {
    const int idx = first + i;
    if (idx >= n) break;
    drawListCell(idx);
  }

  Serial.printf("[list] %d-%d/%d sel=%d\n", first + 1, last, n, s_index + 1);
}

// Detail card: word + phonetic + meaning.
void renderDetail() {
  Word w;
  if (!words.get(s_index, w)) {
    drawErrorScreen("cannot read the word list", "");
    return;
  }
  lcd::fillScreen(COL_BG);

  // Word: 22 px font, fall back to the 20 px body font when it is too wide.
  const FontSet* wf = &fontWord;
  int ww = gfx::textWidth(*wf, w.word);
  if (ww > MEAN_MAX_W) {
    wf = &fontBody;
    ww = gfx::textWidth(*wf, w.word);
  }
  int wx = (SCREEN_W - ww) / 2;
  if (wx < MARGIN_X) wx = MARGIN_X;
  const int wh = (wf == &fontWord) ? 22 : 20;
  const int wy = WORD_BAND_Y + (WORD_BAND_H - wh) / 2;
  gfx::drawText(*wf, wx, wy, w.word, COL_WORD, COL_BG);

#if SHOW_PHONETIC
  if (w.phon[0]) {
    gfx::drawWrapped(fontBody, MARGIN_X, PHON_Y, MEAN_MAX_W, PHON_H, 1, w.phon,
                     COL_PHON, COL_BG);
  }
#endif
  lcd::drawHLine(MARGIN_X, RULE_Y, SCREEN_W - 2 * MARGIN_X, COL_RULE);

  if (w.mean[0]) {
    gfx::drawWrapped(fontBody, MARGIN_X, MEAN_Y, MEAN_MAX_W, MEAN_LINE_H,
                     MEAN_MAX_LINES, w.mean, COL_MEAN, COL_BG);
  } else {
    gfx::drawText(fontBody, MARGIN_X, MEAN_Y, "(no meaning)", COL_COUNT, COL_BG);
  }

  Serial.printf("[card] %d/%d %s\n", s_index + 1, words.count(), w.word);
}

// K4: jump a big block of pages (100 pages = 1000 words).
void jumpPages(int delta) {
  const int n = words.count();
  if (n <= 0) return;
  const int pages = (n + LIST_WORDS - 1) / LIST_WORDS;
  int page = s_index / LIST_WORDS + delta;
  while (page < 0) page += pages;
  while (page >= pages) page -= pages;
  s_index = page * LIST_WORDS;
  s_pendingSave = true;
  renderList();
}

void saveIfNeeded() {
#if SAVE_INDEX
  if (!s_pendingSave) return;
  if (millis() - s_lastSave < 1200) return;
  s_prefs.putInt("idx", s_index);
  s_pendingSave = false;
  s_lastSave = millis();
  Serial.printf("[card] saved idx=%d\n", s_index);
#endif
}

}  // namespace card
