#!/usr/bin/env python3
"""Download the open-source fonts used for the bitmap font (SIL OFL 1.1).

    python tools/fetch_fonts.py            # -> fonts/
    python tools/build_font.py             # picks them up automatically

Fonts land in fonts/ which is git-ignored; only the generated src/font_data.cpp
is committed.
"""
from __future__ import annotations

import pathlib
import sys
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
FONTS = ROOT / "fonts"

SOURCES = {
    # CJK (also has Latin, but no IPA extensions)
    "NotoSansCJKsc-Regular.otf":
        "https://cdn.jsdelivr.net/gh/googlefonts/noto-cjk@main/Sans/OTF/"
        "SimplifiedChinese/NotoSansCJKsc-Regular.otf",
    # Latin + full IPA (phonetics need ə ʃ ɪ ʌ ɔ ː ˈ …)
    "NotoSans-Regular.ttf":
        "https://cdn.jsdelivr.net/gh/notofonts/noto-fonts@main/hinted/ttf/"
        "NotoSans/NotoSans-Regular.ttf",
}


def main() -> int:
    FONTS.mkdir(parents=True, exist_ok=True)
    for name, url in SOURCES.items():
        dst = FONTS / name
        if dst.exists() and dst.stat().st_size > 10_000:
            print(f"cached {name} ({dst.stat().st_size / 1e6:.1f} MB)")
            continue
        print(f"downloading {name} ...")
        data = urllib.request.urlopen(
            urllib.request.Request(url, headers={"User-Agent": "wordcard"}),
            timeout=300).read()
        dst.write_bytes(data)
        print(f"  saved {name} ({len(data) / 1e6:.1f} MB)")
    print("done: python tools/build_font.py")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as e:  # noqa: BLE001
        sys.exit(f"failed: {e}")
