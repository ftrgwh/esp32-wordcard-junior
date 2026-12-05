// ESP32 word card - application glue.
//
//   Home  ->  单词表 (10-word list -> word detail) / 随机抽查 (en-zh / zh-en)
//
//   K1 = up      K2 = down      K3 = enter (short) / back (long)
//   Holding K1/K2 auto-repeats, so long lists page quickly.
//
//   Serial: u/d = up/down, e = enter, b = back, h = home, w = word list,
//           q = quiz menu, n/p = next/prev, r = redraw, i = info
#include <Arduino.h>
#include <Preferences.h>
#include <stdarg.h>
#include <stdio.h>

#include "card.h"
#include "config.h"
#include "font.h"
#include "gfx.h"
#include "lcd.h"
#include "quiz.h"
#include "screens.h"
#include "words.h"

namespace {

uint32_t s_lastBeat = 0;
constexpr uint32_t kHeartbeatMs = 10000;

void logf(const char* fmt, ...) {
  char buf[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Serial.print("[wc] ");
  Serial.println(buf);
}

bool isPressed(uint8_t pin) {
  const int level = digitalRead(pin);
  return KEY_ACTIVE_LOW ? level == LOW : level == HIGH;
}

// ------------------------------------------ K1/K2 (short = step, long = page) ---
enum class NavEvent { None, Short, Long };

struct NavKey {
  uint8_t pin;
  bool raw;
  bool down;
  uint32_t rawSince;
  uint32_t downAt;
  bool longFired;
  uint32_t lastRepeat;
};

NavKey s_k1{KEY_PREV, false, false, 0, 0, false, 0};
NavKey s_k2{KEY_NEXT, false, false, 0, 0, false, 0};

// Short press (released before NAV_LONG_MS) = one step.
// Held past NAV_LONG_MS = page flip, repeating every NAV_REPEAT_MS.
NavEvent pollNav(NavKey& k, uint32_t now) {
  const bool pressed = isPressed(k.pin);
  if (pressed != k.raw) {
    k.raw = pressed;
    k.rawSince = now;
  }
  if (now - k.rawSince < DEBOUNCE_MS) return NavEvent::None;

  if (k.raw && !k.down) {
    k.down = true;
    k.downAt = now;
    k.longFired = false;
    k.lastRepeat = now;
    return NavEvent::None;
  }
  if (!k.raw && k.down) {
    k.down = false;
    return k.longFired ? NavEvent::None : NavEvent::Short;
  }
  if (k.down) {
    if (!k.longFired && now - k.downAt >= NAV_LONG_MS) {
      k.longFired = true;
      k.lastRepeat = now;
      return NavEvent::Long;
    }
    if (k.longFired && now - k.lastRepeat >= NAV_REPEAT_MS) {
      k.lastRepeat = now;
      return NavEvent::Long;
    }
  }
  return NavEvent::None;
}

// ------------------------------------------------------------- K3 (enter) ---
enum class OkEvent { None, Short, Long };

struct OkKey {
  uint8_t pin;
  bool raw;
  bool down;
  uint32_t rawSince;
  uint32_t downAt;
  bool longFired;
};

OkKey s_ok{KEY_OK, false, false, 0, 0, false};
OkKey s_jump{KEY_JUMP, false, false, 0, 0, false};

OkEvent pollOkKey(OkKey& k, uint32_t now) {
  const bool pressed = isPressed(k.pin);
  if (pressed != k.raw) {
    k.raw = pressed;
    k.rawSince = now;
  }
  if (now - k.rawSince < DEBOUNCE_MS) return OkEvent::None;

  if (k.raw && !k.down) {
    k.down = true;
    k.downAt = now;
    k.longFired = false;
    return OkEvent::None;
  }
  if (!k.raw && k.down) {
    k.down = false;
    return k.longFired ? OkEvent::None : OkEvent::Short;
  }
  if (k.down && !k.longFired && now - k.downAt >= LONG_PRESS_MS) {
    k.longFired = true;
    return OkEvent::Long;
  }
  return OkEvent::None;
}

// ---------------------------------------------------------------- serial ---
void handleSerialChar(int c) {
  switch (c) {
    case 'u': case 'U': screens::onPrev(false); break;
    case 'd': case 'D': screens::onNext(false); break;
    case 'n': case 'N': screens::onNext(false); break;
    case 'p': case 'P': screens::onPrev(false); break;
    case 'e': case 'E': screens::onOk(); break;
    case 'b': case 'B': screens::onBack(); break;
    case 'h': case 'H': screens::goHome(); break;
    case 'w': case 'W': screens::openCard(); break;
    case 'q': case 'Q': screens::openQuizMenu(); break;
    case 'j': case 'J': screens::onJump(false); break;
    case 'k': case 'K': screens::onJump(true); break;
    case 'r': case 'R': screens::render(); break;
    case 'i': case 'I':
      logf("count=%d card=%d screen=%d quizHist=%d missing=%u heap=%u",
           words.count(), card::index(), (int)screens::current(),
           quiz::historyCount(), gfx::missingGlyphs, (unsigned)ESP.getFreeHeap());
      break;
    default:
      break;
  }
}

void pollSerial() {
  while (Serial.available()) handleSerialChar(Serial.read());
}

void splash() {
  lcd::fillScreen(COL_BG);
  gfx::drawText(fontBody, 6, HOME_TITLE_Y, "WORD CARD", COL_ACCENT, COL_BG);
  lcd::drawHLine(4, HOME_RULE_Y, SCREEN_W - 8, COL_RULE);
  gfx::drawWrapped(fontBody, 8, 50, SCREEN_W - 16, 20, 2, "Loading...", COL_PHON,
                   COL_BG);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(600);
  logf("boot: serial up");

#if KEY_ACTIVE_LOW
  pinMode(KEY_PREV, INPUT_PULLUP);
  pinMode(KEY_NEXT, INPUT_PULLUP);
  pinMode(KEY_OK, INPUT_PULLUP);
  pinMode(KEY_JUMP, INPUT_PULLUP);
#else
  pinMode(KEY_PREV, INPUT_PULLDOWN);
  pinMode(KEY_NEXT, INPUT_PULLDOWN);
  pinMode(KEY_OK, INPUT_PULLDOWN);
  pinMode(KEY_JUMP, INPUT_PULLDOWN);
#endif

  lcd::backlight(true);
  lcd::init();
  splash();
  logf("boot: lcd ready");

  if (!words.begin()) {
    logf("boot: word list is empty");
    lcd::fillScreen(COL_BG);
    gfx::drawWrapped(fontBody, 6, 40, SCREEN_W - 12, 20, 3,
                     "No word list. Run tools/build_wordlist.py and reflash.",
                     COL_MEAN, COL_BG);
    return;
  }

  card::begin();
  logf("boot: %d words, %u glyphs, idx=%d", words.count(), fontBody.count,
       card::index());

  screens::begin();
  logf("boot: home ready");
}

void loop() {
  const uint32_t now = millis();

  const NavEvent e1 = pollNav(s_k1, now);
  if (e1 == NavEvent::Short) screens::onPrev(false);
  else if (e1 == NavEvent::Long) screens::onPrev(true);

  const NavEvent e2 = pollNav(s_k2, now);
  if (e2 == NavEvent::Short) screens::onNext(false);
  else if (e2 == NavEvent::Long) screens::onNext(true);

  const OkEvent ok = pollOkKey(s_ok, now);
  if (ok == OkEvent::Short) screens::onOk();
  else if (ok == OkEvent::Long) screens::onBack();

  const OkEvent jmp = pollOkKey(s_jump, now);
  if (jmp == OkEvent::Short) screens::onJump(false);
  else if (jmp == OkEvent::Long) screens::onJump(true);

  pollSerial();
  card::saveIfNeeded();

  if (now - s_lastBeat >= kHeartbeatMs) {
    s_lastBeat = now;
    logf("alive %.1fs screen=%d idx=%d/%d missing=%u", now / 1000.0,
         (int)screens::current(), card::index() + 1, words.count(),
         gfx::missingGlyphs);
  }
  delay(5);
}
