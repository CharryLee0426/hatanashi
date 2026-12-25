import hashlib
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

QA = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(QA))
import validate_licenses  # noqa: E402

PIXELS = b"\x89PNG\0pixels"
DIGEST = hashlib.sha256(PIXELS).hexdigest()
HEADER = "path,source_url,author,licence,sha256,date\n"
GOOD = "Art/a.png,https://polyhaven.com/a,Someone,CC0-1.0,%s,2026-12-21\n" % DIGEST


class ValidateLicenses(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        subprocess.run(["git", "init", "-q", str(self.root)], check=True)
        self.add("Art/a.png", PIXELS)
        self.add("notes.txt", b"text needs no row")

    def add(self, name, content):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        subprocess.run(["git", "-C", str(self.root), "add", "-f", name], check=True, stderr=subprocess.DEVNULL)

    def rows(self, *rows, header=HEADER):
        self.add("LICENSES/assets.csv", (header + "".join(rows)).encode())

    def assert_error(self, *parts):
        errors = validate_licenses.validate(self.root)[0]
        self.assertEqual(1, len(errors), errors)
        for part in parts:
            self.assertIn(part, errors[0])

    def test_good_repository(self):
        self.rows(GOOD)
        self.assertEqual(([], 1), validate_licenses.validate(self.root))

    def test_original_work_needs_no_source(self):
        self.rows("Art/a.png,,,Original,%s,2026-12-21\n" % DIGEST)
        self.assertEqual([], validate_licenses.validate(self.root)[0])

    def test_missing_list(self):
        self.assert_error("Art/a.png", "not in Git")

    def test_missing_row(self):
        self.rows()
        self.assert_error("Art/a.png: no row")

    def test_binary_without_a_known_suffix(self):
        self.rows(GOOD)
        self.add("Tools/helper", b"\x7fELF\0\0")
        self.assert_error("Tools/helper: no row")

    def test_forbidden_licence(self):
        self.rows(GOOD.replace("CC0-1.0", "CC-BY-NC-4.0"))
        self.assert_error("'CC-BY-NC-4.0' is not allowed")

    def test_wrong_hash(self):
        self.rows(GOOD.replace(DIGEST, "0" * 64))
        self.assert_error("SHA-256")

    def test_working_tree_changes_do_not_hide_what_git_holds(self):
        self.rows(GOOD)
        (self.root / "Art/a.png").write_bytes(b"edited but not added")
        self.assertEqual([], validate_licenses.validate(self.root)[0])

    def test_attribution_is_required(self):
        self.rows("Art/a.png,,,CC-BY-4.0,%s,2026-12-21\n" % DIGEST)
        errors = validate_licenses.validate(self.root)[0]
        self.assertEqual(2, len(errors), errors)

    def test_duplicate_and_stale_rows(self):
        self.rows(GOOD, GOOD)
        self.assert_error("listed twice")
        self.rows(GOOD, GOOD.replace("a.png", "gone.png"))
        self.assert_error("Art/gone.png", "not a binary file in Git")

    def test_missing_column(self):
        self.rows(header="path,licence\n")
        errors = validate_licenses.validate(self.root)[0]
        self.assertIn("missing columns: source_url, author, sha256, date", errors[0])

    def test_lfs_pointer_is_judged_by_the_hash_it_names(self):
        pointer = "version https://git-lfs.github.com/spec/v1\noid sha256:%s\nsize 11\n" % DIGEST
        self.add("Art/a.png", pointer.encode())
        self.rows(GOOD)
        self.assertEqual(([], 1), validate_licenses.validate(self.root))

    def test_file_that_bypassed_lfs(self):
        self.rows(GOOD)
        self.add(".gitattributes", b"*.png -text\n")
        self.assertEqual([], validate_licenses.validate(self.root)[0])
        # Written after the asset was added, so the asset itself is still stored directly.
        self.add(".gitattributes", b"*.png filter=lfs diff=lfs merge=lfs -text\n")
        self.assert_error("Art/a.png", "instead of Git LFS")

    def test_every_binary_under_source_folders_must_be_in_lfs(self):
        pointer = b"version https://git-lfs.github.com/spec/v1\noid sha256:%s\nsize 11\n" % DIGEST.encode()
        self.rows(GOOD, *(GOOD.replace("Art/a.png", name) for name in ("SourceAudio/a.opus", "SourceArt/cache")))
        self.add("SourceAudio/a.opus", pointer)
        self.add("SourceArt/cache", pointer)
        self.add("SourceArt/scripts/build.py", "# 注释\n".encode())
        self.assertEqual([], validate_licenses.validate(self.root)[0])
        # No rule in .gitattributes covers either name, so nothing but this check would notice them.
        self.add("SourceAudio/a.opus", PIXELS)
        self.assert_error("SourceAudio/a.opus", "instead of Git LFS", "no rule for .opus")
        self.add("SourceAudio/a.opus", pointer)
        self.add("SourceArt/cache", PIXELS)
        self.assert_error("SourceArt/cache", "instead of Git LFS")

    def test_binary_without_a_zero_byte(self):
        self.rows(GOOD)
        self.add("SourceArt/noise", bytes(range(128, 256)))
        self.assertEqual(2, len(validate_licenses.validate(self.root)[0]))

    def test_nothing_to_check_is_not_a_pass(self):
        subprocess.run(["git", "-C", str(self.root), "rm", "-q", "--cached", "Art/a.png"], check=True)
        self.rows()
        done = subprocess.run([sys.executable, str(QA / "validate_licenses.py"), "--root", str(self.root)], stdout=subprocess.PIPE)
        self.assertEqual((3, b"licences: NOTHING CHECKED, 0 binary files, 0 errors"), (done.returncode, done.stdout.strip()))


if __name__ == "__main__":
    unittest.main()
