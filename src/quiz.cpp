#include "quiz.h"

#include <Arduino.h>
#include <esp_system.h>
#include <string.h>

#include "config.h"
#include "font.h"
#include "gfx.h"
#include "lcd.h"
#include "words.h"

namespace quiz {
namespace {

// Word history kept in RAM. 10 words = 20 sides (en1 zh1 en2 zh2 ...).
constexpr int kHistory = 10;

Mode s_mode = Mode::EnToZh;
int s_hist[kHistory];
int s_count = 0;   // words in the history
int s_pos = 0;     // current word inside the history
bool s_answer = false;

int charLen(unsigned char b) {
  if (b < 0x80) return 1;
  if ((b & 0xE0) == 0xC0) return 2;
  if ((b & 0xF0) == 0xE0) return 3;
  if ((b & 0xF8) == 0xF0) return 4;
  return 1;
}

int randomWordIndex(int avoid) {
  const int n = words.count();
  if (n <= 0) return -1;
  if (n == 1) return 0;
  int idx = (int)(esp_random() % (uint32_t)n);
  if (idx == avoid) {
    idx = (idx + 1 + (int)(esp_random() % (uint32_t)(n - 1))) % n;
  }
  return idx;
}

void pushWord() {
  const int avoid = s_count > 0 ? s_hist[s_count - 1] : -1;
  const int idx = randomWordIndex(avoid);
  if (idx < 0) return;
  if (s_count < kHistory) {
    s_hist[s_count++] = idx;
  } else {  // drop the oldest, keep the queue bounded
    for (int i = 1; i < kHistory; ++i) s_hist[i - 1] = s_hist[i];
    s_hist[kHistory - 1] = idx;
  }
  s_pos = s_count - 1;
  s_answer = false;
}

// Greedy wrap into at most maxLines byte slices (each NUL terminated).
int wrapLines(const FontSet& f, const char* s, int maxW, int maxLines,
              char lines[][64]) {
  int n = 0;
  int w = 0;
  int bi = 0;
  for (const char* p = s; *p && n < maxLines;) {
    int len = charLen((unsigned char)*p);
    char tmp[8];
    if (len > 7) len = 1;
    memcpy(tmp, p, len);
    tmp[len] = '\0';
    const int adv = gfx::textWidth(f, tmp);

    if (bi > 0 && w + adv > maxW) {
      lines[n][bi] = '\0';
      ++n;
      bi = 0;
      w = 0;
      if (n >= maxLines) break;
    }
    if (bi + len < 63) {
      memcpy(&lines[n][bi], p, len);
      bi += len;
      w += adv;
    }
    p += len;
  }
  if (bi > 0 && n < maxLines) {
    lines[n][bi] = '\0';
    ++n;
  }
  return n;
}

void drawWordTop(const Word& w) {
  const FontSet* f = &fontWord;
  int ww = gfx::textWidth(*f, w.word);
  if (ww > SCREEN_W - 2 * MARGIN_X) {
    f = &fontBody;
    ww = gfx::textWidth(*f, w.word);
  }
  int x = (SCREEN_W - ww) / 2;
  if (x < MARGIN_X) x = MARGIN_X;
  const int h = (f == &fontWord) ? 22 : 20;
  const int y = WORD_BAND_Y + (WORD_BAND_H - h) / 2;
  gfx::drawText(*f, x, y, w.word, COL_WORD, COL_BG);
}

// Question: the English word alone, centred.
void drawQuestionWord(const char* word) {
  const FontSet* f = &fontWord;
  int ww = gfx::textWidth(*f, word);
  if (ww > SCREEN_W - 2 * MARGIN_X) {
    f = &fontBody;
    ww = gfx::textWidth(*f, word);
  }
  const int h = (f == &fontWord) ? 22 : 20;
  int x = (SCREEN_W - ww) / 2;
  if (x < MARGIN_X) x = MARGIN_X;
  gfx::drawText(*f, x, 52 - h / 2, word, COL_WORD, COL_BG);
}

// Question: the Chinese meaning alone, centred as a block.
void drawQuestionMeaning(const char* mean) {
  char lines[MEAN_MAX_LINES][64];
  const int n = wrapLines(fontBody, mean, MEAN_MAX_W, MEAN_MAX_LINES, lines);
  if (n <= 0) return;
  const int blockH = n * MEAN_LINE_H;
  int y = (SCREEN_H - blockH) / 2;
  if (y < 2) y = 2;
  for (int i = 0; i < n; ++i) {
    const int w = gfx::textWidth(fontBody, lines[i]);
    int x = (SCREEN_W - w) / 2;
    if (x < MARGIN_X) x = MARGIN_X;
    gfx::drawText(fontBody, x, y, lines[i], COL_MEAN, COL_BG);
    y += MEAN_LINE_H;
  }
}

// Answer: word + phonetic + meaning, same layout as the word card.
void drawAnswerLayout(const Word& w) {
  lcd::fillScreen(COL_BG);
  drawWordTop(w);
  if (w.phon[0]) {
    gfx::drawWrapped(fontBody, MARGIN_X, PHON_Y, MEAN_MAX_W, PHON_H, 1, w.phon,
                     COL_PHON, COL_BG);
  }
  lcd::drawHLine(MARGIN_X, RULE_Y, SCREEN_W - 2 * MARGIN_X, COL_RULE);
  if (w.mean[0]) {
    gfx::drawWrapped(fontBody, MARGIN_X, MEAN_Y, MEAN_MAX_W, MEAN_LINE_H,
                     MEAN_MAX_LINES, w.mean, COL_MEAN, COL_BG);
  }
}

}  // namespace

void start(Mode mode) {
  s_mode = mode;
  s_count = 0;
  s_pos = 0;
  s_answer = false;
  pushWord();
  render();
  Serial.printf("[quiz] start mode=%s words=%d\n",
                mode == Mode::EnToZh ? "en-zh" : "zh-en", words.count());
}

void render() {
  if (s_count == 0) pushWord();
  Word w;
  if (s_count == 0 || !words.get(s_hist[s_pos], w)) {
    lcd::fillScreen(COL_BG);
    return;
  }
  if (s_answer) {
    drawAnswerLayout(w);
  } else {
    lcd::fillScreen(COL_BG);
    if (s_mode == Mode::EnToZh) {
      drawQuestionWord(w.word);
    } else {
      drawQuestionMeaning(w.mean);
    }
  }
  Serial.printf("[quiz] %d/%d pos=%d answer=%d %s\n", s_hist[s_pos] + 1,
                words.count(), s_pos, s_answer ? 1 : 0, w.word);
}

void next() {
  if (s_count == 0) {
    pushWord();
  } else if (!s_answer) {
    s_answer = true;
  } else {
    pushWord();
  }
  render();
}

void prev() {
  if (s_count == 0) return;
  if (s_answer) {
    s_answer = false;
  } else if (s_pos > 0) {
    s_pos--;
    s_answer = true;
  }
  render();
}

Mode mode() { return s_mode; }
int historyCount() { return s_count; }

}  // namespace quiz
