"""Checks that the credits name everybody whose licence asks for it, and whoever else gave something to the game.

  python3 SourceUi/scripts/check_credits.py [engine folder]

Compares Source/Hatanashi/Private/HataUiCredits.cpp with the authors in LICENSES/assets.csv, with the licence texts that
Hatanashi.Build.cs puts into the package, and with the two font licences that the screen shows in full. The copyright lines are
compared word for word with those texts when the engine is there: the folder given, UE_ROOT, or where the launcher puts it.
"""
import csv
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CREDITS = "Source/Hatanashi/Private/HataUiCredits.cpp"
# A licence text in the package: the name under which the credits thank for it.
LIBRARIES = {"libOgg": "libogg", "libvorbis": "libvorbis", "Opus": "Opus", "oneTBB": "oneTBB", "Vulkan": "Vulkan SDK", "MetalCPP": "Metal-cpp", "Freetype": "FreeType",
             "HarfBuzz": "HarfBuzz", "ICU": "ICU", "libPNG": "libpng", "libjpeg-turbo": "libjpeg-turbo", "zlib": "zlib", "microsoft-mimalloc": "mimalloc",
             "RapidJSON": "RapidJSON", "xxHash": "xxHash", "Blake3": "BLAKE3"}
OWN = "Hatanashi project"
# Licence texts that name nobody. Where the engine's folder says it: the notices at the top of the library's own headers.
HEADERS = {"oneTBB": "Intel/TBB/Deploy"}
# And where it says it nowhere: the credits name the publisher and his page. These cannot be compared with anything.
UNKNOWN = ("Vulkan_SDK",)
# Sentences that a licence asks for. <year>: of the version in use, see year_of_freetype.
ASKED = {"Freetype": "Portions of this software are copyright © <year> The FreeType Project (https://freetype.org). All rights reserved.",
         "libjpeg-turbo": "This software is based in part on the work of the Independent JPEG Group."}


def engine_folder(given=None):
    for folder in filter(None, (given, os.environ.get("UE_ROOT"), "/Users/Shared/Epic Games/UE_5.8", "C:/Program Files/Epic Games/UE_5.8")):
        if (Path(folder) / "Engine/Source/ThirdParty/Licenses").is_dir():
            return Path(folder)
    return None


def plain(text):
    """The same words, however the sign is written and wherever the line ends."""
    return re.sub(r"\s+", " ", re.sub(r"\(c\)|©", " ", text, flags=re.IGNORECASE)).strip()


def holders(text):
    """'Copyright (C) 2015 A B. All rights reserved.' -> '2015 A B'. Only notices with a year, not talk about copyright."""
    text = re.sub(r"\bby\s*\n\s*", "by ", text)                       # the names stand on the next line
    text = re.sub(r"\.\s+(?=Copyright\b)", ".\n", text)               # two notices on one line
    found = []
    for notice in re.findall(r"^[ \t*]*Copyright\b\s*(?:\(c\)|©)?\s*(\d{4}[^\n]*)", text, flags=re.IGNORECASE | re.MULTILINE):
        notice = re.split(r"\.?\s*All rights reserved|, are\b", plain(notice), flags=re.IGNORECASE)[0].strip().rstrip(".")
        found += [notice] if notice not in found else []
    return found


def read(path):
    data = path.read_bytes()
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("cp1252")


def year_of_freetype(engine, licence):
    version = re.match(r"Freetype([\d.]+)_", licence)
    header = engine / f"Engine/Source/ThirdParty/FreeType2/FreeType2-{version[1]}/include/freetype/freetype.h" if version else None
    years = re.search(r"Copyright \(C\) (?:\d{4}-)?(\d{4})", header.read_text(encoding="utf-8")) if header and header.is_file() else None
    return years[1] if years else None


def names_in_headers(folder):
    """{'Intel Corporation': '2005-2025'}: whom the headers name, with the first and the last year."""
    years = {}
    for path in sorted(folder.rglob("*.h")):
        for notice in holders(read(path)[:2000]):
            span, name = re.match(r"([\d, -]+?)\s+(\D.*)$", notice).groups()
            years.setdefault(name.strip(), []).extend(re.findall(r"\d{4}", span))
    return {name: min(found) if min(found) == max(found) else min(found) + "-" + max(found) for name, found in years.items()}


def linked_harfbuzz(engine):
    """The version that the engine links on the systems of this game, as its licence text spells it."""
    rules = engine / "Engine/Source/ThirdParty/HarfBuzz/HarfBuzz.Build.cs"
    version = re.search(r'return "harfbuzz-([\d.]+)"', rules.read_text(encoding="utf-8")) if rules.is_file() else None
    return version[1].replace(".", "-") if version else None


