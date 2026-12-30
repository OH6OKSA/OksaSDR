#!/usr/bin/env python3
"""speech-pack-mock.py CACHE [PORT]: a server for the language downloads of the live translation (roadmap 585), good and bad.

OKSASDR_SPEECH_URL=http://127.0.0.1:47585/CASE makes the app fetch from here. CASE:
  ok       the makers' file as it is (fetched once into CACHE)
  slow     the same at 4 MB/s
  missing  404
  cut      the connection closes half way
  damaged  one byte is wrong
  long     more bytes than there should be
  page     a sign-in page of a hotel's network instead of the file
"""
import http.server, os, re, sys, time, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIST = open(os.path.join(ROOT, "mobile/src/SpeechPackList.inc"), encoding="utf-8").read()
URLS = dict(re.findall(r'\{"([\w.\-]+)",\s*"(https://[^"]+)"', LIST))
CACHE = sys.argv[1]
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 47585


def original(name):
    kept = os.path.join(CACHE, name + ".gz")
    if not os.path.exists(kept):
        os.makedirs(CACHE, exist_ok=True)
        with urllib.request.urlopen(URLS[name]) as r, open(kept + ".part", "wb") as f:
            while d := r.read(1 << 20):
                f.write(d)
        os.rename(kept + ".part", kept)
    return open(kept, "rb").read()


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        m = re.fullmatch(r"/(\w+)/([\w.\-]+)\.gz", self.path)
        if not m or m[2] not in URLS or m[1] == "missing":
            self.send_error(404)
            return
        case, d = m[1], original(m[2])
        if case == "damaged":
            d = d[: len(d) // 2] + bytes([d[len(d) // 2] ^ 1]) + d[len(d) // 2 + 1:]
        elif case == "long":
            d += b"x" * 100000
        elif case == "page":
            d = b"<html>Sign in to the hotel's network</html>"
        self.send_response(200)
        self.send_header("Content-Length", str(len(d)))
        self.end_headers()
        if case == "cut":
            d = d[: len(d) // 2]
        try:
            for i in range(0, len(d), 1 << 18):
                self.wfile.write(d[i: i + (1 << 18)])
                if case == "slow":
                    time.sleep(1 / 16)
        except OSError:
            pass   # the app cancelled
        self.close_connection = True


http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
