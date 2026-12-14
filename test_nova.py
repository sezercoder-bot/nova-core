from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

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
