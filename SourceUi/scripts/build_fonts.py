"""Cuts the interface fonts down to what a Simplified Chinese game needs and checks that no character is missing.

  python3 SourceUi/scripts/build_fonts.py            checks SourceUi/fonts against the game's texts; needs only fontTools
  python3 SourceUi/scripts/build_fonts.py --build    downloads the pinned originals into SourceUi/_cache and cuts them again

The subsets hold all of GB 2312 (6,763 hanzi) and every character in Content/Data and in the interface code, so ordinary new
text does not need a new build. When the check reports a missing character, run --build and import again.
"""
import argparse
import hashlib
import json
import re
import sys
import urllib.request
from pathlib import Path

from fontTools import subset
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
FONTS = ROOT / "SourceUi/fonts"
CACHE = ROOT / "SourceUi/_cache"
NOTO = "https://github.com/notofonts/noto-cjk/raw/Serif2.003/Serif/SubsetOTF/SC/"
# Output file: original address, its SHA-256.
SOURCES = {
    "FF_HataSerifMedium.otf": (NOTO + "NotoSerifSC-Medium.otf", "e4e9beb5aaeb951e101aa8f122e2a6801ea9e48ac9f9b6bdfeef2436b55bc8ee"),
    "FF_HataSerifBold.otf": (NOTO + "NotoSerifSC-Bold.otf", "24693d48bdb9152f0a06b02af625638a1097abd6de4010ebba027f6e82710527"),
    "FF_HataBrush.ttf": ("https://github.com/google/fonts/raw/main/ofl/mashanzheng/MaShanZheng-Regular.ttf", "6d2546bb189c732a8ca29af9e22457b152387d158aa459e4ac2ce1e51788b7fb"),
}
BRUSH = "FF_HataBrush.ttf"      # used for names and headings only
# Characters that the brush lacks and the game writes large, put together from strokes of its own: the glyph they are read from, which of its
# contours, how much smaller (one number, or across and up), and how far moved. 辻 is the name of a room: the road of 过 and the cross of 汁.
# 柊 and 薙 stand in names, and a name that lacks one sign is set in the serif as a whole: 木 of 柏 beside 冬, the grass of 萍 over 雉.
MADE = {"辻": (("过", (1, 2), 1.0, 0, 0), ("汁", (3,), 0.76, 119, 193)),
        "柊": (("柏", (0,), 1.0, -24, 0), ("冬", None, (0.68, 0.94), 318, 14)),
        "薙": (("萍", (5,), (1.36, 1.0), -172, 6), ("雉", None, (0.98, 0.735), 10, -14))}
PUNCTUATION = "　、。，．·：；？！…—～‘’“”（）《》〈〉「」『』【】〔〕％／＋－×÷°→←↑↓©®"


def strings_in(value, without=()):
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for key, item in value.items():
            if key not in without:
                yield from strings_in(item, without)
    elif isinstance(value, list):
        for item in value:
            yield from strings_in(item, without)


def drawn_by_hand(path, book):
    """What a file of strokes names and no font has to know: the characters that he writes himself, drawn stroke by stroke (HataUiInk.cpp).
    Of the lines that are said meanwhile every sign counts. The name of a character without strokes would be a gap on the page."""
    drawn = {one["char"] for one in book.get("characters", ())}
    known = drawn | {one["char"] for other in path.parent.glob("*.json") for one in json.loads(other.read_text(encoding="utf-8")).get("characters", ())}
    for writing in book.get("writings", ()):
        without = set(writing["text"]) - known
        if without:
            sys.exit(f"{path}: {writing['id']} has no strokes for {''.join(sorted(without))}")
    return {"characters": [], "writings": [{key: value for key, value in one.items() if key not in ("text", "hand")} for one in book.get("writings", ())]}


def game_characters(notes=False):
    """Everything the player can read: the JSON strings and the string literals of the engine layer. The notes beside a line are for whoever works
    on it and are never shown; the fonts get their signs all the same (notes=True), because such words like to become a line one day."""
    found = {}
    for path in sorted((ROOT / "Content/Data").rglob("*.json")):
        book = json.loads(path.read_text(encoding="utf-8"))
        if path.parent.name == "story":
            book = drawn_by_hand(path, book)
        for text in strings_in(book, () if notes else ("note",)):
            for character in text:
                found.setdefault(character, path.relative_to(ROOT))
    for path in sorted((ROOT / "Source/Hatanashi").rglob("*")):
        if path.suffix in (".h", ".cpp"):
            for text in re.findall(r'"((?:[^"\\\n]|\\.)*)"', path.read_text(encoding="utf-8")):
                for character in text:
                    found.setdefault(character, path.relative_to(ROOT))
    return {c: p for c, p in found.items() if c.isprintable()}


