#pragma once

// 随机抽查 (random quiz): pick random words and bounce between the two sides.
// The visited words form a history:  en1 -> zh1 -> en2 -> zh2 ...  K1 walks back
// through it, and at most kHistory words are kept in RAM.
namespace quiz {

enum class Mode { EnToZh, ZhToEn };

void start(Mode mode);   // reset the history, pick the first word
void render();           // draw the current side
void next();             // question -> answer, answer -> next question
void prev();             // back one step in the history
Mode mode();
int  historyCount();     // for the serial status line

}  // namespace quiz
