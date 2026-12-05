#!/usr/bin/env python3
"""Render the UI (home menu + word card) from the *generated* font data.

This parses src/font_data.cpp, so the picture uses exactly the same glyph
bitmaps as the firmware.  Handy for checking layout without flashing.

    python tools/preview_ui.py            # -> build/ui_home.png, build/ui_card.png
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow required: python -m pip install pillow")

ROOT = Path(__file__).resolve().parent.parent
FONT_CPP = ROOT / "src" / "font_data.cpp"
WORDS = ROOT / "data" / "words.txt"
OUT_DIR = ROOT / "build"
SCALE = 4

W, H = 160, 128
COL_BG = (255, 255, 255)
COL_WORD = (0, 0, 255)
COL_PHON = (128, 128, 128)
COL_MEAN = (0, 0, 0)
COL_COUNT = (128, 128, 128)
COL_RULE = (200, 200, 200)
COL_ACCENT = (0, 0, 255)
COL_SEL_TEXT = (255, 255, 255)


def parse_font(name: str):
    text = FONT_CPP.read_text(encoding="utf-8")
    bits = re.search(rf"static const uint8_t k{name}Bits\[\] = \{{(.*?)\}};", text, re.S)
    glyphs = re.search(rf"static const FontGlyph k{name}Glyphs\[\] = \{{(.*?)\}};", text, re.S)
    if not bits or not glyphs:
        sys.exit(f"cannot find {name} font arrays in {FONT_CPP}")
    data = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", bits.group(1)))
    table = {}
    for m in re.finditer(r"\{\s*0x([0-9A-Fa-f]+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}", glyphs.group(1)):
        cp, off, w, h = (int(m.group(1), 16), int(m.group(2)), int(m.group(3)), int(m.group(4)))
        table[cp] = (off, w, h)
    return data, table


class Canvas:
    def __init__(self):
        self.img = Image.new("RGB", (W, H), COL_BG)
        self.px = self.img.load()

    def text(self, data, table, x, y, s, color, bg=None):
        for ch in s:
            cp = ord(ch)
            off, w, h = table.get(cp, table.get(ord("?"), (0, 8, 18)))
            stride = (w + 7) // 8
            for row in range(h):
                for col in range(w):
                    on = data[off + row * stride + (col >> 3)] & (0x80 >> (col & 7))
                    if not on and bg is None:
                        continue
                    if 0 <= x + col < W and 0 <= y + row < H:
                        self.px[x + col, y + row] = color if on else bg
            x += w
        return x

    def width(self, table, s):
        return sum(table.get(ord(c), table.get(ord("?"), (0, 8, 18)))[1] for c in s)

    def center(self, data, table, y, s, color):
        self.text(data, table, max(0, (W - self.width(table, s)) // 2), y, s, color)

    def hline(self, y, color=COL_RULE, x0=4, x1=W - 4):
        for x in range(x0, x1):
            self.px[x, y] = color

    def rect(self, x, y, w, h, color):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if 0 <= xx < W and 0 <= yy < H:
                    self.px[xx, yy] = color

    def save(self, path):
        self.img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(path)
        print("wrote", path)


def render_home(data, table, count: int):
    c = Canvas()
    c.text(data, table, 6, 1, "WORD CARD", COL_ACCENT)
    c.hline(22)
    for i, title in enumerate(["单词表", "随机抽查"]):
        y = 25 + i * 20
        if i == 0:
            c.rect(2, y, W - 4, 20, COL_ACCENT)
            c.text(data, table, 8, y, title, COL_SEL_TEXT, COL_ACCENT)
        else:
            c.text(data, table, 8, y, title, COL_MEAN)
    return c


def render_quiz_en(data, table, word: str):
    c = Canvas()
    ww = c.width(table, word)
    c.text(data, table, max(4, (W - ww) // 2), 52 - 22 // 2, word, COL_WORD)
    return c


def render_quiz_zh(data, table, mean: str):
    c = Canvas()
    lines, cur, curw = [], "", 0
    for ch in mean:
        a = c.width(table, ch)
        if cur and curw + a > W - 8:
            lines.append(cur)
            cur, curw = ch, a
        else:
            cur += ch
            curw += a
    if cur:
        lines.append(cur)
    lines = lines[:4]
    block = len(lines) * 20
    y = max(2, (H - block) // 2)
    for line in lines:
        c.text(data, table, max(4, (W - c.width(table, line)) // 2), y, line, COL_MEAN)
        y += 20
    return c


def render_list(body, body_table, small, small_table, words, sel: int = 0):
    """One page = 5 words left, 5 right, 13 px list font (matches firmware)."""
    data_s = small[0]
    c = Canvas()
    total = len(words)
    first = (sel // 10) * 10
    last = min(first + 10, total)
    c.text(data_s, small_table, 3, 1, f"{first + 1}-{last}/{total}", COL_COUNT)
    for i in range(10):
        idx = first + i
        if idx >= total:
            break
        col, row = divmod(i, 5)
        x = 3 if col == 0 else 82
        y = 14 + row * 20
        word = words[idx]
        if idx == sel:
            c.rect(x - 3, y, 74 + 6, 20, COL_ACCENT)
        fg = COL_SEL_TEXT if idx == sel else COL_MEAN
        bg = COL_ACCENT if idx == sel else None
        # clip to the column width like gfx::drawTextMax does
        clipped, acc = "", 0
        for ch in word:
            a = c.width(small_table, ch)
            if acc + a > 74:
                break
            clipped += ch
            acc += a
        c.text(data_s, small_table, x, y + 3, clipped, fg, bg)
    return c


def render_card(parts, data, table, idx: int, total: int):
    c = Canvas()
    word = parts[0] if parts else ""
    phon = parts[1] if len(parts) > 1 else ""
    mean = parts[2] if len(parts) > 2 else ""
    ww = c.width(table, word)
    c.text(data, table, max(4, (W - ww) // 2), 1, word, COL_WORD)
    if phon:
        c.text(data, table, 4, 24, phon, COL_PHON)
    c.hline(45)
    # greedy wrap at 152 px, 4 lines
    line, linew, y = "", 0, 47
    lines = []
    for ch in mean:
        cw2 = c.width(table, ch)
        if line and linew + cw2 > W - 8:
            lines.append(line)
            line, linew = ch, cw2
        else:
            line += ch
            linew += cw2
    if line:
        lines.append(line)
    for i, text in enumerate(lines[:4]):
        if i == 3 and len(lines) > 4:
            text = text[:-1] + "…"
        c.text(data, table, 4, y, text, COL_MEAN)
        y += 20
    return c


def main() -> None:
    word_data, word_table = parse_font("Word")
    body_data, body_table = parse_font("Body")
    list_data, list_table = parse_font("List")

    lines = [l for l in WORDS.read_text(encoding="utf-8").splitlines()
             if l.strip() and not l.lstrip().startswith(("#", ";"))]
    total = len(lines)

    OUT_DIR.mkdir(exist_ok=True)
    render_home(body_data, body_table, total).save(OUT_DIR / "ui_home.png")
    if lines:
        parts = re.split(r"[|\t]", lines[0].strip(), maxsplit=2)
        render_card(parts, body_data, body_table, 1, total).save(OUT_DIR / "ui_card.png")
        render_list((body_data, body_table), body_table,
                    (list_data, list_table), list_table,
                    [re.split(r"[|\t]", l.strip())[0] for l in lines]).save(OUT_DIR / "ui_list.png")
        render_quiz_en(body_data, body_table, parts[0]).save(OUT_DIR / "ui_quiz_en.png")
        if len(parts) > 2:
            render_quiz_zh(body_data, body_table, parts[2]).save(OUT_DIR / "ui_quiz_zh.png")


if __name__ == "__main__":
    main()
