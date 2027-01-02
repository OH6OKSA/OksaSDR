#!/usr/bin/env python3
"""speech-pack-mock.py CACHE [PORT]: a server for the language downloads of the live translation (roadmap 585), good and bad.
speech-pack-mock.py CACHE --fetch CODE...: only fills CACHE with these languages' files from their makers (all: every
language): what the app's own address must have. OKSASDR_SPEECH_URL=CACHE then makes the app read that folder.

OKSASDR_SPEECH_URL=http://127.0.0.1:47585/CASE makes the app fetch from here. CASE:
  ok       the makers' file as it is (fetched once into CACHE)
  slow     the same at 4 MB/s
  missing  404
  cut      the connection closes half way
  stall    half way nothing more comes, and the connection stays open
  moved    sent on to another address, as GitHub does with a release's files
  damaged  one byte is wrong
  long     more bytes than there should be
  page     a sign-in page of a hotel's network instead of the file
"""
import hashlib, http.server, os, re, sys, time, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIST = open(os.path.join(ROOT, "mobile/src/SpeechPackList.inc"), encoding="utf-8").read()
FILES = {n: (url, int(size), sha) for url, n, size, sha in
         re.findall(r'// (https://\S+)\n\s*\{"([\w.\-]+)",\s*(\d+), "(\w{64})"', LIST)}
CACHE = sys.argv[1]


def original(name):
    kept = os.path.join(CACHE, name + ".gz")
    if not os.path.exists(kept):
        url, size, sha = FILES[name]
        os.makedirs(CACHE, exist_ok=True)
        with urllib.request.urlopen(url) as r:
            d = r.read(size + 1)
        if len(d) != size or hashlib.sha256(d).hexdigest() != sha:
            raise SystemExit(f"{name}: not the file of the list")
        with open(kept + ".part", "wb") as f:
            f.write(d)
        os.rename(kept + ".part", kept)
    return open(kept, "rb").read()


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        m = re.fullmatch(r"/(\w+)/([\w.\-]+)\.gz", self.path)
        if not m or m[2] not in FILES or m[1] == "missing":
            self.send_error(404)
            return
        case, d = m[1], original(m[2])
        if case == "moved":
            self.send_response(302)
            self.send_header("Location", f"http://127.0.0.1:{PORT}/ok/{m[2]}.gz")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if case == "damaged":
            d = d[: len(d) // 2] + bytes([d[len(d) // 2] ^ 1]) + d[len(d) // 2 + 1:]
        elif case == "long":
            d += b"x" * 100000
        elif case == "page":
            d = b"<html>Sign in to the hotel's network</html>"
        self.send_response(200)
        self.send_header("Content-Length", str(len(d)))
        self.end_headers()
        if case in ("cut", "stall"):
            d = d[: len(d) // 2]
        try:
            for i in range(0, len(d), 1 << 18):
                self.wfile.write(d[i: i + (1 << 18)])
                if case == "slow":
                    time.sleep(1 / 16)
            if case == "stall":
                self.wfile.flush()
                time.sleep(60)
        except OSError:
            pass   # the app cancelled
        self.close_connection = True


if sys.argv[2:3] == ["--fetch"]:
    for code, files in re.findall(r'\{"(\w\w)", "[^"]+", \{([^}]*)\}\}', LIST):
        if code in sys.argv[3:] or "all" in sys.argv[3:]:
            for name in ["vad.onnx"] + re.findall(r'"([^"]+)"', files):
                print(code, name, len(original(name)))
    raise SystemExit
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 47585
http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
