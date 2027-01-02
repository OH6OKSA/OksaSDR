#!/usr/bin/env python3
"""Tries the sender of OksaSDR Alert whole, on this machine and against
nothing real: a cluster, the park lists, Apple's and Google's push services
are all played here. Usage: try.py PATH/TO/oksasdr-alertd
"""
import atexit, base64, hashlib, http.client, http.server, json, os, re, shutil, socket, subprocess, sys, tempfile, threading, time, uuid

PROGRAM = os.path.abspath(sys.argv[1])
work = tempfile.mkdtemp(prefix="alertd-try-")
checks = failed = 0


def check(ok, what):
    global checks, failed
    checks += 1
    if not ok:
        failed += 1
    print(("ok   " if ok else "FAIL ") + what, flush=True)


# --- the services played here -------------------------------------------------
pushes = []          # (service, token, headers, body)
answers = {}         # token -> (status, body) for a service to refuse with
token_asked = []


class Services(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def reply(self, status, body):
        data = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        self.reply(200, [])

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/token":
            token_asked.append(body.decode())
            self.reply(200, {"access_token": "played", "expires_in": 3600})
            return
        o = json.loads(body)
        if self.path.startswith("/3/device/"):
            token, service = self.path.rsplit("/", 1)[1], "apple"
        else:
            token, service = o["message"]["token"], "google"
        pushes.append((service, token, {k.lower(): v for k, v in self.headers.items()}, o))
        self.reply(*answers.get(token, (200, {})))


services = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Services)
threading.Thread(target=services.serve_forever, daemon=True).start()
base = "http://127.0.0.1:%d" % services.server_port


class Cluster:
    def __init__(self):
        self.s = socket.create_server(("127.0.0.1", 0))
        self.port = self.s.getsockname()[1]
        self.line = None
        self.heard = b""
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            c, _ = self.s.accept()
            c.sendall(b"login: ")
            self.line = c
            threading.Thread(target=self.listen, args=(c,), daemon=True).start()

    def listen(self, c):
        try:
            while data := c.recv(4096):
                self.heard += data
        except OSError:
            pass

    def spot(self, by, khz, call, comment):
        text = "DX de %-10s%8.1f  %-13s%-31s%s\r\n" % (by + ":", khz, call, comment, time.strftime("%H%MZ", time.gmtime()))
        self.line.sendall(text.encode())


one, two = Cluster(), Cluster()

# --- keys made for this run only -----------------------------------------------
subprocess.run(["openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256", "-out", work + "/apple.p8"],
               check=True, capture_output=True)
subprocess.run(["openssl", "pkey", "-in", work + "/apple.p8", "-pubout", "-out", work + "/apple.pub"], check=True)
rsa = subprocess.run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048"], check=True,
                     capture_output=True, text=True).stdout
json.dump({"project_id": "played", "client_email": "a@played", "private_key": rsa}, open(work + "/google.json", "w"))

os.mkdir(work + "/data")
env = dict(os.environ, HOME=work + "/data", XDG_CONFIG_HOME=work + "/data/c", XDG_DATA_HOME=work + "/data/d",
           XDG_CACHE_HOME=work + "/data/e", ALERT_DATA=work + "/data", ALERT_ADDRESS="127.0.0.1", ALERT_PORT="0",
           ALERT_LOGIN="N0CALL-9", ALERT_CLUSTERS="127.0.0.1:%d,127.0.0.1:%d" % (one.port, two.port),
           ALERT_POTA_URL=base + "/pota", ALERT_WWFF_URL=base + "/wwff", ALERT_STATS_S="5", ALERT_SILENT_S="6",
           APNS_KEY_FILE=work + "/apple.p8", APNS_KEY_ID="KEY1234567", APNS_TEAM_ID="TEAM123456", APNS_TOPIC="fi.example.app",
           APNS_HOST=base, FCM_ACCOUNT_FILE=work + "/google.json", FCM_HOST=base, FCM_TOKEN_URL=base + "/token")


