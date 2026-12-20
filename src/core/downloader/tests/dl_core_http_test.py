#!/usr/bin/env python3
"""PAW-03: compile dl_core_test and run it against a real local HTTP
server covering 206 pause/resume, 200 non-range fallback, ETag
change (If-Range), mid-transfer drop, expired-link resume, crash
reconcile and streaming SHA-256. No mocks: real sockets, real files.
"""
import http.server
import os
import shutil
import subprocess
import sys
import tempfile
import threading

TOTAL = 300000
DATA = bytes(((i * 31 + 7) % 251) for i in range(TOTAL))
ETAG_STATE = {"etag": '"v1"', "hits": 0}


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def _send(self, status, body, extra=None):
        self.send_response(status)
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if body:
            self.wfile.write(body)

    def _range(self):
        rng = self.headers.get("Range", "")
        if not rng.startswith("bytes="):
            return None
        spec = rng[6:]
        start_s, _, end_s = spec.partition("-")
        start = int(start_s) if start_s else 0
        end = int(end_s) if end_s else TOTAL - 1
        return start, min(end, TOTAL - 1)

    def do_GET(self):
        path = self.path
        if path == "/norange":
            self._send(200, DATA, {"ETag": '"nr"'})
            return
        if path == "/expired":
            self._send(403, b"expired", {})
            return
        if path == "/etag":
            ETAG_STATE["hits"] += 1
            current = ETAG_STATE["etag"]
            if_range = self.headers.get("If-Range")
            if if_range and if_range != current:
                self._send(200, DATA, {"ETag": current})
                return
            rng = self._range()
            start, end = rng if rng else (0, TOTAL - 1)
            body = DATA[start:end + 1]
            self._send(206, body, {
                "Content-Range": f"bytes {start}-{end}/{TOTAL}",
                "ETag": current,
                "Last-Modified": "Wed, 01 Jan 2025 00:00:00 GMT",
                "Accept-Ranges": "bytes",
            })
            # File changes after the first fetch.
            ETAG_STATE["etag"] = '"v2"'
            return
        if path == "/drop":
            rng = self._range()
            start, end = rng if rng else (0, TOTAL - 1)
            body = DATA[start:end + 1]
            self.send_response(206)
            self.send_header("Content-Range",
                             f"bytes {start}-{end}/{TOTAL}")
            self.send_header("ETag", '"v1"')
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body[:40000])  # then drop mid-transfer
            self.connection.close()
            return
        # /file: full Range + If-Range support
        if_range = self.headers.get("If-Range")
        if if_range and if_range not in ('"v1"', "Wed, 01 Jan 2025 00:00:00 GMT"):
            self._send(200, DATA, {"ETag": '"v1"'})
            return
        rng = self._range()
        if rng is None:
            self._send(200, DATA, {"ETag": '"v1"', "Accept-Ranges": "bytes"})
            return
        start, end = rng
        body = DATA[start:end + 1]
        self._send(206, body, {
            "Content-Range": f"bytes {start}-{end}/{TOTAL}",
            "ETag": '"v1"',
            "Last-Modified": "Wed, 01 Jan 2025 00:00:00 GMT",
            "Accept-Ranges": "bytes",
        })


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    src = os.path.join(here, "dl_core_test.cc")
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "dl_core_test" +
                           (".exe" if os.name == "nt" else ""))
        candidates = []
        if os.environ.get("CXX"):
            candidates.append(os.environ["CXX"])
        for c in ("c++", "g++", "clang++"):
            if shutil.which(c) and c not in candidates:
                candidates.append(c)
        if not candidates:
            print("no C++ compiler found (c++/g++/clang++)", file=sys.stderr)
            return 1
        build = None
        for cxx in candidates:
            cmd = [cxx, "-std=c++17", "-O1", "-o", exe, src]
            if os.name == "nt":
                cmd.append("-lws2_32")
            build = subprocess.run(cmd, capture_output=True, text=True)
            if build.returncode == 0:
                break
        if build is None or build.returncode != 0:
            if build:
                print(build.stdout)
                print(build.stderr, file=sys.stderr)
            return 1
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        port = server.server_address[1]
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            run = subprocess.run([exe, "127.0.0.1", str(port), tmp],
                                 capture_output=True, text=True, timeout=120)
        finally:
            server.shutdown()
        print(run.stdout)
        if run.returncode != 0:
            print(run.stderr, file=sys.stderr)
            return run.returncode
    print("dl_core_http_test: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
