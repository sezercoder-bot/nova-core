"""Route a local text task to the C++ core and remember successful results."""
import argparse
from contextlib import closing
import os
import re
from pathlib import Path
import sqlite3
import subprocess


BINARY = Path(__file__).resolve().with_name("kernel.exe" if os.name == "nt" else "kernel")


def modules():
    response = subprocess.run([str(BINARY), "--modules"], capture_output=True,
                              encoding="utf-8", timeout=5, check=True)
    names = response.stdout.splitlines()
    if (not names or len(names) != len(set(names)) or "history" in names
            or not all(re.fullmatch("[a-z][a-z0-9-]{0,31}", name) for name in names)):
        raise ValueError("Invalid kernel module list")
    return names


def run(command, text):
    if not re.fullmatch("[a-z][a-z0-9-]{0,31}", command):
        raise ValueError("Invalid command")
    if not text.strip() or "\x00" in text or "\n" in text or "\r" in text or len(text.encode()) > 16384:
        raise ValueError("Use one line of text up to 16 KiB")
    response = subprocess.run([str(BINARY)],
                              input=command + "\t" + text + "\n", encoding="utf-8",
                              timeout=5, capture_output=True, check=True)
    status, separator, value = response.stdout.rstrip("\n").partition("\t")
    if status == "ERR" and value == "Expected at least two words":
        raise ValueError(value)
    if status != "OK" or not separator or "\n" in value or not value:
        raise ValueError("Invalid kernel reply")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    try:
        choices = [*modules(), "history"] if BINARY.is_file() else None
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))
    parser.add_argument("command", choices=choices)
    parser.add_argument("text", nargs="?")
    parser.add_argument("--db", type=Path, default=Path("nova.sqlite"))
    parser.add_argument("--private", action="store_true", help="Skip history storage")
    parser.add_argument("--find", help="Literal substring of stored results")
    parser.add_argument("--limit", type=int, default=None, help="History rows (1-100)")
    args = parser.parse_args()
    if args.command != "history" and (args.find is not None or args.limit is not None):
        parser.error("--find and --limit require history")
    if args.command == "history" and args.private:
        parser.error("Private mode cannot read history")
    if args.limit is not None and not 1 <= args.limit <= 100:
        parser.error("--limit must be between 1 and 100")
    if (args.command == "history") != (args.text is None):
        parser.error("Text modules require text, history takes none")
    try:
        if args.command != "history":
            output = run(args.command, args.text)
            if args.private:
                print(output)
                return
        with closing(sqlite3.connect(args.db)) as conn:
            with conn:
                conn.execute("CREATE TABLE IF NOT EXISTS tasks (id INTEGER PRIMARY KEY, module TEXT, result TEXT)")
                if args.command == "history":
                    query = ("SELECT id,module,result FROM tasks WHERE instr(result, ?) > 0 "
                             "ORDER BY id DESC LIMIT ?")
                    for row in conn.execute(query, (args.find or "", args.limit or 10)):
                        print(*row)
                else:
                    conn.execute("INSERT INTO tasks(module,result) VALUES (?,?)", (args.command, output))
                    print(output)
    except (OSError, ValueError, subprocess.SubprocessError, sqlite3.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