def gb2312():
    for row in range(0xB0, 0xF8):
        for cell in range(0xA1, 0xFF):
            try:
                yield bytes((row, cell)).decode("gb2312")
            except UnicodeDecodeError:
                pass


def build():
    CACHE.mkdir(exist_ok=True)
    wanted = {chr(c) for c in range(0x20, 0x7F)} | set(PUNCTUATION) | set(gb2312()) | set(game_characters(notes=True))
    for name, (address, digest) in SOURCES.items():
        original = CACHE / address.rsplit("/", 1)[1]
        if not original.exists():
            print("downloading", address)
            urllib.request.urlretrieve(address, original)
        if hashlib.sha256(original.read_bytes()).hexdigest() != digest:
            sys.exit(f"{original} is not the pinned file")
        options = subset.Options()
        options.layout_features = ["kern", "locl", "ccmp", "mark", "mkmk"]
        options.name_IDs = ["*"]             # keeps the licence text inside the file
        options.notdef_outline = True
        options.hinting = False
        font = subset.load_font(str(original), options)
        cutter = subset.Subsetter(options)
        cutter.populate(unicodes=[ord(c) for c in wanted])
        cutter.subset(font)
        subset.save_font(font, str(FONTS / name), options)
        if name == BRUSH:
            make(FONTS / name)
        print(f"{name}: {(FONTS / name).stat().st_size / 1e6:.1f} MB")


def make(path):
    """Draws the characters of MADE into the brush font."""
    font = TTFont(path)
    glyphs, names = font["glyf"], font.getBestCmap()
    for character, parts in MADE.items():
        if ord(character) in names:
            continue
        pen = TTGlyphPen(None)
        for source, contours, scale, right, up in parts:
            across, high = scale if isinstance(scale, tuple) else (scale, scale)
            points, ends, flags = glyphs[names[ord(source)]].getCoordinates(glyphs)
            for index in range(len(ends)) if contours is None else contours:
                first = ends[index - 1] + 1 if index else 0
                outline = [((round(x * across + right), round(y * high + up)), flag & 1) for (x, y), flag in zip(points[first:ends[index] + 1], flags[first:ends[index] + 1])]
                start = next(i for i, (_, on) in enumerate(outline) if on)
                outline = outline[start:] + outline[:start]
                pen.moveTo(outline[0][0])
                waiting = []
                for point, on in outline[1:]:
                    waiting.append(point)
                    if on:
                        pen.qCurveTo(*waiting) if len(waiting) > 1 else pen.lineTo(point)
                        waiting = []
                if waiting:
                    pen.qCurveTo(*waiting, outline[0][0])
                pen.closePath()
        name = f"uni{ord(character):04X}"
        font.setGlyphOrder(font.getGlyphOrder() + [name])
        glyphs[name] = pen.glyph()
        glyphs[name].recalcBounds(glyphs)
        font["hmtx"][name] = (font["hmtx"][names[ord(parts[0][0])]][0], glyphs[name].xMin)
        if "vmtx" in font:
            font["vmtx"][name] = font["vmtx"][names[ord(parts[0][0])]]
        for table in font["cmap"].tables:
            if table.isUnicode():
                table.cmap[ord(character)] = name
        print(f"{path.name}: {character} put together")
    font.save(path)


def check():
    needed = game_characters()
    problems = []
    for name in SOURCES:
        covered = TTFont(FONTS / name, lazy=True).getBestCmap()
        missing = {c: p for c, p in needed.items() if ord(c) not in covered}
        print(f"{name}: {len(covered)} characters, {len(needed)} used by the game, {len(missing)} missing")
        for character, path in missing.items():
            # The engine draws a character the brush lacks with the serif, which is allowed but worth knowing.
            line = f"  {name} has no {character!r} (U+{ord(character):04X}), first used in {path}"
            print(line)
            if name != BRUSH:
                problems.append(line)
    print("HATA_FONTS " + ("FAIL" if problems else "PASS"))
    return not problems


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", action="store_true")
    if parser.parse_args().build:
        build()
    sys.exit(0 if check() else 1)
