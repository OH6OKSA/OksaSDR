#!/usr/bin/env python3
"""roadmap-check.py: is every numbered item of mobile/ROADMAP.md shown in its true state?

The state of an item stands at its beginning, before **In short:**, as (*in build N*), (*done ...*),
(*closed: why*) with the title struck through, (*in progress: ...*) or (*waits for: ...*). A decision written
only at the end of a long item leaves it looking undone (found by the developer, 2026-12-27: 44 items).
This fails when:
  1. the release notes name an item that is not marked as built (whole or in part);
  2. a commit "mobile: NNN: ..." changed the app before the released build and the item has no mark;
  3. an item without a mark says in its text that it was decided, solved, closed or done;
  4. a built or closed item still asks the developer for something;
  5. an item stands outside the numbered list or does not begin with its area;
  6. an open item asks the developer for something that is not ready ("when the pictures are drawn");
  7. the "Next: build N" line is missing, not newer than the released build, or names an item already out.
docs-check.py runs it, so the pre-push hook does too.  A sentence that only looks like a decision gets
<!-- state: open --> at the item's end.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SAID = re.compile(r"(\*Decided[: ]|\bDecided:|\*Solved|\bSolved \(|\*Closed|\*Status:\* (done|closed|released)|"
                  r"\bNot planned for now\b|\bKept as (it is|they are)\b|\bAlready in the app\b)")
CODE = re.compile(r"^(mobile/(qml|src|ios|android/(src|AndroidManifest))|src/)")


def main():
    text = (ROOT / "mobile/ROADMAP.md").read_text(encoding="utf-8")
    notes = (ROOT / "mobile/android/RELEASE_NOTES.md").read_text(encoding="utf-8")
    tag = re.search(r"^TAG=\"?android-beta-(\d+)", (ROOT / "mobile/android/release.env").read_text(), re.M)
    released = int(tag.group(1)) if tag else 0
    body = text.split("## Open items, numbered", 1)[1].split("\n## ", 1)[0]
    errors, items = [], {}
    for line in body.split("\n"):
        m = re.match(r"^(\d+)\. (~~)?", line)
        if not m:
            continue
        head = line.split("**In short:**", 1)[0]
        marks = re.findall(r"\(\*(.*?)\*", head)
        built = any(re.match(r"(in build|in Android|in Linux|in iOS|in beta|verified|done\b)", x) for x in marks)
        part = any("build " in x for x in marks)
        rest = any(re.match(r"(in progress|waits for)", x) for x in marks)
        items[int(m.group(1))] = dict(line=line, closed=bool(m.group(2)), built=built, part=part, rest=rest)

    # "From you" is what the developer can decide now; work that is not done yet is not theirs.
    for n, i in items.items():
        ask = re.search(r"\*\*From you:\*\*\s*(.*?)(?:\s\*\*Details:\*\*|$)", i["line"])
        if (ask and not i["closed"] and not re.match(r"(nothing|none|—|-|no decision)", ask.group(1), re.I)
                and re.search(r"\b(when|once|after|until)\b", ask.group(1), re.I)):
            errors.append(f"{n} asks the developer for something that is not ready yet: {ask.group(1)[:60]}")

    # An item outside the list, or without its area first, is left out of the roadmap page.
    listed = [line for line in body.split("\n") if re.match(r"^\d+\. ", line)]
    for line in text.split("\n"):
        if re.match(r"^\d{3}\. ", line) and line not in listed:
            errors.append(f"{line[:60]} ... stands outside the list")
    for line in listed:
        if not re.match(r"^\d+\. (~~)?\*\*[^*]+?:?\*\*", line) or re.match(r"^\d+\. \(\*", line):
            errors.append(f"{line[:60]} ... does not begin with its area")

    def marked(i):
        return i["closed"] or i["built"] or i["part"] or i["rest"]

    nxt = re.search(r"^\*\*Next: build (\d+)", text, re.M)
    planned = set()
    if not nxt:
        errors.append('no "**Next: build N" line')
    else:
        para = text[nxt.start():].split("\n\n", 1)[0]
        planned = {int(x) for x in re.findall(r"\*\*(\d{1,4})\*\*", para)}
        if int(nxt.group(1)) <= released:
            errors.append(f'"Next: build {nxt.group(1)}", but {released} is released')
        for n in sorted(planned):
            if n in items and (items[n]["closed"] or items[n]["built"]):
                errors.append(f"{n} is on the Next line and already marked built or closed")

    named = {int(n) for run in re.findall(r"\(roadmaps? ([0-9][0-9, and]*)", notes) for n in re.findall(r"\d+", run)}
    for n in sorted(named):
        if n in items and not marked(items[n]):
            errors.append(f"{n} is in the release notes, but not marked as built")

    at = f"android-beta-{released}"
    if subprocess.run(["git", "rev-parse", "-q", "--verify", at], cwd=ROOT, capture_output=True).returncode:
        at = "HEAD"     # the release is being pushed: its tag comes after
    log = subprocess.run(["git", "log", "--no-merges", "--format=@@%s", "--name-only", at, "-400"],
                         cwd=ROOT, capture_output=True, text=True).stdout
    for block in log.split("@@")[1:]:
        subject, *files = block.strip().split("\n")
        m = re.match(r"mobile: (?:roadmap )?(\d{1,3})(?:, (\d{1,3}))?: ", subject)
        if not m or not any(CODE.match(f) for f in files):
            continue
        for n in filter(None, m.groups()):
            n = int(n)
            if n in items and not marked(items[n]) and n not in planned:
                errors.append(f"{n} has code in the released build ({subject[:60]}), but no mark")

    for n, i in sorted(items.items()):
        line = i["line"]
        if "<!-- state: open -->" in line:
            continue
        said = SAID.search(line)
        if said and not marked(i) and n not in planned:
            errors.append(f"{n} says \"{said.group(0).strip()}\" in its text, but its beginning shows it as open")
        ask = re.search(r"\*\*From you:\*\*\s*(\S+)", line)
        if ask and (i["closed"] or i["built"]) and not re.match(r"(nothing|none|no\b|—|-)", ask.group(1), re.I):
            errors.append(f"{n} is built or closed and still asks: {line[ask.start(1):ask.start(1) + 60]}")

    for e in dict.fromkeys(errors):
        print(f"roadmap: {e}")
    print(f"roadmap-check: {len(items)} items, released build {released}, {len(dict.fromkeys(errors))} to correct")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
