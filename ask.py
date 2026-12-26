"""Send one explicit text request to a locally installed Ollama model."""
import argparse
import http.client
import json
import re
import sys


class ModelUnavailable(ValueError):
    """The selected tag is absent from the current local list."""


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
    if len(tags) > 512:
        raise ValueError("Too many model entries")
    names = set()
    excluded = set()
    for entry in tags:
        name = entry.get("name") if isinstance(entry, dict) else None
        if not isinstance(name, str) or not re.fullmatch(r"[\w][\w./:-]{0,255}", name):
            raise ValueError("Invalid tag")
        if entry.get("remote_host") or entry.get("remote_model") or "cloud" in name.lower():
            excluded.add(name)
        else:
            names.add(name)
    return sorted(names - excluded)


def ask(model, prompt, budget=256):
    if not prompt.strip() or len(prompt.encode()) > 16384 or not 1 <= budget <= 1024:
        raise ValueError("Use a nonempty prompt up to 16 KiB and 1–1024 tokens")
    if model not in models():
        raise ModelUnavailable("Pick an installed tag from --list")
    result = request("/api/generate", {"model": model, "prompt": prompt, "stream": False,
                                      "options": {"num_predict": budget, "temperature": 0}})
    text = result.get("response")
    if result.get("done") is not True or not isinstance(text, str) or not text.strip():
        raise ValueError("Empty or incomplete answer")
    cleaned = "".join(c for c in text if c.isprintable() or c in "\n\t")
    if not cleaned.strip():
        raise ValueError("No printable content")
    return cleaned


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--list", action="store_true")
    mode.add_argument("--model")
    parser.add_argument("--tokens", type=int, default=256)
    args = parser.parse_args(argv)
    try:
        if args.list:
            print(*models(), sep="\n")
        else:
            print(ask(args.model, sys.stdin.read(16385), args.tokens))
    except ModelUnavailable:
        parser.exit(3, "Local model unavailable\n")
    except TimeoutError:
        parser.exit(4, "Local request timed out\n")
    except (OSError, http.client.HTTPException):
        parser.exit(5, "Cannot reach local service\n")
    except (ValueError, RecursionError):
        parser.exit(6, "Invalid input or local response\n")


if __name__ == "__main__":
    main()
