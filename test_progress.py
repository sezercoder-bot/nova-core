"""Check native progress interoperability without a desktop or model."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_evidence import BINARY, context, fingerprint
from test_packages import members, pack


def key_for(ctx, markdown):
    ids = sorted(set(r["evidence_id"] for r in ctx["reports"]))
    body = "\n".join(ids) + "\n\n" + markdown.rstrip("\n")
    return hashlib.sha256(body.encode()).hexdigest()


def encode(key, numbers):
    return (json.dumps({"checklist_id": key, "done": numbers, "schema_version": 1},
                       separators=(",", ":")) + "\n").encode()


@unittest.skipUnless(BINARY.is_file(), "make all first")
class ProgressTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.file = Path(tmp.name) / "context.json"
        self.progress = self.file.with_suffix(".nova-progress")
        self.file.write_text(json.dumps(context()))
        text = subprocess.check_output([BINARY, "--checklist", self.file], timeout=6).decode()
        self.key = key_for(context(), text)
        self.progress.write_bytes(encode(self.key, [1, 3]))

    def resume(self, path, valid=True):
        p = subprocess.run([BINARY, "--checklist", path, "--progress", self.progress],
                           capture_output=True, timeout=6)
        self.assertEqual(p.returncode, 0 if valid else 1, p.stderr)
        if not valid:
            self.assertEqual(p.stdout, b"")
        return p.stdout.decode()

    def test_json_zip_and_duplicate_have_identical_marks(self):
        text = self.resume(self.file)
        self.assertEqual(text.count("- [x] "), 2)
        self.assertEqual(text.count("- [ ] "), 1)
        self.assertNotIn(self.key, text)
        archive = self.file.with_suffix(".zip")
        pack(archive, members())
        self.assertEqual(text, self.resume(archive))
        doc = context()
        doc["reports"] *= 2
        self.file.write_text(json.dumps(doc))
        self.assertEqual(text, self.resume(self.file))

    def test_different_source_with_identical_counts_is_rejected(self):
        doc = context()
        report = doc["reports"][0]
        report["source"]["sha256"] = "b" * 64
        fingerprint(report)
        self.file.write_text(json.dumps(doc))
        self.resume(self.file, False)

    def test_invalid_marks_are_never_partially_applied(self):
        for marks in [[0], [4], [1, 1], [2, 1], [True], [1.5], ["3"], [-1]]:
            self.progress.write_bytes(encode(self.key, marks))
            self.resume(self.file, False)
        for data in [b"", b"{}", b"x" * 4097, encode(self.key, [1]) + b"extra",
                     encode(self.key, []).replace(b'"done":', b'"done":[2],"done":')]:
            self.progress.write_bytes(data)
            self.resume(self.file, False)
        self.progress.write_bytes(encode(self.key, []))
        self.assertEqual(self.resume(self.file).count("- [x] "), 0)
