import importlib.util
import shutil
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SPEC = importlib.util.spec_from_file_location("check_credits", ROOT / "SourceUi/scripts/check_credits.py")
CHECK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECK)


class Credits(unittest.TestCase):
    def test_everybody_is_named(self):
        self.assertEqual(CHECK.problems(), [])

    def test_authors(self):
        self.assertEqual(CHECK.authors("MakeHuman project (A AB, B C)"), ["MakeHuman project", "A AB", "B C"])
        self.assertEqual(CHECK.authors("A B, C D"), ["A B", "C D"])
        self.assertEqual(CHECK.authors("Adobe and Google (Noto CJK); subset made for Hatanashi"), ["Adobe and Google (Noto CJK)"])

    def test_holders(self):
        text = """Talk about Copyright owners.
 * Copyright (c) 2000-2002, 2004 A B-C.
Copyright (c) 1998-2000 A B-C, are derived from
    Copyright 1996-2002, 2006 by
  D E, and F G
Copyright (C)2009-2020 H. I. J. All Rights Reserved. Copyright (C)2015 K L. All Rights Reserved.
   Copyright [yyyy] [name of copyright owner]
"""
        self.assertEqual(CHECK.holders(text), ["2000-2002, 2004 A B-C", "1998-2000 A B-C", "1996-2002, 2006 by D E, and F G", "2009-2020 H. I. J", "2015 K L"])

    def test_the_notices_of_the_libraries(self):
        with tempfile.TemporaryDirectory() as folder:
            engine = Path(folder)
            laws = engine / "Engine/Source/ThirdParty/Licenses"
            header = engine / "Engine/Source/ThirdParty/FreeType2/FreeType2-9.9.9/include/freetype/freetype.h"
            laws.mkdir(parents=True)
            header.parent.mkdir(parents=True)
            header.write_text(" * Copyright (C) 1996-2031 by\n * D E.\n", encoding="utf-8")
            asked = "Portions of this software are copyright © <year> The FreeType\n    Project (https://freetype.org).  All rights reserved.\n"
            (laws / "Freetype9.9.9_License.TXT").write_text(asked, encoding="utf-8")
            (laws / "libjpeg-turbo_License.txt").write_bytes("This software is based in part on the work of the Independent JPEG Group.\nCopyright (C)2015 Zo\u00eb \u00c1.\n".encode("cp1252"))
            staged = ["Freetype9.9.9_License.TXT", "libjpeg-turbo_License.txt"]
            good = "Portions of this software are copyright © 2031 The FreeType Project (https://freetype.org). All rights reserved.\n" \
                   "This software is based in part on the work of the Independent JPEG Group. Copyright © 2015 Zo\u00eb \u00c1."
            self.assertEqual(CHECK.wrong_notices(good, staged, engine), [])
            self.assertEqual(len(CHECK.wrong_notices(good.replace("2031", "2030"), staged, engine)), 1)
            self.assertEqual(CHECK.wrong_notices(good.replace("2015 Zo", "2014 Zo"), staged, engine), ["libjpeg-turbo_License.txt says 'Copyright 2015 Zo\u00eb \u00c1', the credits do not"])
            self.assertEqual(CHECK.wrong_notices(good, ["gone.txt"], engine), ["gone.txt is not in this engine"])

    def test_texts_that_name_nobody(self):
        with tempfile.TemporaryDirectory() as folder:
            engine = Path(folder)
            third = engine / "Engine/Source/ThirdParty"
            for name in ("Licenses", "HarfBuzz", "Intel/TBB/Deploy/one/include"):
                (third / name).mkdir(parents=True)
            for name in ("oneTBB_LICENSE.txt", "Vulkan_SDK_Mac.license", "Other.txt"):
                (third / "Licenses" / name).write_text("Copyright [yyyy] [name of copyright owner]\n", encoding="utf-8")
            for name in ("HarfBuzz_2-4-0_License.txt", "HarfBuzz_9-9-9_License.txt"):
                (third / "Licenses" / name).write_text("Copyright \u00a9 2011,2012  G, Inc.\n", encoding="utf-8")
            (third / "HarfBuzz/HarfBuzz.Build.cs").write_text('return "harfbuzz-2.4.0";\nreturn "harfbuzz-1.2.4";\n', encoding="utf-8")
            (third / "Intel/TBB/Deploy/one/include/a.h").write_text("/*\n    Copyright (c) 2005-2021 Somebody Corporation\n*/\n", encoding="utf-8")
            (third / "Intel/TBB/Deploy/one/include/b.h").write_text("/*\n    Copyright (c) 2019-2025 Somebody Corporation\n    Copyright (c) 2025 Others\n*/\n", encoding="utf-8")
            good = "Copyright \u00a9 2005-2025 Somebody Corporation. Copyright \u00a9 2025 Others. Copyright \u00a9 2011,2012 G, Inc."
            self.assertEqual(CHECK.wrong_notices(good, ["oneTBB_LICENSE.txt", "Vulkan_SDK_Mac.license", "HarfBuzz_2-4-0_License.txt"], engine), [])
            self.assertEqual(CHECK.wrong_notices("Somebody Corporation, 2025 Others", ["oneTBB_LICENSE.txt"], engine), ["the headers of oneTBB say 'Copyright 2005-2025 Somebody Corporation', the credits do not"])
            self.assertEqual(CHECK.wrong_notices(good, ["HarfBuzz_9-9-9_License.txt"], engine), ["HarfBuzz_9-9-9_License.txt goes into the package, but the engine links HarfBuzz 2-4-0"])
            self.assertEqual(CHECK.wrong_notices(good, ["Other.txt"], engine), ["Other.txt does not say whose work it is, and nobody has said where to look"])

    @unittest.skipUnless(CHECK.engine_folder(), "the engine is not on this computer")
    def test_the_notices_of_this_engine(self):
        self.assertEqual(CHECK.problems(engine=CHECK.engine_folder()), [])

    def test_a_new_author_is_noticed(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in (CHECK.CREDITS, "LICENSES/assets.csv", "Source/Hatanashi/Hatanashi.Build.cs", "SourceUi/fonts/MaShanZheng-OFL.txt"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(ROOT / name, root / name)
            self.assertEqual(CHECK.problems(root), [])
            with (root / "LICENSES/assets.csv").open("a", encoding="utf-8") as stream:
                stream.write("SourceArt/x.png,https://example.org,Somebody New,CC0-1.0,0,2026-12-22\n")
            self.assertEqual(CHECK.problems(root), ["Somebody New (CC0-1.0) is not in the credits"])


if __name__ == "__main__":
    unittest.main()
