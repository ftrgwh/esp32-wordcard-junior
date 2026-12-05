// ESP32 word card - Arduino sketch entry point.
//
// All modules live in src/ and are compiled together with this file:
//   src/main.cpp       setup() / loop(): keys, serial console, card rendering
//   src/lcd.cpp        ST7735 driver
//   src/gfx.cpp        UTF-8 bitmap-font text layout
//   src/words.cpp      word list index (embedded, see tools/build_wordlist.py)
//   src/font_data.cpp  generated bitmap fonts (tools/build_font.py)
//
// Build:
//   arduino-cli compile --fqbn esp32:esp32:nologo_esp32c3_super_mini \
//       --build-property "build.extra_flags=-I<project>/include -I<project>/src" .
//
// (PlatformIO users: `pio run`, this file is simply ignored.)
