import http.client
from io import StringIO
import subprocess
import sys
from unittest import TestCase
from unittest.mock import MagicMock, patch
import ask


class LocalRequest(TestCase):
    @patch("ask.request")
    def test_budget(self, send):
        send.side_effect = [{"models": [{"name": "demo:7b"}]},
                            {"response": "yanıt\x1b", "done": True}]
        self.assertEqual(ask.ask("demo:7b", "çay", 42), "yanıt")
        self.assertEqual(send.call_args.args[1]["options"]["num_predict"], 42)

    @patch("ask.request")
    def test_remote(self, send):
        send.return_value = {"models": [{"name": "demo", "remote_host": "example"}]}
        with self.assertRaises(ValueError):
            ask.ask("demo", "test")
        self.assertEqual(send.call_count, 1)

    @patch("ask.request")
    def test_incomplete_and_oversize(self, send):
        send.side_effect = [{"models": [{"name": "demo"}]}, {"done": False}]
        for text in ["test", "ç" * 8193, " "]:
            with self.assertRaises(ValueError):
                ask.ask("demo", text)
        self.assertEqual(send.call_count, 2)

    @patch("ask.request")
    def test_ambiguous_tags_are_excluded(self, send):
        send.return_value = {"models": [{"name": "demo"}, {"name": "demo", "remote_model": "x"},
                                        {"name": "local:7b"}]}
        self.assertEqual(ask.models(), ["local:7b"])
        with self.assertRaises(ask.ModelUnavailable):
            ask.ask("demo", "test")
        self.assertTrue(all(call.args == ("/api/tags",) for call in send.call_args_list))

    @patch("ask.request")
    def test_invalid_tag_list_and_unprintable_reply(self, send):
        send.side_effect = [{"models": [{"name": "test"}] * 513},
                            {"models": [{"name": "-option"}]},
                            {"models": [{"name": "local"}]},
                            {"response": "\x1b", "done": True}]
        with self.assertRaises(ValueError):
            ask.models()
        with self.assertRaises(ValueError):
            ask.models()
        with self.assertRaises(ValueError):
            ask.ask("local", "test")

    @patch("http.client.HTTPConnection")
    def test_request_error_and_size_limits(self, conn_cls):
        def setup_response(status, body):
            resp = MagicMock(status=status)
            resp.read.return_value = body
            conn = MagicMock()
            conn.getresponse.return_value = resp
            conn_cls.return_value = conn
            return conn

        conn = setup_response(200, b'{"models": []}')
        self.assertEqual(ask.request("/api/tags"), {"models": []})
        conn.close.assert_called_once()

        for status, body in [
            (500, b"{}"),
            (200, b"x" * 1048577),
            (200, b"{not-json"),
            (200, b"[]"),
            (200, b'{"error": "bad model"}'),
        ]:
            conn = setup_response(status, body)
            with self.subTest(status=status, size=len(body)), self.assertRaises(ValueError):
                ask.request("/api/tags")
            conn.close.assert_called_once()

    def test_cli_exit_codes(self):
        for args, stdin_text, expected in [
            ([], "", 2),
            (["--list", "--model", "demo"], "", 2),
            (["--model", "demo", "--tokens", "abc"], "hi", 2),
            (["--model", "demo"], "   \n", 6),
            (["--model", "demo"], "a" * 16385, 6),
            (["--model", "demo", "--tokens", "0"], "hi", 6),
            (["--model", "demo", "--tokens", "1025"], "hi", 6),
        ]:
            with self.subTest(args=args, expected=expected):
                proc = subprocess.run(
                    [sys.executable, "ask.py", *args],
                    input=stdin_text, capture_output=True, text=True,
                )
                self.assertEqual(proc.returncode, expected)
                self.assertNotIn("Traceback", proc.stderr)

        with patch("ask.request") as send, patch("sys.stderr", new_callable=StringIO), \
             patch("sys.stdin", StringIO("hello")):
            send.side_effect = [{"models": [{"name": "other:1"}]}]
            with self.assertRaises(SystemExit) as cm:
                ask.main(["--model", "missing:1"])
            self.assertEqual(cm.exception.code, 3)

            send.side_effect = TimeoutError("timed out")
            with self.assertRaises(SystemExit) as cm:
                ask.main(["--list"])
            self.assertEqual(cm.exception.code, 4)

            for err in (OSError("refused"), http.client.HTTPException("bad")):
                send.side_effect = err
                with self.assertRaises(SystemExit) as cm:
                    ask.main(["--list"])
                self.assertEqual(cm.exception.code, 5)

            send.side_effect = ValueError("bad json")
            with self.assertRaises(SystemExit) as cm:
                ask.main(["--list"])
            self.assertEqual(cm.exception.code, 6)

        with patch("ask.request") as send, patch("sys.stdout", new_callable=StringIO) as out:
            send.return_value = {"models": [{"name": "local:1"}]}
            ask.main(["--list"])
            self.assertEqual(out.getvalue().strip(), "local:1")