daemon = None
atexit.register(lambda: daemon and daemon.poll() is None and daemon.kill())


def start():
    global daemon, port
    log = open(work + "/log.txt", "a")
    mark = os.path.getsize(work + "/log.txt")
    daemon = subprocess.Popen([PROGRAM], env=env, stdout=log, stderr=log)
    for _ in range(100):
        time.sleep(0.05)
        m = re.search(r"listening on port (\d+)", open(work + "/log.txt").read()[mark:])
        if m:
            port = int(m[1])
            return
    print(open(work + "/log.txt").read())
    sys.exit("the program did not start")


def ask(method, path, body=None, secret=None, headers=None):
    c = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
    h = dict(headers or {})
    if secret:
        h["Authorization"] = "Bearer " + secret
    data = body if isinstance(body, (bytes, type(None))) else json.dumps(body).encode()
    c.request(method, path, data, h)
    r = c.getresponse()
    text = r.read()
    return r.status, json.loads(text) if text else None


def wait(condition, seconds=4.0):
    end = time.time() + seconds
    while time.time() < end:
        if condition():
            return True
        time.sleep(0.03)
    return False


def device(token, platform="apple", rules=None, **more):
    return dict({"platform": platform, "token": token, "rules": rules or []}, **more)


def to(token):
    return [p for p in pushes if p[1] == token]


start()
check(wait(lambda: b"N0CALL-9" in one.heard), "logs on to the first cluster")
check(wait(lambda: b"set/skimmer" in one.heard), "asks for the skimmers' spots")

S1, S2 = "a" * 43, "b" * 43
ann, bob, cat = (str(uuid.uuid4()) for _ in range(3))
A, B, C = "ab" * 32, "g" * 140, "cd" * 32
calls = {"id": "1", "on": True, "what": "calls", "calls": ["3Y0*", "VK9XY"]}

# --- the door -------------------------------------------------------------------
check(ask("PUT", "/v1/device/" + ann, device(A, rules=[calls]))[0] == 401, "no secret, no entry")
check(ask("PUT", "/v1/device/" + ann, device(A, rules=[calls]), "short")[0] == 401, "a short secret is refused")
check(ask("PUT", "/v1/device/" + ann, device(A, rules=[calls]), S1) == (200, {"ok": True, "rules": 1}), "a device registers")
check(ask("PUT", "/v1/device/" + ann, device(C), S2)[0] == 401, "another secret cannot change it")
check(ask("GET", "/v1/device/%s/recent" % ann, None, S2)[0] == 401, "nor read it")
check(ask("DELETE", "/v1/device/" + ann, None, S2)[0] == 401, "nor remove it")
check(ask("GET", "/v1/device/%s/recent" % uuid.uuid4(), None, S1)[0] == 401, "an unknown device looks the same")
check(ask("PUT", "/v1/device/not-a-uuid", device(A), S1)[0] == 404, "an id that is none")
check(ask("PUT", "/v1/device/../../etc/passwd-000000000000000000", device(A), S1)[0] == 404, "a path upwards")
check(ask("PUT", "/v1/device/" + "." * 36, device(A), S1)[0] == 400, "dots for an id")
check(ask("PUT", "/v1/device/" + bob, device("xyz"), S1)[0] == 400, "a push address that is none")
check(ask("PUT", "/v1/device/" + bob, device(A + "/../x"), S1)[0] == 400, "a push address with a path in it")
check(ask("PUT", "/v1/device/" + bob, b"{", S1)[0] == 400, "broken JSON")
check(ask("PUT", "/v1/device/" + bob, device(C, rules=[calls] * 51), S1)[0] == 400, "too many rules")
check(ask("PUT", "/v1/device/" + bob, device(C, rules=[dict(calls, calls=["x" * 33])]), S1)[0] == 400, "too long a call")
check(ask("PUT", "/v1/device/" + bob, b" " * (600 * 1024), S1)[0] == 413, "too large a body")


