import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from nova import run


class OptionTests(unittest.TestCase):
    def test_ranking(self):
        self.assertEqual(run("frequent", "b a a b c d e f"), "a (2) | b (2) | c (1) | d (1) | e (1)")

    def test_private_and_search(self):
        with tempfile.TemporaryDirectory() as folder:
            db = Path(folder) / "nova.sqlite"
            def cli(*args):
                return subprocess.check_output([sys.executable, "nova.py", "--db", str(db), *args], text=True)
            cli("compact", "private", "--private")
            self.assertFalse(db.exists())
            for value in ["a%", "b%", "other"]:
                cli("compact", value)
            self.assertEqual(cli("history", "--find", "%", "--limit", "1"), "2 compact b%\n")
            self.assertEqual(cli("history", "--find", "' OR 1=1"), "")
