"""Exercise Qt, the packaged helper and HTTP against a temporary local fixture."""
import json
import os
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import subprocess
import sys
import threading


class Fixture(BaseHTTPRequestHandler):
    def reply(self, data):
        self.send_response(200)
        self.end_headers()
        self.wfile.write(json.dumps(data).encode())

    def do_GET(self):
        assert self.path == "/api/tags"
        self.reply({"models": [{"name": "fixture:1"}]})

    def do_POST(self):
        assert self.path == "/api/generate"
        request = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        assert request["model"] == "fixture:1"
        if self.server.summary:
            assert request["prompt"].endswith("Örnek rapor · Olay 6")
            assert "güvenilmeyen" in request["prompt"]
        else:
            assert request["prompt"] == "örnek soru"
        assert request["options"]["num_predict"] == 512
        self.reply({"done": True, "response": "örnek yanıt"})


if __name__ == "__main__":
    binary = Path(sys.argv[1] if len(sys.argv) > 1 else "build/nova-desktop").absolute()
    with HTTPServer(("127.0.0.1", 11434), Fixture) as server:
        server.timeout = 5
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            for mode in ("--test-ollama", "--test-ollama-summary"):
                server.summary = mode.endswith("-summary")
                subprocess.run([binary, mode], check=True, timeout=15,
                               env={**os.environ, "QT_QPA_PLATFORM": "offscreen"})
        finally:
            server.shutdown()