def raw(data):
    s = socket.create_connection(("127.0.0.1", port), 5)
    s.sendall(data)
    got = b""
    try:
        while d := s.recv(4096):
            got += d
    except OSError:
        pass
    return got[:12]


check(raw(b"nonsense\r\n\r\n") == b"HTTP/1.1 400", "not HTTP")
check(raw(b"PUT / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n") == b"HTTP/1.1 411", "chunks are refused")
check(raw(b"PUT / HTTP/1.1\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n") == b"HTTP/1.1 400", "two lengths are refused")
check(raw(b"GET / HTTP/1.1\r\nX: " + b"y" * 20000 + b"\r\n\r\n") == b"HTTP/1.1 431", "too long a head")

# --- spots ----------------------------------------------------------------------
one.spot("SM5ABC", 14023.5, "3Y0J", "CW up 2")
check(wait(lambda: to(A)), "a call on the list is pushed")
p = to(A)[0]
check(p[3]["aps"]["alert"]["title"] == "3Y0J 14.0235 CW", "title: " + p[3]["aps"]["alert"]["title"])
check(p[3]["aps"]["alert"]["body"] == "20m. On your list, Antarctica", "text: " + p[3]["aps"]["alert"]["body"])
check(p[2].get("apns-topic") == "fi.example.app" and p[2].get("apns-push-type") == "alert", "Apple's headers")
check(p[3]["spot"]["call"] == "3Y0J" and p[3]["spot"]["mhz"] == "14.023500", "what the tap reads")
# The signature is checked by OpenSSL itself, not by our own code.
head, claims, sig = p[2]["authorization"].split(" ")[1].split(".")
unb = lambda t: base64.urlsafe_b64decode(t + "=" * (-len(t) % 4))
rs = unb(sig)
num = lambda b: (lambda v: b"\x02" + bytes([len(v)]) + v)(b.lstrip(b"\0") if b.lstrip(b"\0")[0] < 128 else b"\0" + b.lstrip(b"\0"))
der = num(rs[:32]) + num(rs[32:])
open(work + "/sig", "wb").write(b"\x30" + bytes([len(der)]) + der)
open(work + "/text", "w").write(head + "." + claims)
v = subprocess.run(["openssl", "dgst", "-sha256", "-verify", work + "/apple.pub", "-signature", work + "/sig", work + "/text"],
                   capture_output=True, text=True)
check("Verified OK" in v.stdout, "Apple's token verifies with OpenSSL")
check(json.loads(unb(head)) == {"alg": "ES256", "kid": "KEY1234567"} and json.loads(unb(claims))["iss"] == "TEAM123456",
      "and says who we are")

one.spot("DL1ABC", 14024.0, "3Y0J", "CW")
one.spot("DL1ABC", 21024.0, "3Y0J/P", "CW")
check(wait(lambda: len(to(A)) == 2), "another band alerts")
time.sleep(0.3)
check(len(to(A)) == 2, "the same band within 30 minutes does not")

needed = {"id": "n", "on": True, "what": "needed", "neededOnBand": True, "bands": ["20m"], "modes": ["CW"], "from": "continent"}
check(ask("PUT", "/v1/device/" + bob, device(B, "google", [needed], place={"country": "OH", "continent": "EU"},
                                             worked={"JA": ["20m"], "ZL": ["40m"]}), S1)[0] == 200, "an Android device registers")
one.spot("SM5ABC", 14010.0, "JA1XYZ", "CW")       # worked on the band
one.spot("K1ABC", 14011.0, "ZL1AB", "CW")         # heard elsewhere
one.spot("SM5ABC", 14074.0, "ZL3CD", "FT8")       # another mode
one.spot("SM5ABC-#", 14012.0, "ZL2EF", "CW 22 dB 28 WPM CQ")
one.spot("SM5ABC", 14013.0, "VP8AA", "CW")
check(wait(lambda: len(to(B)) == 2), "needed countries: the two that fit")
time.sleep(0.3)
texts = [p[3]["message"]["data"]["body"] for p in to(B)]
check(texts == ["20m. New on 20m: New Zealand", texts[-1]] and "A new DXCC: " in texts[1], " | ".join(texts))
check(len(token_asked) == 1 and to(B)[0][2]["authorization"] == "Bearer played", "Google's access is asked for once")

