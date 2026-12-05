#!/usr/bin/env python3
"""Generate src/font_data.cpp (1-bit bitmap fonts) from the word list.

Two fonts are produced:
  fontWord : ASCII only, 22 px cells - the big word on the card
  fontBody : every character used by the word list, 18 px cells - phonetic line,
             meaning lines and counters

CJK characters are rendered from a Hei-ti face, Latin/IPA from a Latin face,
because CJK fonts have no IPA glyphs (phonetics would show up as tofu boxes).
Both groups share one baseline so mixed lines stay aligned.

Usage:
    python tools/build_font.py                      # subset = characters in data/words.txt
    python tools/build_font.py --charset gb2312     # full GB2312 coverage (~6700 chars)
    python tools/build_font.py --preview build/preview.png
    python tools/build_font.py --cjk-font C:/Windows/Fonts/simhei.ttf --latin-font C:/Windows/Fonts/arial.ttf

The generated .cpp is self-contained; no font file is needed at runtime.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import sys
from pathlib import Path

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    sys.exit("Pillow is required:  python -m pip install pillow")

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_WORDS = ROOT / "data" / "words.txt"
DEFAULT_UI = ROOT / "data" / "ui.txt"
DEFAULT_OUT = ROOT / "src" / "font_data.cpp"

CJK_FONTS = [
    str(ROOT / "fonts" / "NotoSansCJKsc-Regular.otf"),
    str(ROOT / "fonts" / "NotoSansCJKsc-Bold.otf"),
    "C:/Windows/Fonts/simhei.ttf",
    "C:/Windows/Fonts/Deng.ttf",
    "C:/Windows/Fonts/simsun.ttc",
    "C:/Windows/Fonts/msyh.ttc",
    "/System/Library/Fonts/PingFang.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
]
LATIN_FONTS = [
    str(ROOT / "fonts" / "NotoSans-Regular.ttf"),
    "C:/Windows/Fonts/arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/calibri.ttf",
    "C:/Windows/Fonts/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
]

# Compact Latin faces give a bigger glyph inside the small list cells.
LIST_LATIN_FONTS = [
    str(ROOT / "fonts" / "NotoSans-Regular.ttf"),
    str(ROOT / "fonts" / "NotoSans-Regular.ttf"),
    "C:/Windows/Fonts/calibri.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/arial.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
]

ASCII = [chr(c) for c in range(0x20, 0x7F)]
EXTRA = ["\u2026"]  # ellipsis drawn when a meaning is truncated
PAD = 8             # pen origin inside the measuring canvas

CJK_RANGES = [
    (0x2E80, 0x9FFF),   # radicals + CJK unified
    (0x3000, 0x303F),   # CJK punctuation 。、《》
    (0xF900, 0xFAFF),   # compatibility ideographs
    (0xFE30, 0xFE4F),   # CJK compatibility forms
    (0xFF00, 0xFFEF),   # fullwidth forms ，；！？（）
    (0x20000, 0x2FA1F),
]


def is_cjk(ch: str) -> bool:
    cp = ord(ch)
    return any(lo <= cp <= hi for lo, hi in CJK_RANGES)


def find_font(explicit: str | None, candidates: list[str], what: str) -> str:
    if explicit:
        if not Path(explicit).exists():
            sys.exit(f"{what} font not found: {explicit}")
        return explicit
    for c in candidates:
        if Path(c).exists():
            return c
    sys.exit(f"no {what} font found, pass it explicitly")


def read_lines(path: Path) -> list[str]:
    if not path.exists():
        sys.exit(f"word list not found: {path}")
    return path.read_text(encoding="utf-8").splitlines()


def gb2312_chars() -> list[str]:
    out = []
    for hi in range(0xB0, 0xF8):
        for lo in range(0xA1, 0xFF):
            try:
                out.append(bytes([hi, lo]).decode("gb2312"))
            except UnicodeDecodeError:
                pass
    return out


_cache: dict[tuple[str, int], object] = {}


def load_font(path: str, size: int):
    key = (path, size)
    if key not in _cache:
        try:
            _cache[key] = ImageFont.truetype(path, size, index=0)
        except Exception:
            _cache[key] = ImageFont.truetype(path, size)
    return _cache[key]


def ink_extents(font, chars: list[str]) -> tuple[int, int]:
    """Ink top/bottom relative to the ascender line, over a sample of chars."""
    top, bottom = 0, 0
    for ch in chars:
        if ch == " ":
            continue
        img = Image.new("L", (96, 96), 0)
        ImageDraw.Draw(img).text((PAD, PAD), ch, font=font, fill=255)
        box = img.getbbox()
        if not box:
            continue
        top = min(top, box[1] - PAD)
        bottom = max(bottom, box[3] - PAD)
    return top, bottom


def pct(values: list[int], q: float) -> int:
    """Small percentile helper (q in 0..1)."""
    if not values:
        return 0
    vs = sorted(values)
    i = min(len(vs) - 1, max(0, int(round(q * (len(vs) - 1)))))
    return vs[i]


def sample(chars: list[str], limit: int = 200) -> list[str]:
    if len(chars) <= limit:
        return chars
    return chars[:limit]


def ink_extents_pct(font, chars: list[str], lo: float = 0.10,
                    hi: float = 0.90) -> tuple[int, int]:
    """Percentile ink top/bottom so a few extreme glyphs do not shrink the font."""
    tops, bots = [], []
    for ch in chars:
        if ch == " ":
            continue
        img = Image.new("L", (96, 96), 0)
        ImageDraw.Draw(img).text((PAD, PAD), ch, font=font, fill=255)
        box = img.getbbox()
        if not box:
            continue
        tops.append(box[1] - PAD)
        bots.append(box[3] - PAD)
    return pct(tops, lo), pct(bots, hi)


def choose_layout(cjk_path: str, lat_path: str, cjk_chars: list[str],
                  lat_chars: list[str], cell_h: int) -> tuple[int, int, int, int, int]:
    """Pick font sizes and a shared baseline row.

    Returns (cjk_size, lat_size, baseline_row, ascent_cjk, ascent_lat).

    When the same font file is used for both groups, one size is chosen for
    everything (Latin and CJK stay the same size, no squeezed Latin).
    """
    if pathlib.Path(cjk_path).resolve() == pathlib.Path(lat_path).resolve():
        # One file for both scripts: one size for everything. A couple of
        # extreme glyphs (tall IPA marks, parentheses) must not shrink the
        # whole font, so use percentiles instead of min/max ink.
        all_chars = sorted(set(cjk_chars) | set(lat_chars), key=ord)
        probe = sample(all_chars)
        for size in range(cell_h + 3, 6, -1):
            f = load_font(cjk_path, size)
            tops, bots = [], []
            for ch in probe:
                if ch == " ":
                    continue
                img = Image.new("L", (96, 96), 0)
                ImageDraw.Draw(img).text((PAD, PAD), ch, font=f, fill=255)
                box = img.getbbox()
                if not box:
                    continue
                tops.append(box[1] - PAD)
                bots.append(box[3] - PAD)
            top = pct(tops, 0.10)
            bottom = pct(bots, 0.90)
            if bottom - top <= cell_h - 1:
                asc = f.getmetrics()[0]
                baseline = min(cell_h - 1 - bottom + asc, asc - top)
                return size, size, baseline, asc, asc
        sys.exit(f"cannot fit {cell_h} px cells with {cjk_path}")

    cjk_probe = sample(cjk_chars)
    lat_probe = sample(lat_chars)

    # Balanced sizing: among feasible (CJK, latin) pairs prefer the one where
    # the *smaller* size is largest, so Latin is not squeezed by a big CJK face.
    best = None  # (score, cs, ls, baseline, ac, al)
    for cs in range(cell_h + 3, 6, -1):
        fc = load_font(cjk_path, cs) if cjk_probe else None
        if fc:
            tc, bc = ink_extents_pct(fc, cjk_probe)
            ac = fc.getmetrics()[0]
        else:
            tc = bc = ac = 0
        for ls in range(cell_h + 3, 6, -1):
            fl = load_font(lat_path, ls)
            tl, bl = ink_extents_pct(fl, lat_probe)
            al = fl.getmetrics()[0]
            r_min = al - tl
            r_max = cell_h - 1 + al - bl
            if fc:
                r_min = max(r_min, ac - tc)
                r_max = min(r_max, cell_h - 1 + ac - bc)
            if r_min > r_max or ls > cs:
                continue
            baseline = min(r_max, r_min + 2)  # a little descender room
            score = (min(cs, ls), cs, ls)
            if best is None or score > best[0]:
                best = (score, cs, ls, baseline, ac, al)
    if best is None:
        sys.exit(f"cannot fit text into {cell_h} px cells")
    _, cs, ls, baseline, ac, al = best
    return cs, ls, baseline, ac, al


def build_font(chars: list[str], cell_h: int, name: str, cjk_path: str,
               lat_path: str):
    chars = sorted(set(chars), key=ord)
    cjk_chars = [c for c in chars if is_cjk(c)]
    lat_chars = [c for c in chars if not is_cjk(c)]

    cs, ls, baseline, ac, al = choose_layout(cjk_path, lat_path, cjk_chars,
                                             lat_chars, cell_h)
    fc = load_font(cjk_path, cs) if cjk_chars else None
    fl = load_font(lat_path, ls)
    a_cjk = baseline - ac if fc else 0
    a_lat = baseline - al

    glyphs = []
    blob = bytearray()
    for ch in chars:
        cp = ord(ch)
        font = fc if (fc and is_cjk(ch)) else fl
        anchor_y = a_cjk if (fc and is_cjk(ch)) else a_lat
        adv = max(1, int(round(font.getlength(ch))))
        w = adv
        rows = bytearray(((adv + 7) // 8) * cell_h)

        if ch != " ":
            canvas = Image.new("L", (adv + 2 * PAD, cell_h), 0)
            ImageDraw.Draw(canvas).text((PAD, anchor_y), ch, font=font, fill=255)
            box = canvas.getbbox()
            if box:
                w = min(max(adv, box[2] - PAD), 60)
                glyph = canvas.crop((PAD, 0, PAD + w, cell_h))
                stride = (w + 7) // 8
                rows = bytearray(stride * cell_h)
                px = glyph.load()
                for y in range(cell_h):
                    for x in range(w):
                        if px[x, y] >= 100:
                            rows[y * stride + (x >> 3)] |= 0x80 >> (x & 7)

        glyphs.append((cp, len(blob), w, cell_h))
        blob.extend(rows)

    print(f"  {name}: CJK {cs}px / latin {ls}px, {len(glyphs)} glyphs, "
          f"{len(blob) / 1024:.1f} KB, cell {cell_h}px")
    return glyphs, bytes(blob)


def emit_cpp(out: Path, word, body, lst) -> None:
    def hex_array(data: bytes, per_line: int = 16) -> str:
        return "\n".join(
            "    " + ", ".join(f"0x{b:02X}" for b in data[i:i + per_line]) + ","
            for i in range(0, len(data), per_line)
        )

    def glyph_array(glyphs) -> str:
        return "\n".join(f"    {{0x{cp:04X}, {off}, {w}, {h}}}," for cp, off, w, h in glyphs)

    text = f"""// Generated by tools/build_font.py - do not edit by hand.
