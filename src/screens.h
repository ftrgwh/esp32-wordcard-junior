#pragma once

// Tiny screen router.
//   Home -> 单词表 (card) / 随机抽查 (mode menu -> quiz)
enum class Screen {
  Home,        // menu
  Card,        // 单词表: 10-word list (English only)
  WordDetail,  // one word: spelling + phonetic + meaning
  QuizMenu,    // 随机抽查: pick 英-汉 or 汉-英
  Quiz,        // question -> answer -> next question
  ComingSoon,  // placeholder for menu entries that are not implemented yet
};

namespace screens {

Screen current();

void begin();          // draw the first screen (Home)
void render();         // redraw the current screen

void onPrev(bool longPress);  // K1: short = step, long = page
void onNext(bool longPress);  // K2: short = step, long = page
void onOk();           // K3 short: enter
void onBack();         // K3 long: back one level
void onJump(bool backward);  // K4: +-JUMP_PAGES pages

void goHome();
void openCard();       // enter the word list
void openQuizMenu();   // enter the quiz mode menu

}  // namespace screens
