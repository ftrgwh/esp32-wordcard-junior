#pragma once

#include <stdint.h>

// Word list compiled into the firmware (see tools/build_wordlist.py).
// One word per line:  word|phonetic|meaning
struct Word {
  char word[64];
  char phon[64];
  char mean[300];
};

class WordList {
 public:
  bool begin();
  int  count() const { return count_; }
  bool get(int index, Word& out);

 private:
  bool pushOffset(uint32_t off);
  int count_ = 0;
  int capacity_ = 0;
  uint32_t* offsets_ = nullptr;
};

extern WordList words;
