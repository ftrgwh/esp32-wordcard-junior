#pragma once

// 单词表: a 10-row English list (K3 opens the word detail), plus the detail card.
namespace card {

void begin();          // load the saved position (call after words.begin())

void renderList();     // 10 words, English only, with page range / total
void renderDetail();   // word + phonetic + meaning (K3 from the list)

void next();           // move to the next word (no redraw)
void prev();
void move(int delta);  // cursor step (+-1 word), page follows
void pageNext();       // whole page (10 words) forward
void pagePrev();       // whole page back
void jumpPages(int delta);  // jump N pages, wrapping around
void setIndex(int idx);
int  index();
int  count();
void saveIfNeeded();   // throttled NVS write, call from loop()

}  // namespace card
