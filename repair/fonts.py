#!/usr/bin/env python3
"""fonts.py NOTO WORDS OUT: copies of the Noto fonts with only the letters in WORDS/*.json.

All of Noto is over 300 MB, and the start file has no room for it. English, and whatever a
program wrote about a problem, need Latin letters. Every other language has its own few.
"""
import glob, json, os, sys

from fontTools import subset

noto, words, out = sys.argv[1:]
LATIN = set(range(0x20, 0x7F)) | set(range(0xA0, 0x180)) | set(range(0x400, 0x460)) | set(map(ord, "–—‘’“”„…•"))
# Language, file, and which font of a file that holds several: the same Chinese character is
# drawn differently in Japan, Korea and China.
FONTS = [("base", "noto/NotoSans-{}.ttf", 0), ("ar", "noto/NotoSansArabic-{}.ttf", 0), ("hi", "noto/NotoSansDevanagari-{}.ttf", 0),
         ("ja", "noto-cjk/NotoSansCJK-{}.ttc", 0), ("ko", "noto-cjk/NotoSansCJK-{}.ttc", 1), ("zh", "noto-cjk/NotoSansCJK-{}.ttc", 2)]
os.makedirs(out, exist_ok=True)
letters, names = {}, set()
for path in glob.glob(f"{words}/*.json"):
    language = os.path.basename(path)[:-5]
    with open(path, encoding="utf-8") as f:
        said = json.load(f)
    letters[language] = set(map(ord, "".join(said.values())))
    names |= set(map(ord, said["English"]))
for language, name, number in FONTS:
    # Each language's own name is on the page where one is chosen, whatever is spoken now.
    wanted = (LATIN if language == "base" else letters[language]) | names
    for weight in "Regular", "Bold":
        options = subset.Options(font_number=number, layout_features=["*"], name_IDs=[0, 1, 2, 13, 14], hinting=False, notdef_outline=True)
        font = subset.load_font(os.path.join(noto, name.format(weight)), options)
        cutter = subset.Subsetter(options)
        cutter.populate(unicodes=wanted)
        cutter.subset(font)
        kind = "otf" if "CFF " in font else "ttf"
        subset.save_font(font, os.path.join(out, f"{language}-{weight}.{kind}"), options)
