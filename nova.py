"""Route a local text task to the C++ core and remember successful results."""
import argparse
import os
from pathlib import Path
import sqlite3
import subprocess


def run(command, text):
    if not text or "\n" in text or "\r" in text or len(text.encode()) > 16384:
        raise ValueError("Use one line of text up to 16 KiB")
    binary = "kernel.exe" if os.name == "nt" else "kernel"
    response = subprocess.run([str(Path(__file__).resolve().with_name(binary))],
                              input=command + "\t" + text + "\n", encoding="utf-8",
                              timeout=5, capture_output=True, check=True)
    status, separator, value = response.stdout.rstrip("\n").partition("\t")
    if status != "OK" or not separator:
        raise ValueError("Invalid kernel reply")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("stats", "compact", "frequent", "history"))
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
        with sqlite3.connect(args.db) as db:
            db.execute("CREATE TABLE IF NOT EXISTS tasks (id INTEGER PRIMARY KEY, module TEXT, result TEXT)")
            if args.command == "history":
                query = ("SELECT id,module,result FROM tasks WHERE instr(result, ?) > 0 "
                         "ORDER BY id DESC LIMIT ?")
                for row in db.execute(query, (args.find or "", args.limit or 10)):
                    print(*row)
            else:
                db.execute("INSERT INTO tasks(module,result) VALUES (?,?)", (args.command, output))
                print(output)
    except (OSError, ValueError, subprocess.SubprocessError, sqlite3.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