# --- quiet, snooze, test, gone ------------------------------------------------------
day = {"on": True, "from": 0, "to": 1439}
dan = str(uuid.uuid4())
D = "%064x" % 0xd4
places = {"id": "p", "on": True, "what": "places", "places": ["VK1", "AU"], "modes": ["CW", "PSK"]}
check(ask("PUT", "/v1/device/" + dan, device(D, rules=[places]), S1) == (200, {"ok": True, "rules": 1}), "a rule for parks and summits")
one.spot("SM5ABC", 14062.0, "VK1DA/P", "CW SOTA VK1/AC-040")
one.spot("SM5ABC", 14062.0, "VK2IO/P", "CW SOTA VK2/HU-093")
one.spot("SM5ABC", 14285.0, "VK1MCW/P", "SOTA VK1/AC-008 SSB")
check(wait(lambda: to(D)), "a summit of the association is pushed")
time.sleep(0.5)
check([p[3]["aps"]["alert"]["body"] for p in to(D)] == ["SOTA VK1/AC-040. Australia"],
      "and only it: " + " | ".join(p[3]["aps"]["alert"]["body"] for p in to(D)))
countries = {"id": "k", "on": True, "what": "countries", "countries": ["VK"]}
check(ask("PUT", "/v1/device/" + dan, device(D, rules=[countries]), S1)[0] == 200, "a rule for a country")
had = len(to(D))
one.spot("VK2HBG", 7135.0, "VK2HBG/P", "VKFF-1945 SSB CQ CQ PARKS")
check(wait(lambda: len(to(D)) > had), "an activator in the country is pushed")
check(to(D)[-1][3]["aps"]["alert"]["body"] == "WWFF VKFF-1945. Australia",
      "with its park: " + to(D)[-1][3]["aps"]["alert"]["body"])
check(ask("DELETE", "/v1/device/" + dan, None, S1)[0] == 204, "off again")

check(ask("PUT", "/v1/device/" + cat, device(C, rules=[calls], quiet=day, zone="Europe/Helsinki"), S1)[0] == 200, "quiet hours are taken")
one.spot("SM5ABC", 7005.0, "VK9XY", "CW")
wait(lambda: len(to(A)) == 3)
minute = time.localtime().tm_hour * 60 + time.localtime().tm_min
if minute != 1439:
    check(not to(C), "in the quiet hours nothing is pushed")
    r = ask("GET", "/v1/device/%s/recent" % cat, None, S1)[1]["alerts"]
    check([a["call"] for a in r] == ["VK9XY"], "but the list has it")
ask("PUT", "/v1/device/" + cat, device(C, rules=[calls]), S1)
check(ask("POST", "/v1/device/%s/snooze" % cat, {"minutes": 30}, S1)[0] == 200, "a snooze is taken")
one.spot("SM5ABC", 10105.0, "VK9XY", "CW")
wait(lambda: len(to(A)) == 4)
check(not to(C), "and keeps quiet")
ask("POST", "/v1/device/%s/snooze" % cat, {"minutes": 0}, S1)

# All alerts muted in the app (roadmap 563 e): told with the wishes.
check(ask("PUT", "/v1/device/" + cat, device(C, rules=[calls], mutedUntil=int(time.time()) + 3), S1)[0] == 200, "a mute is taken")
one.spot("SM5ABC", 24905.0, "VK9XY", "CW")
wait(lambda: len(to(A)) == 5)
check(not to(C), "and keeps quiet")
time.sleep(3.2)
one.spot("SM5ABC", 24905.5, "VK9XY", "CW")
check(wait(lambda: len(to(C)) == 1), "over by itself: the station still there calls")
check(ask("POST", "/v1/device/%s/test" % cat, None, S1)[0] == 200 and wait(lambda: len(to(C)) == 2), "the test alert comes")
check(ask("POST", "/v1/device/%s/test" % cat, None, S1)[0] == 429, "a second one at once does not")

