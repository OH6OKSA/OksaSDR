#!/usr/bin/env python3
"""No device list leaves a platform out (the user, 2026-12-26: "varmista, että
meillä on kaikki alustat aina varmasti kaikkialla").

    mobile/tools/platforms-check.py [FILE...] [--text "..."]   (- reads stdin)

OksaSDR runs on an iPhone, iPad, Mac (Apple silicon), Android, Windows and
Linux. A sentence, a list item or a table row that names at least three of them
is taken for a device list and must name all six, or it is shown and the exit
status is 1. Two shorter lists are whole as they are: iPhone, iPad and Mac (what
the App Store and TestFlight carry) and Android, Windows and Linux (what the
GitHub releases carry). With no arguments the public texts of this repository
are read.
A list that is meant to be shorter (what differs on a phone, a release's own
files) carries the comment <!-- platforms: some --> on its line or the line
above, or stands in EXPECTED below with its reason.
"""
import argparse
import html
import re
import subprocess
import sys

NAMES = {
    "iPhone": r"\biphones?(?:lla|lle|ssa|en|n)?\b",
    "iPad": r"\bipad(?:s|it|illa|ille|issa|in|ille)?\b",
    "Mac": r"\bmacs?(?:issa|illa|ille|in|iin)?\b|\bmacos\b|\bmacbook",
    "Android": r"\bandroid(?:s|issa|ille|illa|in|iin)?\b",
    "Windows": r"\bwindows(?:issa|ille|illa|in|iin)?\b",
    "Linux": r"\blinux(?:issa|ille|illa|in|iin)?\b",
}
APPLE = {"iPhone", "iPad", "Mac"}
WHOLE = [APPLE, set(NAMES) - APPLE]
PUBLIC = ["README.md", "docs/mobile/TESTING.md", "mobile/PRIVACY.md", "mobile/TESTFLIGHT_WHATS_NEW.txt",
          "mobile/appstore", "mobile/play", "mobile/android/release.env"]
# Part of a line -> why it names only some.
EXPECTED = {
    "**Own layouts** (iPad, Mac, Android tablet, Linux, Windows": "not on a phone",
    "For the desktop application (Linux, macOS, Windows)": "the upstream program",
    "The iPhone, iPad mini and passband screenshots": "how the pictures are taken",
    "(paired there on an iPhone or iPad, found by the app's own search on Android)": "Bluetooth pairing",
    "ADIF file in Files (iPhone, iPad) or Documents (Android,": "where a file lies",
    "in the app's folder in Files on iPhone and iPad": "where a file lies",
    "**Speech recognition**, only while you use the voice button": "what each system does",
    "TestFlight builds for iPad and iPhone": "history",
    "The app now runs on iPhone, iPad, Mac and Android, more than 60 people": "history, 26 October",
    "Sovellus toimii nyt iPhonella, iPadilla, Macilla ja Androidilla, testaajia on yli 60": "history, 26 October",
}


def units(text):
    """(line number, text) of each paragraph, list item and table row."""
    out, start, held = [], 0, []
    def flush():
        if held:
            out.append((start, " ".join(held)))
            held.clear()
    for n, line in enumerate(text.split("\n"), 1):
        s = line.strip()
        if not s or s.startswith(("|", "#", "- ", "* ", ">")) or re.match(r"\d+\. ", s):
            flush()
        if s:
            if not held:
                start = n
            held.append(s)
        if s.startswith("|"):
            flush()
    flush()
    return out


def missing(text):
    found = []
    for n, unit in units(text):
        if "platforms: some" in unit:
            continue
        plain = html.unescape(re.sub(r"<[^>]+>", " ", re.sub(r"\]\([^)]*\)", "]", unit)))
        for sentence in re.split(r"(?<=[.!?:])\s+(?=[A-ZÅÄÖ*])", plain):
            named = [k for k, r in NAMES.items() if re.search(r, sentence, re.I)]
            if 3 <= len(named) < len(NAMES) and set(named) not in WHOLE and not any(e in sentence for e in EXPECTED):
                found.append((n, [k for k in NAMES if k not in named], sentence.strip()))
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*")
    ap.add_argument("--text")
    a = ap.parse_args()
    texts = [("text", a.text)] if a.text else []
    names = a.files
    if not names and not a.text:
        names = subprocess.run(["git", "ls-files", *PUBLIC], capture_output=True, text=True, check=True).stdout.split("\n")
    for f in names:
        if f == "-":
            texts.append(("stdin", sys.stdin.read()))
        elif f.endswith((".md", ".txt", ".html", ".env", ".json", ".srt")):
            texts.append((f, open(f, encoding="utf-8").read()))
    bad = 0
    for name, text in texts:
        for n, lack, sentence in missing(text):
            bad += 1
            print(f"{name}:{n}: no {', '.join(lack)}: {sentence[:220]}")
    print("platforms-check:", f"{bad} device list(s) leave a platform out" if bad else "every device list is whole")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
