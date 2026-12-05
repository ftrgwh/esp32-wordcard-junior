#include "screens.h"

#include <Arduino.h>

#include "card.h"
#include "config.h"
#include "font.h"
#include "gfx.h"
#include "lcd.h"
#include "quiz.h"

namespace screens {
namespace {

// ---------------------------------------------------------------- menu ----
void openWordList() { openCard(); }
void openQuiz() { openQuizMenu(); }

// Menu entries. Only finished features are listed.
struct MenuItem {
  const char* title;
  void (*open)();
};

const MenuItem kItems[] = {
    {"单词表", openWordList},
    {"随机抽查", openQuiz},
};
constexpr int kItemCount = (int)(sizeof(kItems) / sizeof(kItems[0]));

// ------------------------------------------------------------ quiz menu ---
struct QuizMode {
  const char* title;
  quiz::Mode mode;
};

const QuizMode kQuizModes[] = {
    {"英-汉", quiz::Mode::EnToZh},
    {"汉-英", quiz::Mode::ZhToEn},
};
constexpr int kQuizModeCount = (int)(sizeof(kQuizModes) / sizeof(kQuizModes[0]));

Screen s_current = Screen::Home;
int s_cursor = 0;
int s_quizCursor = 0;
const char* s_comingTitle = "";

void centerText(int y, const char* text, uint16_t fg) {
  const int w = gfx::textWidth(fontBody, text);
  int x = (SCREEN_W - w) / 2;
  if (x < 0) x = 0;
  gfx::drawText(fontBody, x, y, text, fg, COL_BG);
}

// One list row: accent bar when selected.
void drawRow(int y, const char* title, bool selected) {
  if (selected) lcd::fillRect(2, y, SCREEN_W - 4, HOME_ITEM_H, COL_ACCENT);
  gfx::drawText(fontBody, 8, y, title, selected ? COL_SEL_TEXT : COL_MEAN,
                selected ? COL_ACCENT : COL_BG);
}

void renderHome() {
  lcd::fillScreen(COL_BG);
  gfx::drawText(fontBody, 6, HOME_TITLE_Y, "WORD CARD", COL_ACCENT, COL_BG);
  lcd::drawHLine(4, HOME_RULE_Y, SCREEN_W - 8, COL_RULE);
  for (int i = 0; i < kItemCount; ++i) {
    drawRow(HOME_ITEM_Y + i * HOME_ITEM_H, kItems[i].title, i == s_cursor);
  }
}

void renderQuizMenu() {
  lcd::fillScreen(COL_BG);
  gfx::drawText(fontBody, 6, HOME_TITLE_Y, "随机抽查", COL_ACCENT, COL_BG);
  lcd::drawHLine(4, HOME_RULE_Y, SCREEN_W - 8, COL_RULE);
  for (int i = 0; i < kQuizModeCount; ++i) {
    drawRow(HOME_ITEM_Y + i * HOME_ITEM_H, kQuizModes[i].title, i == s_quizCursor);
  }
}

void renderComingSoon() {
  lcd::fillScreen(COL_BG);
  gfx::drawText(fontBody, 6, HOME_TITLE_Y, s_comingTitle, COL_ACCENT, COL_BG);
  lcd::drawHLine(4, HOME_RULE_Y, SCREEN_W - 8, COL_RULE);
  centerText(44, "开发中", COL_MEAN);
  centerText(72, "敬请期待", COL_PHON);
  centerText(104, "长按返回", COL_PHON);
}

void startQuiz(int modeIndex) {
  s_quizCursor = modeIndex;
  quiz::start(kQuizModes[modeIndex].mode);
  s_current = Screen::Quiz;
}

}  // namespace

Screen current() { return s_current; }

void render() {
  switch (s_current) {
    case Screen::Home: renderHome(); break;
    case Screen::Card: card::renderList(); break;
    case Screen::WordDetail: card::renderDetail(); break;
    case Screen::QuizMenu: renderQuizMenu(); break;
    case Screen::Quiz: quiz::render(); break;
    case Screen::ComingSoon: renderComingSoon(); break;
  }
}

void begin() {
  s_cursor = 0;
  s_current = Screen::Home;
  render();
}

void goHome() {
  s_current = Screen::Home;
  render();
}

void openCard() {
  s_current = Screen::Card;
  card::renderList();
}

void openQuizMenu() {
  s_quizCursor = 0;
  s_current = Screen::QuizMenu;
  renderQuizMenu();
}

void onPrev(bool longPress) {
  switch (s_current) {
    case Screen::Card:
      longPress ? card::pagePrev() : card::move(-1);
      break;
    case Screen::WordDetail:
      if (longPress) card::setIndex(card::index() - LIST_WORDS);
      else card::prev();
      card::renderDetail();
      break;
    case Screen::Home:
      if (kItemCount > 1) {
        s_cursor = (s_cursor - 1 + kItemCount) % kItemCount;
        renderHome();
      }
      break;
    case Screen::QuizMenu:
      s_quizCursor = (s_quizCursor - 1 + kQuizModeCount) % kQuizModeCount;
      renderQuizMenu();
      break;
    case Screen::Quiz: quiz::prev(); break;
    default: break;
  }
}

void onNext(bool longPress) {
  switch (s_current) {
    case Screen::Card:
      longPress ? card::pageNext() : card::move(+1);
      break;
    case Screen::WordDetail:
      if (longPress) card::setIndex(card::index() + LIST_WORDS);
      else card::next();
      card::renderDetail();
      break;
    case Screen::Home:
      if (kItemCount > 1) {
        s_cursor = (s_cursor + 1) % kItemCount;
        renderHome();
      }
      break;
    case Screen::QuizMenu:
      s_quizCursor = (s_quizCursor + 1) % kQuizModeCount;
      renderQuizMenu();
      break;
    case Screen::Quiz: quiz::next(); break;
    default: break;
  }
}

void onOk() {
  switch (s_current) {
    case Screen::Home: {
      const MenuItem& item = kItems[s_cursor];
      if (item.open) {
        item.open();
      } else {
        s_comingTitle = item.title;
        s_current = Screen::ComingSoon;
        renderComingSoon();
      }
      break;
    }
    case Screen::Card:  // open the word detail
      s_current = Screen::WordDetail;
      card::renderDetail();
      break;
    case Screen::WordDetail:  // back to the list
      s_current = Screen::Card;
      card::renderList();
      break;
    case Screen::QuizMenu:
      startQuiz(s_quizCursor);
      break;
    case Screen::Quiz:  // back to the mode menu
      s_current = Screen::QuizMenu;
      renderQuizMenu();
      break;
    default:
      break;
  }
}

void onJump(bool backward) {
  const int pages = backward ? -JUMP_PAGES : JUMP_PAGES;
  switch (s_current) {
    case Screen::Card:
      card::jumpPages(pages);
      break;
    case Screen::WordDetail:
      card::setIndex(card::index() + pages * LIST_WORDS);
      card::renderDetail();
      break;
    default:
      break;
  }
}

void onBack() {
  switch (s_current) {
    case Screen::Home: break;
    case Screen::Quiz:
      s_current = Screen::QuizMenu;
      renderQuizMenu();
      break;
    default: goHome(); break;
  }
}

}  // namespace screens