answers[C] = (410, {"reason": "Unregistered"})
one.spot("SM5ABC", 18075.0, "VK9XY", "CW")
wait(lambda: len(to(C)) == 3)
check(wait(lambda: ask("GET", "/v1/device/%s/recent" % cat, None, S1)[0] == 401), "an app that is gone is forgotten")
check(not os.path.exists(work + "/data/devices/%s.json" % cat), "its file too")

text = open(work + "/data/devices/%s.json" % ann).read()
check(S1 not in text and hashlib.sha256(S1.encode()).hexdigest() in text, "the secret is kept as a hash only")
check(oct(os.stat(work + "/data/devices/%s.json" % ann).st_mode)[-3:] == "600", "the file is ours only")

new = str(uuid.uuid4())
check(ask("PUT", "/v1/device/" + new, device(A, rules=[calls]), S2)[0] == 200
      and not os.path.exists(work + "/data/devices/%s.json" % ann), "installed again: one entry, not two")

# --- a restart, a dead line ---------------------------------------------------------
daemon.terminate()
daemon.wait(5)
one.heard = b""
start()
check(ask("GET", "/v1/device/%s/recent" % new, None, S2)[0] == 200, "devices are there after a restart")
check(wait(lambda: b"set/skimmer" in two.heard, 25), "a cluster gone silent: the next one")
n = len(to(A))
two.spot("SM5ABC", 14023.5, "3Y0J", "CW")
check(wait(lambda: len(to(A)) == n + 1), "and its spots alert")
status, health = ask("GET", "/v1/health")
check(status == 200 and health["ok"] and "Cluster" in health["hearing"], "health: " + json.dumps(health))

check(ask("DELETE", "/v1/device/" + new, None, S2)[0] == 204 and not os.path.exists(work + "/data/devices/%s.json" % new),
      "off removes everything")
check(ask("DELETE", "/v1/device/" + new, None, S2)[0] == 204, "off twice is off")

time.sleep(5.5)
rows = [l.split(",") for l in open(next(work + "/data/" + f for f in os.listdir(work + "/data") if f.startswith("figures-")))]
check(len(rows) > 2 and all(len(r) == len(rows[0]) for r in rows), "figures: %d rows of %d" % (len(rows) - 1, len(rows[0])))
total = lambda name: sum(int(r[rows[0].index(name)]) for r in rows[1:])
check(total("sent_apple") == len([p for p in pushes if p[0] == "apple"]) - 1
      and total("sent_google") == len(to(B)) and total("gone") == 1 and total("cluster_turns") >= 1,
      "they agree with what was sent: apple %d, google %d, gone %d" % (total("sent_apple"), total("sent_google"), total("gone")))

codes = [ask("GET", "/v1/health", headers={"CF-Connecting-IP": "192.0.2.7"})[0] for _ in range(125)]
check(codes[0] == 200 and codes[-1] == 429, "a caller in a hurry is slowed down")
check(ask("GET", "/v1/health", headers={"CF-Connecting-IP": "192.0.2.8"})[0] == 200, "the others are not")
check(ask("GET", "/v1/health", headers={"CF-Connecting-IP": "192.0.2.8", "X-Forwarded-Proto": "http"})[0] == 403, "plain http is turned away")
check(ask("GET", "/v1/health", headers={"CF-Connecting-IP": "192.0.2.8", "X-Forwarded-Proto": "https"})[0] == 200, "https is not")

daemon.terminate()
log = open(work + "/log.txt").read()
check(A not in log and B not in log and S1 not in log and "192.0.2" not in log, "no push address, secret or caller in the log")
shutil.rmtree(work, ignore_errors=True)
print("%d checks, %d failed" % (checks, failed))
if failed:
    print(log[-3000:])
sys.exit(1 if failed else 0)