#include "font.h"

static const uint8_t kWordBits[] = {{
{hex_array(word[1])}
}};

static const FontGlyph kWordGlyphs[] = {{
{glyph_array(word[0])}
}};

const FontSet fontWord = {{kWordGlyphs,
                          (uint16_t)(sizeof(kWordGlyphs) / sizeof(kWordGlyphs[0])),
                          kWordBits}};

static const uint8_t kBodyBits[] = {{
{hex_array(body[1])}
}};

static const FontGlyph kBodyGlyphs[] = {{
{glyph_array(body[0])}
}};

const FontSet fontBody = {{kBodyGlyphs,
                          (uint16_t)(sizeof(kBodyGlyphs) / sizeof(kBodyGlyphs[0])),
                          kBodyBits}};

static const uint8_t kListBits[] = {{
{hex_array(lst[1])}
}};

static const FontGlyph kListGlyphs[] = {{
{glyph_array(lst[0])}
}};

const FontSet fontList = {{kListGlyphs,
                          (uint16_t)(sizeof(kListGlyphs) / sizeof(kListGlyphs[0])),
                          kListBits}};
"""
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(text, encoding="utf-8")
    print(f"wrote {out} ({out.stat().st_size / 1024:.1f} KB)")


def render_preview(path: Path, line: str, word, body, scale: int = 4) -> None:
    """Mock the card layout so it can be checked without hardware."""
    W, H = 160, 128
    img = Image.new("RGB", (W, H), (255, 255, 255))
    px = img.load()

    def draw(data, glyphs, text, x, y, rgb):
        table = {cp: (off, w, h) for cp, off, w, h in glyphs}
        for ch in text:
            cp = ord(ch)
            if cp not in table:
                cp = ord("?")
            off, w, h = table.get(cp, (0, 8, 18))
            stride = (w + 7) // 8
            for row in range(h):
                for col in range(w):
                    if data[off + row * stride + (col >> 3)] & (0x80 >> (col & 7)):
                        if 0 <= x + col < W and 0 <= y + row < H:
                            px[x + col, y + row] = rgb
            x += w

    def width_of(glyphs, text):
        table = {cp: w for cp, _o, w, _h in glyphs}
        return sum(table.get(ord(c), table.get(ord("?"), 8)) for c in text)

    def wrap(glyphs, text, maxw):
        table = {cp: w for cp, _o, w, _h in glyphs}
        out, cur, curw = [], "", 0
        for ch in text:
            a = table.get(ord(ch), 8)
            if cur and curw + a > maxw:
                out.append(cur)
                cur, curw = ch, a
            else:
                cur += ch
                curw += a
        if cur:
            out.append(cur)
        return out

    parts = re.split(r"[|\t]", line.strip(), maxsplit=2)
    w_word = parts[0]
    w_phon = parts[1] if len(parts) > 1 else ""
    w_mean = parts[2] if len(parts) > 2 else ""

    cnt = "1/40"
    cnt_w = width_of(body[0], cnt)
    cnt_x = W - 4 - cnt_w

    fx = max(4, (W - width_of(word[0], w_word)) // 2)
    draw(word[1], word[0], w_word, fx, 1, (0, 0, 255))

    # phonetic is clipped to the space left of the counter, like the firmware
    avail = cnt_x - 4 - 4
    clipped, acc = "", 0
    table = {cp: w for cp, _o, w, _h in body[0]}
    for ch in w_phon:
        a = table.get(ord(ch), 8)
        if acc + a > avail:
            clipped += "\u2026"
            break
        clipped += ch
        acc += a
    draw(body[1], body[0], clipped, 4, 24, (128, 128, 128))
    draw(body[1], body[0], cnt, cnt_x, 24, (128, 128, 128))

    for x in range(4, W - 4):
        px[x, 45] = (200, 200, 200)

    lines = wrap(body[0], w_mean, W - 8)
    y = 47
    for i, line_txt in enumerate(lines[:4]):
        if i == 3 and len(lines) > 4:
            line_txt = line_txt[:-1] + "\u2026"
        draw(body[1], body[0], line_txt, 4, y, (0, 0, 0))
        y += 20

    path.parent.mkdir(parents=True, exist_ok=True)
    img.resize((W * scale, H * scale), Image.NEAREST).save(path)
    print(f"wrote preview {path}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--words", default=str(DEFAULT_WORDS))
    ap.add_argument("--cjk-font", default=None)
    ap.add_argument("--latin-font", default=None)
    ap.add_argument("--font", default=None, help="alias for --cjk-font")
    ap.add_argument("--out", default=str(DEFAULT_OUT))
    ap.add_argument("--charset", choices=["words", "gb2312"], default="words")
    ap.add_argument("--word-cell", type=int, default=22)
    ap.add_argument("--body-cell", type=int, default=20)
    ap.add_argument("--list-cell", type=int, default=14,
                    help="small ASCII font used by the 10-row word list")
    ap.add_argument("--preview", default=None, help="write a PNG mock of the card")
    ap.add_argument("--preview-line", type=int, default=1,
                    help="1-based word list line to render in the preview")
    args = ap.parse_args()

    cjk_path = find_font(args.cjk_font or args.font, CJK_FONTS, "CJK")
    lat_path = find_font(args.latin_font, LATIN_FONTS, "latin")
    list_lat = find_font(args.latin_font, LIST_LATIN_FONTS, "list latin")
    print(f"cjk font:   {cjk_path}")
    print(f"latin font: {lat_path}")

    lines = [l for l in read_lines(Path(args.words))
             if l.strip() and not l.lstrip().startswith(("#", ";"))]
    used = {ch for line in lines for ch in line}
    ui_text = Path(DEFAULT_UI).read_text(encoding="utf-8") if Path(DEFAULT_UI).exists() else ""
    used |= {ch for ch in ui_text if ch not in "\r\n"}
    if args.charset == "gb2312":
        used |= set(gb2312_chars())

    word_chars = list(ASCII) + [c for c in EXTRA if not is_cjk(c)]
    body_chars = list(set(ASCII) | used | set(EXTRA))
    print(f"{len(lines)} words, {len(used)} distinct characters")

    word = build_font(word_chars, args.word_cell, "fontWord", cjk_path, lat_path)
    body = build_font(body_chars, args.body_cell, "fontBody", cjk_path, lat_path)
    lst = build_font(list(ASCII), args.list_cell, "fontList", cjk_path, list_lat)
    emit_cpp(Path(args.out), word, body, lst)

    if args.preview and lines:
        idx = max(0, min(len(lines) - 1, args.preview_line - 1))
        render_preview(Path(args.preview), lines[idx], word, body)


if __name__ == "__main__":
    main()
