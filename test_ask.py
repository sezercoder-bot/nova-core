from unittest import TestCase
from unittest.mock import patch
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
