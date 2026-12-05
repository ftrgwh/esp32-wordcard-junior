#!/usr/bin/env python3
"""Build data/words.txt from two public sources:

  * 词条 / 中文释义 : KyleBing/english-vocabulary  json/2-高中-顺序.json
  * 音标 (英音优先) : LinXueyuanStdio/DictionaryData  word.csv

Both are fetched from jsDelivr and cached in build/.  Run:

    python tools/fetch_hs_vocab.py

then:

    python tools/build_wordlist.py
    python tools/build_font.py
    # rebuild + flash
"""
from __future__ import annotations

import io
import json
import pathlib
import sys
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
CACHE = ROOT / "build"
OUT = ROOT / "data" / "words.txt"

WORDS_URL = ("https://cdn.jsdelivr.net/gh/KyleBing/english-vocabulary@master/"
             "json/1-%E5%88%9D%E4%B8%AD-%E9%A1%BA%E5%BA%8F.json")
DICT_URL = ("https://cdn.jsdelivr.net/gh/LinXueyuanStdio/DictionaryData@master/"
            "word.csv")

MAX_MEAN_BYTES = 270   # Word.mean[] is 300 bytes in the firmware
MAX_TRANSLATIONS = 4


def download(url: str, cache: pathlib.Path) -> bytes:
    if cache.exists() and cache.stat().st_size > 1000:
        print(f"cache: {cache}")
        return cache.read_bytes()
    print(f"fetch: {url}")
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    data = urllib.request.urlopen(req, timeout=120).read()
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_bytes(data)
    return data


def load_phonetics() -> dict[str, str]:
    raw = download(DICT_URL, CACHE / "dict.csv").decode("utf-8-sig", "replace")
    table: dict[str, str] = {}
    for line in raw.splitlines()[1:]:
        parts = line.split(">")
        if len(parts) < 4:
            continue
        word = parts[1].strip().lower()
        uk = parts[2].strip()
        us = parts[3].strip()
        phon = uk or us
        if phon and word and word not in table and " " not in word:
            table[word] = phon
    print(f"phonetics: {len(table)} words")
    return table


def clean(text: str) -> str:
    return (text.replace("|", "／").replace("\r", " ")
                .replace("\n", "；").strip())


def build() -> None:
    items = json.loads(download(WORDS_URL, CACHE / "hs.json").decode("utf-8"))
    phon = load_phonetics()

    seen: set[str] = set()
    rows: list[tuple[str, str, str]] = []
    no_phon = 0
    for it in items:
        word = clean(it.get("word", ""))
        if not word or not word.isascii():
            continue
        key = word.lower()
        if key in seen:
            continue

        parts = []
        for tr in it.get("translations", [])[:MAX_TRANSLATIONS]:
            t = clean(tr.get("translation", ""))
            if not t:
                continue
            pos = clean(tr.get("type", ""))
            parts.append(f"{pos}. {t}" if pos else t)
        if not parts:
            continue

        mean = "；".join(parts)
        while len(mean.encode("utf-8")) > MAX_MEAN_BYTES and "；" in mean:
            mean = mean.rsplit("；", 1)[0]
        if not mean:
            continue

        seen.add(key)
        p = phon.get(key, "")
        if not p:
            no_phon += 1
        rows.append((word, p, mean))

    rows.sort(key=lambda r: r[0].lower())

    OUT.parent.mkdir(parents=True, exist_ok=True)
    with OUT.open("w", encoding="utf-8", newline="\n") as f:
        f.write("# 初中英语词汇（来源 KyleBing/english-vocabulary，音标 LinXueyuanStdio/DictionaryData）\n")
        for w, p, m in rows:
            f.write(f"{w}|{p}|{m}\n")

    chars = {c for _, _, m in rows for c in m} | {c for w, _, _ in rows for c in w}
    print(f"wrote {OUT}")
    print(f"  {len(rows)} words, {len(chars)} distinct characters, "
          f"{no_phon} without phonetic")
    print("next: python tools/build_wordlist.py && python tools/build_font.py")


if __name__ == "__main__":
    try:
        build()
    except Exception as e:  # noqa: BLE001
        sys.exit(f"failed: {e}")