def wrong_notices(text, staged, engine):
    """Copyright lines and asked sentences of the staged licence texts that the credits do not have word for word."""
    credits, found = plain(text), []
    for name in staged:
        path = engine / "Engine/Source/ThirdParty/Licenses" / name
        if not path.is_file():
            found.append(f"{name} is not in this engine")
            continue
        licence = read(path)
        named = holders(licence)
        found += [f"{name} says 'Copyright {holder}', the credits do not" for holder in named if holder not in credits]
        if name.startswith("HarfBuzz") and f"_{linked_harfbuzz(engine)}_" not in name:
            found.append(f"{name} goes into the package, but the engine links HarfBuzz {linked_harfbuzz(engine)}")
        if not named and not name.startswith(UNKNOWN) and not any(name.startswith(key) for key in ASKED):
            folder = next((engine / "Engine/Source/ThirdParty" / where for key, where in HEADERS.items() if name.startswith(key)), None)
            known = names_in_headers(folder) if folder and folder.is_dir() else {}
            found += [f"the headers of {name.split('_')[0]} say 'Copyright {span} {holder}', the credits do not" for holder, span in known.items() if f"{span} {holder}" not in credits]
            if not known:
                found.append(f"{name} does not say whose work it is, and nobody has said where to look")
        for key, sentence in ASKED.items():
            if name.startswith(key):
                if plain(sentence) not in plain(licence):
                    found.append(f"{name} does not ask for this sentence any more: {sentence}")
                year = year_of_freetype(engine, name) if "<year>" in sentence else ""
                if year is None or plain(sentence.replace("<year>", year)) not in credits:
                    found.append(f"{name} asks for '{sentence}' with the year {year}, the credits do not have it")
    return found


def authors(author):
    """'MakeHuman project (A, B, C)' and 'The X Authors; subset made for Hatanashi' name several people in one field."""
    plain = author.split(";")[0]
    inside = re.match(r"(.*?)\s*\((.*)\)$", plain)
    names = [plain] if not inside or "," not in inside[2] else [inside[1]] + inside[2].split(",")
    if len(names) == 1 and "(" not in plain:
        names = plain.split(",")
    return [name.strip() for name in names if name.strip()]


def problems(root=ROOT, engine=None):
    # Literals that stand side by side are one text.
    text = "\n".join(re.findall(r'TEXT\("((?:[^"\\]|\\.)*)"\)', (root / CREDITS).read_text(encoding="utf-8")))
    found = []
    with (root / "LICENSES/assets.csv").open(encoding="utf-8", newline="") as stream:
        rows = [row for row in csv.DictReader(stream) if not row["author"].startswith(OWN)]
    for author, licence in sorted({(row["author"], row["licence"]) for row in rows}):
        found += [f"{name} ({licence}) is not in the credits" for name in authors(author) if name not in text]
    build = (root / "Source/Hatanashi/Hatanashi.Build.cs").read_text(encoding="utf-8")
    staged = re.findall(r'"([^"/]+\.(?:txt|TXT|LICENSE|license)|[^"/]+\.LICENSE\.txt)"', build)
    for name in staged:
        library = next((value for key, value in LIBRARIES.items() if name.startswith(key)), None)
        if library is None:
            found.append(f"{name} goes into the package, but nobody has said what the credits call it")
        elif library not in text:
            found.append(f"{library} goes into the package and is not in the credits")
    if not staged:
        found.append("no licence texts were found in Hatanashi.Build.cs")
    found += wrong_notices(text, staged, engine) if engine else []
    for path in sorted((root / "SourceUi/fonts").glob("*OFL.txt")):
        if f'"{path.name}"' not in (root / CREDITS).read_text(encoding="utf-8"):
            found.append(f"the credits do not show {path.name}")
        if f"SourceUi/fonts/{path.name}" not in build:
            found.append(f"{path.name} does not go into the package")
        missing = {c for c in path.read_text(encoding="utf-8") if ord(c) > 126}
        if missing:
            found.append(f"{path.name} has characters that the lettering may lack: {''.join(sorted(missing))}")
    if "Epic Games, Inc." not in text:
        found.append("the notice for the engine is missing")
    return found


if __name__ == "__main__":
    unreal = engine_folder(sys.argv[1] if len(sys.argv) > 1 else None)
    wrong = problems(engine=unreal)
    for line in wrong:
        print("  " + line)
    if unreal is None:
        print("  no engine was found: the copyright lines were not compared with the licence texts")
    print("HATA_CREDITS", "FAIL" if wrong else "PASS")
    sys.exit(1 if wrong else 0)
