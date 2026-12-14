"""Launch the offline bundle on loopback only."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import os
import webbrowser

os.chdir(Path(__file__).resolve().parent)
with ThreadingHTTPServer(("127.0.0.1", 0), SimpleHTTPRequestHandler) as server:
    url = "http://127.0.0.1:%d/" % server.server_port
    print("Star03 HUB", url, flush=True)
    print("Keep this window open until the tablet reconnects.", flush=True)
    webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
