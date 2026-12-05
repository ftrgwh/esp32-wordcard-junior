#include "words.h"

#include <stdlib.h>
#include <string.h>

#include "word_data.h"

namespace {
constexpr int kMaxWords = 20000;

void trim(char* s) {
  size_t n = strlen(s);
  while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) {
    s[--n] = '\0';
  }
  size_t i = 0;
  while (s[i] == ' ' || s[i] == '\t') ++i;
  if (i) memmove(s, s + i, n - i + 1);
}

void copyField(char* dst, size_t dstSize, const char* src, size_t len) {
  if (dstSize == 0) return;
  if (len >= dstSize) len = dstSize - 1;
  memcpy(dst, src, len);
  dst[len] = '\0';
  trim(dst);
}
}  // namespace

WordList words;

bool WordList::pushOffset(uint32_t off) {
  if (count_ >= kMaxWords) return false;
  if (count_ == capacity_) {
    int cap = capacity_ ? capacity_ * 2 : 256;
    if (cap > kMaxWords) cap = kMaxWords;
    uint32_t* p = (uint32_t*)realloc(offsets_, sizeof(uint32_t) * cap);
    if (!p) return false;
    offsets_ = p;
    capacity_ = cap;
  }
  offsets_[count_++] = off;
  return true;
}

bool WordList::begin() {
  count_ = 0;

  // Skip a UTF-8 BOM, then index every non-comment, non-empty line.
  uint32_t pos = 0;
  const uint32_t size = (uint32_t)kWordsSize;
  if (size >= 3 && (uint8_t)kWordsData[0] == 0xEF &&
      (uint8_t)kWordsData[1] == 0xBB && (uint8_t)kWordsData[2] == 0xBF) {
    pos = 3;
  }

  while (pos < size) {
    const uint32_t lineStart = pos;
    bool keep = false;
    bool decided = false;
    while (pos < size) {
      const char c = kWordsData[pos];
      if (c == '\n') break;
      if (!decided && c != ' ' && c != '\t' && c != '\r') {
        decided = true;
        keep = (c != '#' && c != ';');
      }
      ++pos;
    }
    if (keep && pos > lineStart) pushOffset(lineStart);
    ++pos;  // skip '\n'
  }
  return count_ > 0;
}

bool WordList::get(int index, Word& out) {
  out.word[0] = out.phon[0] = out.mean[0] = '\0';
  if (index < 0 || index >= count_) return false;

  const uint32_t size = (uint32_t)kWordsSize;
  uint32_t pos = offsets_[index];
  char line[512];
  size_t n = 0;
  while (pos < size && n < sizeof(line) - 1) {
    const char c = kWordsData[pos++];
    if (c == '\n') break;
    if (c != '\r') line[n++] = c;
  }
  line[n] = '\0';

  // Split into at most three fields: word | phonetic | meaning
  char* sep1 = nullptr;
  char* sep2 = nullptr;
  for (char* p = line; *p; ++p) {
    if (*p == '|' || *p == '\t') {
      if (!sep1) {
        sep1 = p;
      } else {
        sep2 = p;
        break;
      }
    }
  }

  if (!sep1) {
    copyField(out.word, sizeof(out.word), line, strlen(line));
    return out.word[0] != '\0';
  }
  copyField(out.word, sizeof(out.word), line, (size_t)(sep1 - line));
  if (!sep2) {
    copyField(out.phon, sizeof(out.phon), sep1 + 1, strlen(sep1 + 1));
    return out.word[0] != '\0';
  }
  copyField(out.phon, sizeof(out.phon), sep1 + 1, (size_t)(sep2 - sep1 - 1));
  copyField(out.mean, sizeof(out.mean), sep2 + 1, strlen(sep2 + 1));
  return out.word[0] != '\0';
}
