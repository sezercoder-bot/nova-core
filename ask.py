"""Send one explicit text request to a locally installed Ollama model."""
import argparse
import http.client
import json
import re
import sys


def request(path, payload=None):
    client = http.client.HTTPConnection("127.0.0.1", 11434, timeout=120)
    try:
        body = json.dumps(payload).encode() if payload is not None else None
        client.request("POST" if body else "GET", path, body, {"Content-Type": "application/json"})
        response = client.getresponse()
        if response.status != 200:
            raise ValueError(f"Ollama HTTP {response.status}")
        data = response.read(1048577)
        if len(data) > 1048576:
            raise ValueError("Reply exceeds 1 MiB")
        obj = json.loads(data)
        if not isinstance(obj, dict) or obj.get("error"):
            raise ValueError("Invalid Ollama response")
        return obj
    finally:
        client.close()


def models():
    tags = request("/api/tags").get("models")
    if not isinstance(tags, list):
        raise ValueError("Expected a list of installed models")
    names = set()
    for entry in tags:
        name = entry.get("name") if isinstance(entry, dict) else None
        if not isinstance(name, str) or not re.fullmatch(r"[\w./:-]+", name):
            raise ValueError("Invalid tag")
        if not entry.get("remote_host") and not entry.get("remote_model") and "cloud" not in name.lower():
            names.add(name)
    return sorted(names)


def ask(model, prompt, budget=256):
    if not prompt.strip() or len(prompt.encode()) > 16384 or not 1 <= budget <= 1024:
        raise ValueError("Use a nonempty prompt up to 16 KiB and 1–1024 tokens")
    if model not in models():
        raise ValueError("Pick an installed tag from --list")
    result = request("/api/generate", {"model": model, "prompt": prompt, "stream": False,
                                      "options": {"num_predict": budget, "temperature": 0}})
    text = result.get("response")
    if result.get("done") is not True or not isinstance(text, str) or not text.strip():
        raise ValueError("Empty or incomplete answer")
    return "".join(c for c in text if c.isprintable() or c in "\n\t")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--list", action="store_true")
    mode.add_argument("--model")
    parser.add_argument("--tokens", type=int, default=256)
    args = parser.parse_args()
    try:
        if args.list:
            print(*models(), sep="\n")
        else:
            print(ask(args.model, sys.stdin.read(16385), args.tokens))
    except (OSError, ValueError, http.client.HTTPException) as error:
        parser.error(str(error))
