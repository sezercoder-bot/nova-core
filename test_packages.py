"""Portable case contract. All fixtures contain synthetic data."""
import hashlib
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import unittest
import zipfile

from test_evidence import BINARY, context, fingerprint


def members():
    ctx = context()
    report = ctx["reports"][0].copy()
    del report["evidence_id"]
    report["timeline"] = [{"time": "hidden-time"}]
    workspace = dict(schema_version=1, tool="workspace-report", reports=[report])
    return {"context.json": json.dumps(ctx).encode(),
            "workspace.json": json.dumps(workspace).encode(), "report.pdf": b"%PDF-1.4\nfixture"}


def pack(path, data):
    manifest = "".join(f"{hashlib.sha256(v).hexdigest()}  {k}\n" for k, v in data.items())
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as bundle:
        for name, value in data.items():
            bundle.writestr(name, value)
        bundle.writestr("SHA256SUMS", manifest)


@unittest.skipUnless(BINARY.exists(), "build the desktop first")
class CaseTests(unittest.TestCase):
    def setUp(self):
        d = TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.path = Path(d.name) / "sample.zip"

    def result(self, valid=False):
        p = run([BINARY, "--review-file", self.path], capture_output=True, timeout=6)
        self.assertEqual(p.returncode, 0 if valid else 1, p.stderr)
        if not valid:
            self.assertEqual(p.stdout, b"")
        return p.stdout

    def test_summary_matches_json_and_comparison(self):
        data = members()
        pack(self.path, data)
        summary = self.result(True)
        self.assertIn(b"Olay 6", summary)
        self.assertNotIn(b"hidden-time", summary)
        other = self.path.with_suffix(".json")
        other.write_bytes(data["context.json"])
        self.assertEqual(run([BINARY, "--review-file", other], check=True,
                             capture_output=True).stdout, summary)
        diff = run([BINARY, "--compare-contexts", other, self.path],
                   capture_output=True, check=True)
        self.assertIn("Aynı", diff.stdout.decode())
        self.assertEqual(set(self.path.parent.iterdir()), {self.path, other})

    def test_missing_extra_and_oversized(self):
        for change in ("missing", "extra", "size"):
            data = members()
            if change == "missing":
                del data["report.pdf"]
            elif change == "extra":
                data["extra"] = b"test"
            else:
                data["report.pdf"] += b"a" * (4 * 1024 * 1024)
            pack(self.path, data)
            self.result()

    def test_repacked_with_different_counters(self):
        data = members()
        ctx = context()
        ctx["reports"][0]["findings"][0]["count"] += 1
        fingerprint(ctx["reports"][0])
        data["context.json"] = json.dumps(ctx).encode()
        pack(self.path, data)
        self.result()

    def test_manifest_mismatch_and_truncation(self):
        data = members()
        pack(self.path, data)
        with zipfile.ZipFile(self.path) as f:
            manifest = f.read("SHA256SUMS")
        with zipfile.ZipFile(self.path, "w") as f:
            data["report.pdf"] += b"changed"
            for key, value in data.items():
                f.writestr(key, value)
            f.writestr("SHA256SUMS", manifest)
        self.result()
        self.path.write_bytes(self.path.read_bytes()[:-8])
        self.result()
