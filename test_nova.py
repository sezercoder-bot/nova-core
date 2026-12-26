from io import StringIO
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import nova
from nova import run


class NovaTests(unittest.TestCase):
    def test_utf8_size(self):
        self.assertEqual(run("stats", "iki çay"), "2 words, 8 UTF-8 bytes")

    def test_compact(self):
        self.assertEqual(run("compact", "  a  b\t c "), "a b c")

    def test_invalid_request(self):
        for command, text in [("unknown", "test"), ("stats", "line\nbreak"),
                              ("stats", "ç" * 8193)]:
            with self.subTest(command=command), self.assertRaises(ValueError):
                run(command, text)

    def test_history_order_in_temporary_database(self):
        with tempfile.TemporaryDirectory() as folder:
            cli = [sys.executable, "nova.py", "--db", str(Path(folder) / "test.sqlite")]
            for text in ["first", "second"]:
                subprocess.check_output([*cli, "compact", text])
            history = subprocess.check_output([*cli, "history"], text=True)
            self.assertEqual(history.splitlines(), ["2 compact second", "1 compact first"])

    def test_registry_and_pairs(self):
        from nova import modules
        self.assertEqual(set(modules()), {"stats", "compact", "frequent", "bigrams"})
        self.assertEqual(run("bigrams", "çay demle çay demle"), "çay demle (2) | demle çay (1)")
        self.assertEqual(run("bigrams", "a a a"), "a a (2)")
        with self.assertRaises(ValueError):
            run("bigrams", "solo")
        with self.assertRaises(ValueError):
            run("stats\tother", "test")

    def test_kernel_recovers_after_oversize(self):
        from nova import BINARY
        reply = subprocess.check_output([str(BINARY)], input=(
            b"compact\t" + b"x" * 50000 + b"\nstats\tok\n"))
        self.assertEqual(reply.splitlines(), [b"ERR\tInvalid request", b"OK\t1 words, 2 UTF-8 bytes"])

    def test_kernel_edge_cases_and_exit_codes(self):
        from nova import BINARY
        self.assertEqual(subprocess.run([str(BINARY), "--modules"], capture_output=True).returncode, 0)
        self.assertEqual(subprocess.run([str(BINARY), "--bad"], capture_output=True).returncode, 2)
        self.assertEqual(subprocess.run([str(BINARY), "a", "b"], capture_output=True).returncode, 2)

        payload = b"".join([
            b"stats\n",
            b"\thello\n",
            b"a" * 33 + b"\thello\n",
            b"stats\thel\rlo\n",
            b"stats\thel\x00lo\n",
            b"stats\t \t\v\f\n",
            b"stats\t" + b"x" * 16384 + b"\n",
            b"stats\t" + b"x" * 16385 + b"\n",
            b"compact\ta   b",
        ])
        reply = subprocess.check_output([str(BINARY)], input=payload)
        self.assertEqual(reply.splitlines(), [
            b"ERR\tInvalid request",
            b"ERR\tUnknown module or missing data",
            b"ERR\tInvalid request",
            b"ERR\tInvalid request",
            b"ERR\tInvalid request",
            b"ERR\tUnknown module or missing data",
            b"OK\t1 words, 16384 UTF-8 bytes",
            b"ERR\tInvalid request",
            b"OK\ta b",
        ])

    def test_corrupt_sqlite_and_resume(self):
        with tempfile.TemporaryDirectory() as folder:
            corrupt_db = Path(folder) / "corrupt.sqlite"
            corrupt_db.write_bytes(b"not a valid sqlite database\x00\xff")
            for args in (["compact", "hello"], ["history"]):
                proc = subprocess.run(
                    [sys.executable, "nova.py", "--db", str(corrupt_db), *args],
                    capture_output=True, text=True,
                )
                self.assertEqual(proc.returncode, 2)
                self.assertEqual(proc.stdout, "")
                self.assertNotIn("Traceback", proc.stderr)

            empty_db = Path(folder) / "empty.sqlite"
            sqlite3.connect(empty_db).close()
            hist = subprocess.run(
                [sys.executable, "nova.py", "--db", str(empty_db), "history"],
                capture_output=True, text=True, check=True,
            )
            self.assertEqual(hist.stdout, "")
            subprocess.run(
                [sys.executable, "nova.py", "--db", str(empty_db), "compact", "alpha  beta"],
                check=True, capture_output=True,
            )
            subprocess.run(
                [sys.executable, "nova.py", "--db", str(empty_db), "stats", "gamma"],
                check=True, capture_output=True,
            )
            resumed = subprocess.check_output(
                [sys.executable, "nova.py", "--db", str(empty_db), "history"],
                text=True,
            )
            self.assertEqual(resumed.splitlines(), ["2 stats 1 words, 5 UTF-8 bytes", "1 compact alpha beta"])

            bad_schema = Path(folder) / "bad_schema.sqlite"
            with sqlite3.connect(bad_schema) as conn:
                conn.execute("CREATE TABLE tasks(wrong INT)")
            proc = subprocess.run(
                [sys.executable, "nova.py", "--db", str(bad_schema), "history"],
                capture_output=True, text=True,
            )
            self.assertEqual(proc.returncode, 2)
            self.assertNotIn("Traceback", proc.stderr)

            dir_proc = subprocess.run(
                [sys.executable, "nova.py", "--db", folder, "history"],
                capture_output=True, text=True,
            )
            self.assertEqual(dir_proc.returncode, 2)

    def test_cli_exit_codes_and_limits(self):
        with tempfile.TemporaryDirectory() as folder:
            db = Path(folder) / "nova.sqlite"
            invalid_invocations = [
                ["history", "--private"],
                ["compact", "ok", "--find", "o"],
                ["compact", "ok", "--limit", "1"],
                ["history", "unexpected"],
                ["compact"],
                ["bigrams", "solo"],
                ["history", "--limit", "0"],
                ["history", "--limit", "101"],
                ["unknown", "ok"],
            ]
            for args in invalid_invocations:
                with self.subTest(args=args):
                    proc = subprocess.run(
                        [sys.executable, "nova.py", "--db", str(db), *args],
                        capture_output=True, text=True,
                    )
                    self.assertEqual(proc.returncode, 2)
                    self.assertNotIn("Traceback", proc.stderr)

            for args in (["history", "--limit", "1"], ["history", "--limit", "100"]):
                proc = subprocess.run(
                    [sys.executable, "nova.py", "--db", str(db), *args],
                    capture_output=True, text=True,
                )
                self.assertEqual(proc.returncode, 0)

            with patch.object(nova, "BINARY", Path(folder) / "missing-kernel"):
                with self.assertRaises(OSError):
                    nova.run("stats", "ok")
                with patch.object(sys, "argv", ["nova.py", "--db", str(db), "stats", "ok"]), \
                     patch("sys.stderr", new_callable=StringIO):
                    with self.assertRaises(SystemExit) as exit_err:
                        nova.main()
                    self.assertEqual(exit_err.exception.code, 2)
