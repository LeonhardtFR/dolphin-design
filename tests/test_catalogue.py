"""Release discovery. Exercise the normal verification path, with no network calls."""
import json
from unittest import TestCase
from unittest.mock import patch
from resources import releases as r


class CatalogueTests(TestCase):
    def lookup(self, first, second, channel="stable"):
        with patch.object(r, "fetch", side_effect=[json.dumps(first).encode(), json.dumps(second).encode()]) as get:
            result = r.query(channel, "2.8.3")
            if get.call_count == 2:
                self.assertEqual(get.call_args.args[0], f"https://api.github.com/repos/{r.REPO}/releases/latest")
            return result, get.call_count

    def test_empty_stable_feed_uses_second_endpoint(self):
        result, calls = self.lookup([], {"tag_name": "v2.9.3"})
        self.assertEqual(calls, 2)
        self.assertEqual(result["version"], "2.9.3")
        self.assertNotIn("download", result)
        self.assertTrue(result["reason"])

    def test_incomplete_feed_is_not_success(self):
        for body in [{}, {"tag_name": "v2.9.3", "draft": True},
                     {"tag_name": "v2.9.3", "prerelease": True}, {"tag_name": "v2.10.0-beta.1"}]:
            with self.subTest(body=body), self.assertRaises(RuntimeError):
                self.lookup([], body)

    def test_beta_does_not_use_stable_fallback(self):
        with patch.object(r, "fetch", return_value=b"[]") as get, self.assertRaises(RuntimeError):
            try:
                r.query("beta", "2.8.3")
            finally:
                self.assertEqual(get.call_count, 1)

    def test_happy_path_does_not_add_requests(self):
        for version in ["2.8.3", "2.9.3"]:
            result, calls = self.lookup([None, {}, {"tag_name": "v" + version}], {})
            self.assertEqual(result["available"], version == "2.9.3")
            self.assertEqual(calls, 1)

    def test_network_failure_does_not_trigger_extra_calls(self):
        with patch.object(r, "fetch", side_effect=RuntimeError("Offline")) as get:
            with self.assertRaises(RuntimeError):
                r.query("stable", "2.8.3")
            self.assertEqual(get.call_count, 1)

    def test_latest_display_does_not_offer_older_release(self):
        for version in ("2.10.0", "2.9.3"):
            with patch.object(r, "fetch", return_value=json.dumps([{"tag_name": "v" + version}]).encode()):
                result = r.query("stable", "2.10.0")
                self.assertEqual(result, {"available": False, "latest": version})

    def test_unreadable_feed_is_not_success(self):
        with patch.object(r, "fetch", return_value=b"<html>"):
            with self.assertRaises(RuntimeError):
                r.query("stable", "2.8.3")

    def test_invalid_assets_never_authorize_an_update(self):
        row = dict(tag_name="v2.10.0", assets=[None, {"name": []}, {}, 42], body={})
        result = r.latest([row], "stable", "2.9.3")
        self.assertTrue(result["available"])
        self.assertIn("reason", result)
        self.assertNotIn("download", result)

    def test_partial_release_metadata(self):
        for assets in (1, True, {"count": 2}, "pending"):
            with self.subTest(assets=assets):
                result, calls = self.lookup([{"tag_name": "v2.11.0", "assets": assets}], {})
                self.assertEqual(calls, 1)
                self.assertTrue(result["available"])
                self.assertIn("reason", result)
                self.assertNotIn("download", result)

    def test_truncated_response_is_a_check_error(self):
        import http.client
        with patch.object(r.urllib.request, "build_opener") as opener:
            opener.return_value.open.return_value.__enter__.return_value.read.side_effect = (
                http.client.IncompleteRead(b"partial"))
            with self.assertRaises(RuntimeError):
                r.query("stable", "2.10.0")
