# NOTICE — third-party data

The firmware source code is MIT (see LICENSE). The vocabulary data and the
fonts used to generate the bitmap font remain under their own licenses.

## Word list: 高中英语词汇 (data/words.txt)

- Source: https://github.com/KyleBing/english-vocabulary
  (file `json/2-高中-顺序.json`)
- License: BSD 3-Clause
- Used for: word entries and Chinese definitions.

## Phonetics (data/words.txt, `phonetic` field)

- Source: https://github.com/LinXueyuanStdio/DictionaryData
  (file `word.csv`, `vc_phonetic_uk` preferred, `vc_phonetic_us` fallback)
- License: Apache License 2.0
- Used for: IPA transcriptions.

Both sources are fetched by `tools/fetch_hs_vocab.py` and merged into
`data/words.txt`. If you redistribute the generated word list, keep the
attribution above and comply with both upstream licenses.

## Fonts (src/font_data.cpp)

- CJK face: **Noto Sans CJK SC** (SIL Open Font License 1.1)
  `fonts/NotoSansCJKsc-Regular.otf`
- Latin + IPA face: **Noto Sans** (SIL Open Font License 1.1)
  `fonts/NotoSans-Regular.ttf`

Both are downloaded by `tools/fetch_fonts.py`; the font binaries live in
`fonts/` which is git-ignored. Only the generated bitmap subsets are committed
(`src/font_data.cpp`).

SIL OFL 1.1 permits embedding and redistribution (including bitmaps) as long as
the copyright notice and license are kept. Copyright holders:
The Noto Project Authors (https://github.com/notofonts). License:
https://openfontlicense.org/open-font-license-official-text/

## Libraries

- ESP32 Arduino core (Apache 2.0 / LGPL 2.1), Arduino `SPI` and `Preferences`
  libraries ship with the core.
- No third-party display library is used: `src/lcd.cpp` is a small ST7735
  driver written for this project.
