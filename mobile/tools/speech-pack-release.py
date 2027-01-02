#!/usr/bin/env python3
"""speech-pack-release.py FOLDER            checks FOLDER and tells what would be sent; sends nothing
speech-pack-release.py FOLDER --upload   makes the GitHub release the app downloads its languages from
speech-pack-release.py --check           asks the released address for every file, as the app does

The language files of the live translation (roadmap 585) as files of a GitHub
release of our own. FOLDER has every file of mobile/src/SpeechPackList.inc as
NAME.gz (speech-pack-mock.py FOLDER --fetch all fills it from their makers).
The repository and the tag are the address in mobile/CMakeLists.txt
(OKSASDR_SPEECH_ADDRESS). With them go the licence texts and SOURCES.txt:
where each file came from, its size and checksum.

- The release is published before a build that points to it goes out.
- It is never the repository's "Latest": the app's check for a newer version
  and the download links read that one.
- A released file never changes: versions already out ask for it and check it.
  New models get a new tag (speech-2) in CMakeLists.txt; the old release stays.
- --upload goes on where an earlier one was cut off, and the release stays a
  draft, seen by nobody else, until every file in it has the right checksum.
"""
import concurrent.futures, gzip, hashlib, json, os, re, shutil, subprocess, sys, tempfile, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TITLE = "Languages for OksaSDR's live translation"
NOTES = """These are the language files of OksaSDR's live translation: received speech in another language as English text.

**There is nothing to download here by hand.** The app fetches a language itself: Radio Setup › Audio › Live translation › Languages. It works without the internet after that.

- Speech recognition: TinyASR, Apache License 2.0
- Translation into English: Firefox translation models by Mozilla, Mozilla Public License 2.0
- Telling speech from noise: Silero VAD, MIT License

The files are as their makers published them. SOURCES.txt tells where each one came from, with its size and checksum.
"""
SILERO = """MIT License

Copyright (c) 2020-present Silero Team

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
"""
# what, whose files (the start of their names), the licence, its text here
PARTS = [
    ("Speech recognition: TinyASR by Telegram Messenger, https://huggingface.co/TelegramMessenger/TinyASR\n"
     "Trained mostly on YODAS v3 (ESPnet), Creative Commons speech: https://huggingface.co/datasets/espnet/yodas3",
     "asr-", "LICENSE-TinyASR.txt", "Apache License 2.0", "third_party/speech/tinyasr/LICENSE"),
    ("Translation into English: the Firefox translation models by Mozilla, https://github.com/mozilla/translations",
     "mt-", "LICENSE-Firefox-translation-models.txt", "Mozilla Public License 2.0", "third_party/speech/fxtranslate/LICENSE"),
    ("Telling speech from noise: Silero VAD by the Silero Team, https://github.com/snakers4/silero-vad",
     "vad", "LICENSE-Silero-VAD.txt", "MIT License", None),
]


def fail(why):
    sys.exit("speech-pack-release: " + why)


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while d := f.read(1 << 20):
            h.update(d)
    return h.hexdigest()


def gh(*a, ok=True):
    r = subprocess.run(["gh", *a], capture_output=True, text=True)
    if r.returncode and ok:
        fail(f"gh {' '.join(a[:3])}: {r.stderr.strip()}")
    return r.stdout if r.returncode == 0 else None


def check():
    def one(f):
        url = f"{ADDRESS}/{f[1]}.gz"
        try:
            with urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=30) as r:
                n = int(r.headers.get("Content-Length") or -1)
            return None if n == int(f[2]) else f"{f[1]}.gz: {n} bytes, not {f[2]}"
        except OSError as e:
            return f"{f[1]}.gz: {e}"
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        bad = [b for b in pool.map(one, FILES) if b]
    if bad:
        fail(f"{len(bad)} of {len(FILES)} files are not as they should be at {ADDRESS}:\n  " + "\n  ".join(bad[:10]))
    print(f"all {len(FILES)} files are at {ADDRESS}")


