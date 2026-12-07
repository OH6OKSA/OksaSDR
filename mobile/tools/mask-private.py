#!/usr/bin/env python3
"""mask-private.py FILE...: private text out of a published picture.

The radio's nickname, this computer's name, the logbook server, the QRZ.com
subscription date and home paths must never be in a public picture (the
manual's, the README's). Renders show them wherever the app does (Radio
Setup › Radio, Setup › Logging, the Network panel), and masking them by hand
after each render once let some through. This reads each picture's words
with tesseract and paints over every one that matches, with the colour
around it: a matched word alone, or from "Subscription" to the end of its
line. It prints what it masked; with --check it only reports (exit 1 when
something matches), as the last look before a commit.
"""
import os
import re
import subprocess
import sys
import tempfile

# Words never to publish. Matched on each word tesseract reads, case aside.
WORDS = re.compile(r"konnev|omarchy|loki\.|ome/niko|/home/|tower\.local", re.I)
# A line from this word to its end (the date after it is the private part).
# Only "Subscription: <date>" (the sign-in's own line), not the word in the
# explanation under it.
LINE_FROM = re.compile(r"^subscri\w*:", re.I)


SCALE = 3


def words(path):
    # Read from a copy three times the size: small grey text (a log file's
    # path under a button) is lost at the picture's own size.
    with tempfile.TemporaryDirectory() as tmp:
        big = os.path.join(tmp, "big.png")
        subprocess.run(["magick", path, "-resize", f"{SCALE * 100}%", big], check=True)
        out = subprocess.run(["tesseract", big, "-", "tsv"], capture_output=True, text=True, check=True).stdout
    rows = []
    for line in out.splitlines()[1:]:
        f = line.split("\t")
        if len(f) < 12 or not f[11].strip():
            continue
        rows.append({"line": (f[2], f[3], f[4]), "x": int(f[6]) // SCALE, "y": int(f[7]) // SCALE,
                     "w": -(-int(f[8]) // SCALE), "h": -(-int(f[9]) // SCALE), "text": f[11]})
    return rows


def boxes(rows):
    found = []
    for i, r in enumerate(rows):
        if WORDS.search(r["text"]):
            found.append((r["x"], r["y"], r["w"], r["h"], r["text"]))
        elif LINE_FROM.search(r["text"]):
            # The words after it on its line, by their height: the line
            # under it stays readable.
            rest = [q for q in rows[i:] if q["line"] == r["line"] and abs(q["y"] - r["y"]) < r["h"]]
            x0 = r["x"]
            x1 = max(q["x"] + q["w"] for q in rest)
            found.append((x0, r["y"], x1 - x0, r["h"], " ".join(q["text"] for q in rest)))
    return found


def ground(path, x, y, w, h):
    # The colour just left of the box (the text's own background).
    px = max(0, x - 3)
    out = subprocess.run(["magick", path, "-format", f"%[pixel:p{{{px},{y + h // 2}}}]", "info:"],
                         capture_output=True, text=True, check=True).stdout.strip()
    return out or "black"


def main(argv):
    check = "--check" in argv
    files = [a for a in argv if a != "--check"]
    hits = 0
    for path in files:
        for (x, y, w, h, text) in boxes(words(path)):
            hits += 1
            if check:
                print(f"{path}: private text: {text!r} at {x},{y}")
                continue
            pad = 2
            colour = ground(path, x, y, w, h)
            subprocess.run(["magick", path, "-fill", colour, "-draw",
                            f"rectangle {x - pad},{y - pad} {x + w + pad},{y + h + pad}", path], check=True)
            print(f"{path}: masked {text!r}")
    return 1 if (check and hits) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
