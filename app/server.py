#!/usr/bin/env python3
"""MewPaw shell v0 local server — stdlib only."""
import http.server, functools, pathlib
root = pathlib.Path(__file__).parent
handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(root))
print("MewPaw shell v0 at http://127.0.0.1:8765  (Ctrl+C to stop)")
http.server.ThreadingHTTPServer(("127.0.0.1", 8765), handler).serve_forever()
