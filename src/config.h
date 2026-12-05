// ---------------------------------------------------------------------------
// Hardware + UI configuration.  Everything you normally need to touch is here.
// ---------------------------------------------------------------------------
#pragma once

#include <stdint.h>

// ============================ 1. Board =====================================
// Default target: ESP32-C3 (DevKitM-1 / SuperMini and most C3 boards).
//  - C3 has only GPIO0..10 and 18..21.  GPIO11..17 are SPI flash, 18/19 are USB,
//    20/21 are UART0, 9 is the BOOT strap.
//  - Do not use 0/2/8/9 for keys (strapping pins, low at boot = no boot).
//
// Classic ESP32-WROOM-32 users: replace the numbers, e.g.
//   TFT_SCLK 18, TFT_MOSI 23, TFT_CS 5, TFT_DC 2, TFT_RST 4, TFT_BL 15,
//   KEY_PREV 32, KEY_NEXT 33  (34..39 can only be inputs and have no pull-ups).
// ===========================================================================

#define TFT_SCLK   4
#define TFT_MOSI   6
#define TFT_CS     7
#define TFT_DC     5
#define TFT_RST   10
#define TFT_BL     3      // backlight, -1 if the module's LED pin is wired to 3V3
#define TFT_BL_ON  1      // 1 = HIGH turns the backlight on (most modules)
#define TFT_BL_PWM 0      // 1 = PWM dimming on TFT_BL instead of plain on/off

#define KEY_PREV  20      // K1: up / previous word (button to GND, internal pull-up)
#define KEY_NEXT  21      // K2: down / next word
#define KEY_OK     1      // K3: enter (short) / back (long)
#define KEY_JUMP   2      // K4: jump 100 pages (short = forward, long = back)
                          //     no spare button? use the board's BOOT key: KEY_OK 9
#define KEY_ACTIVE_LOW 1

// ======================== 2. ST7735 panel ==================================
// 1.8" 128x160 red PCB -> REDTAB, offsets 0/0, rotation 1 = 160x128 landscape.
#define TFT_ROTATION   1   // 0/1/2/3 -> landscape is 1 or 3
#define TFT_OFFSET_X   0   // green PCB 1.8" usually needs 0 (rot1) or 32
#define TFT_OFFSET_Y   0   // ...try 32 if the image is shifted/wrapped
#define TFT_COLOR_BGR  0   // 1 = swap red/blue if colours look wrong
#define TFT_INVERT     0   // 1 = invert colours if the screen looks like a negative
#define SPI_FREQUENCY  27000000

#define SCREEN_W 160
#define SCREEN_H 128

// ============================ 3. Look ======================================
#define COL_BG        0xFFFF  // white
#define COL_WORD      0x001F  // blue
#define COL_PHON      0x8410  // grey
#define COL_RULE      0xC618  // light grey
#define COL_MEAN      0x0000  // black
#define COL_COUNT     0x7BEF  // grey
#define COL_MISSING   0xF800  // red box for characters missing from the font
#define COL_HINT      0x9CD3

#define COL_ACCENT    0x001F  // selected menu row / title accent (blue)
#define COL_SEL_TEXT  0xFFFF  // text on the accent bar
#define COL_PREV_BG   0xE71C  // little page-turning flash in the corner
#define COL_NEXT_BG   0xE71C

// ============================ 4. Layout ====================================
// Card:  word (22 px) / phonetic + counter (18 px) / rule / 4 meaning lines.
#define MARGIN_X        4
#define WORD_BAND_Y     1
#define WORD_BAND_H    22   // fontWord cell height
#define PHON_Y         24
#define PHON_H         20
#define RULE_Y         45
#define MEAN_Y         47
#define MEAN_LINE_H    20   // fontBody cell height
#define MEAN_MAX_LINES  4
#define MEAN_MAX_W   (SCREEN_W - 2 * MARGIN_X)

// ============================ 5. Word list =================================
// One page = 10 words: 5 in the left column, 5 in the right one.
#define LIST_WORDS     10   // words per page
#define LIST_ROWS       5   // rows per column
#define LIST_ROW_H     20
#define LIST_TOP       14   // first row y (header sits above)
#define LIST_COL_X1     3
#define LIST_COL_X2    82
#define LIST_COL_W     74
#define LIST_TEXT_DY    4   // centre the 11 px font in a 20 px row
#define JUMP_PAGES    100   // K4 jumps this many pages (10 words each)

// ============================ 6. Home screen ===============================
#define HOME_TITLE_Y     1
#define HOME_RULE_Y     22
#define HOME_ITEM_Y     25
#define HOME_ITEM_H     20   // one row per menu item (fontBody cell height)

// ============================ 7. Behaviour =================================
#define LONG_PRESS_MS    450   // K3: enter (short) / back (long)
#define NAV_LONG_MS      420   // K1/K2: hold this long = page flip
#define NAV_REPEAT_MS     90   // ... then repeat the page flip every 90 ms
#define REPEAT_MS        130
#define DEBOUNCE_MS       25
#define WRAP_AROUND        1   // 1: K2 on the last word jumps to the first
#define SAVE_INDEX         1   // remember the current word in NVS
#define SHOW_PHONETIC      1