def release(folder, upload):
    send = {}   # name there: path here
    for url, name, packed, psha, size, usha in FILES:
        p = os.path.join(folder, name + ".gz")
        if not os.path.isfile(p):
            fail(f"{p} is missing (speech-pack-mock.py {folder} --fetch all)")
        if os.path.getsize(p) != int(packed) or sha(p) != psha:
            fail(f"{p} is not the file of the list")
        h, n = hashlib.sha256(), 0
        with gzip.open(p) as f:
            while d := f.read(1 << 20):
                h.update(d)
                n += len(d)
        if n != int(size) or h.hexdigest() != usha:
            fail(f"{p}: its contents are not those of the list")
        send[name + ".gz"] = p
    with tempfile.TemporaryDirectory() as tmp:
        text = [TITLE, "", "The files are as their makers published them, under names of ours.", ""]
        for what, start, licence, short, path in PARTS:
            mine = [f for f in FILES if f[1].startswith(start)]
            text += [what, f"{short}: {licence}", ""]
            for url, name, packed, psha, *_ in mine:
                text += [f"{name}.gz  {packed} bytes", f"  {url}", f"  SHA-256 {psha}"]
            text.append("")
            send[licence] = os.path.join(tmp, licence)
            if path:
                shutil.copyfile(os.path.join(ROOT, path), send[licence])
            else:
                with open(send[licence], "w", encoding="utf-8") as f:
                    f.write(SILERO)
        send["SOURCES.txt"] = os.path.join(tmp, "SOURCES.txt")
        with open(send["SOURCES.txt"], "w", encoding="utf-8") as f:
            f.write("\n".join(text))
        total = sum(os.path.getsize(p) for p in send.values())
        print(f"{REPO}, release {TAG}: {len(FILES)} language files, {len(PARTS)} licences and SOURCES.txt, {total / 1e6:.0f} MB in all")
        if not upload:
            print("Nothing was sent. --upload sends them.")
            return

        want = {n: (os.path.getsize(p), "sha256:" + sha(p)) for n, p in send.items()}

        def there():
            d = json.loads(gh("release", "view", TAG, "--repo", REPO, "--json", "isDraft,assets"))
            return d["isDraft"], {a["name"]: (a["size"], a.get("digest")) for a in d["assets"]}
        if gh("release", "view", TAG, "--repo", REPO, ok=False) is None:
            gh("release", "create", TAG, "--repo", REPO, "--draft", "--prerelease", "--latest=false",
               "--title", TITLE, "--notes", NOTES)
        draft, have = there()
        if not draft:
            fail(f"{TAG} is published already; a released file never changes (new models: a new tag in mobile/CMakeLists.txt)")
        for n, p in send.items():
            if have.get(n) != want[n]:
                print("sending", n, flush=True)
                gh("release", "upload", TAG, p, "--repo", REPO, "--clobber")
        draft, have = there()
        if have != want:
            fail("the draft does not have the right files, and stays a draft: " + ", ".join(sorted(n for n in {*have, *want} if have.get(n) != want.get(n)))[:300])
        gh("release", "edit", TAG, "--repo", REPO, "--draft=false", "--prerelease", "--latest=false")
        print("published")


FILES = re.findall(r'// (https://\S+)\n\s*\{"([\w.\-]+)",\s*(\d+), "(\w{64})",\s*(\d+), "(\w{64})"\}', read("mobile/src/SpeechPackList.inc"))
ADDRESS = re.search(r'set\(OKSASDR_SPEECH_ADDRESS "([^"]+)"', read("mobile/CMakeLists.txt"))[1]
where = re.fullmatch(r"https://github\.com/([\w-]+/[\w.-]+)/releases/download/([\w.-]+)", ADDRESS)
if not where or not FILES:
    fail("no address of a GitHub release in mobile/CMakeLists.txt, or no files in the list")
REPO, TAG = where.groups()
args = sys.argv[1:]
if args == ["--check"]:
    check()
elif args and not args[0].startswith("-") and args[1:] in ([], ["--upload"]):
    release(args[0], args[1:] == ["--upload"])
    if args[1:]:
        check()
else:
    sys.exit(__doc__)
