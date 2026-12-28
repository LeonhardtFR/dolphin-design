"""Loopback-only, read-only WebDAV fixture. Never contact an external service."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import sys
import tempfile
from threading import Thread
from urllib.parse import urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview


class Share(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def reply(self, status, data=b"", mime="text/plain"):
        self.send_response(status)
        self.send_header("Content-Type", mime)
        self.send_header("DAV", "1")
        self.send_header("Allow", "OPTIONS, HEAD, GET, PROPFIND")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def do_OPTIONS(self):
        self.reply(200)

    def do_GET(self):
        if urlsplit(self.path).path in ("/share/Remote.txt", "/share/Recovered.txt"):
            self.reply(200, b"example")
        else:
            self.reply(404)

    do_HEAD = do_GET

    def do_PROPFIND(self):
        self.rfile.read(min(8192, int(self.headers.get("Content-Length", 0))))
        if self.server.offline.exists():
            self.server.failures += 1
            self.reply(503)
            return
        path = urlsplit(self.path).path.rstrip("/")
        if path not in ("", "/share", "/share/Remote.txt", "/share/Recovered.txt"):
            return self.reply(404)
        def entry(href, is_dir):
            kind = "<D:collection/>" if is_dir else ""
            mime = "httpd/unix-directory" if is_dir else "text/plain"
            return (f'<D:response><D:href>{href}</D:href><D:propstat><D:prop>'
                    f'<D:resourcetype>{kind}</D:resourcetype><D:getcontenttype>{mime}</D:getcontenttype>'
                    '<D:getlastmodified>Wed, 01 Jul 2026 10:00:00 GMT</D:getlastmodified>'
                    '<D:getcontentlength>7</D:getcontentlength></D:prop>'
                    '<D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>')
        row = entry(path + "/", True)
        if path.endswith(".txt"):
            row = entry(path, False)
        elif self.headers.get("Depth") != "0":
            self.server.lists += 1
            row += entry("/share/Recovered.txt" if self.server.failures else "/share/Remote.txt", False)
        self.reply(207, ('<?xml version="1.0"?><D:multistatus xmlns:D="DAV:">' +
                         row + '</D:multistatus>').encode(), "application/xml")


def main():
    module, driver = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="dolphin-design-qa-") as directory, \
            ThreadingHTTPServer(("127.0.0.1", 0), Share) as server:
        home = Path(directory)
        server.offline = home / ".offline"
        server.failures = server.lists = 0
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            env = preview.make_profile(home)
            preview.samples(home)
            url = f"webdav://127.0.0.1:{server.server_port}/share/"
            env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=directory, DOLPHIN_DESIGN_QA=directory,
                       DOLPHIN_QA_DAV=url, DOLPHIN_DESIGN_LANGUAGE="en", LC_ALL="C", LANGUAGE="en",
                       NO_PROXY="127.0.0.1,localhost", no_proxy="127.0.0.1,localhost")
            for key in list(env):
                if key.lower() in ("all_proxy", "http_proxy", "https_proxy"):
                    del env[key]
            code = preview.start(home, module, env, [home, url], driver=driver)
        finally:
            server.shutdown()
            thread.join()
        print(f"WebDAV listings {server.lists}, service errors {server.failures}", flush=True)
        if code or server.lists < 2 or server.failures < 1 or not (home / ".success").is_file():
            raise SystemExit(f"WebDAV interaction failed (Dolphin status {code})")


if __name__ == "__main__":
    main()
