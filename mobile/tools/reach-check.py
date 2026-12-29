#!/usr/bin/env python3
"""Is every control there in every form of the panel? Roadmap 593.

    mobile/tools/reach-check.py [APP] [-v]

Build 279 went out with the new ? button in the drawer and the loose panel
but not in the Controls pinned at the side: the pinned panel builds its rows
of its own, and no check compared the two (the user, 2026-12-29: "Miksi sitä
ei ollut tarkistuksessa, koska kaikkihan pitäisi olla????").

This opens every Controls tab in each form the panel has (pinned at the
side, the drawer, the loose panel, a phone upright, on its side and the
smallest) and every Setup tab on a tablet and a phone, on the built-in demo
radio, and compares what is on screen. A control that one form has and
another has not is an error, unless MEANT says why. Exit 1 when there is one.
"""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TABS = ["DSP", "Audio", "TX", "eSSB", "CW", "View", "Spots", "Prof", "Mem", "Log", "FTx", "FreeDV", "Digi"]
SETUP = 15
# Differences that are meant: a control's name or word, and why.
MEANT = {
    "pinControls": "moves the panel itself",
    "detachControls": "moves the panel itself",
    "closeControlsTop": "the pinned panel is closed with Hide controls",
    "closeControlsGrid": "the same",
    "fullControls": "the drawer's own height, on a phone upright",
    "windowControls": "the loose panel into a window of its own",
    "dockControls": "the loose panel back to the side",
    "closeFloat": "closes the loose panel",
    "closeControls": "closes a phone's drawer",
    "drawerPtt": "the PTT a phone's drawer would cover",
    "sidePtt": "the same beside a tablet's drawer",
    "digiMore": "opens the rest of FTx where the panel is low",
}
# Not on a phone: own layouts and the mouse wheel's direction; only on a
# phone: the PTT's place (565).
NOT_PHONE = re.compile(r"layout[A-Z]\w*$|wheel(Normal|Reversed)$")
ONLY_PHONE = re.compile(r"pttPlace_\w+$")


# --real: the same in the Real 3D skin.
REAL = "--real" in sys.argv


def run(app, name, size, steps):
    """One app run; the steps' controls by mark: {mark: {name or word}}."""
    with tempfile.TemporaryDirectory(prefix="reach-") as home:
        plan = Path(home, "plan")
        # "base": the page behind the panel, left out of the comparison.
        # A new home is a new user: without hintsseen the first hints open over
        # the panel some seconds after the connect and take the taps
        # (2026-12-29: false faults on the Audio and FreeDV tabs).
        plan.write_text("hintsseen\nwait 9000\n" + ("look real\n" if REAL else "") + "controls hidden\nwhatall base\n" + "\n".join(steps) + "\n", encoding="utf-8")
        env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home + "/.config", XDG_DATA_HOME=home + "/.local/share",
                   QT_QPA_PLATFORM="offscreen",
                   # No session bus: a keyring started by dbus-run-session
                   # stays behind with our pipe open, and the check waits for
                   # ever (KDE's ksecretd; TnxQSO, GitHub #48). And a test
                   # must not reach the real keyring either.
                   DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus")
        out = subprocess.run(["timeout", "170", app, "--size", size, "--font-px", "17", "--demo",
                              "--shot-plan", str(plan), "--shot-dir", home], env=env, capture_output=True, text=True,
                             errors="replace")
        log = out.stdout + out.stderr
    if out.returncode:
        sys.exit(f"reach-check: {name} ended with {out.returncode}: "
                 + " / ".join(l for l in log.splitlines() if "no visible" in l or "Error" in l)[:400])
    seen = {}
    for mark, obj, word in re.findall(r"shot-plan: what (\S+) \| (.*?) \| (.*?) \| ", log):
        key = obj or word
        # What a control reads now is not its name: values and frequencies.
        if key and not re.fullmatch(r"[\d.,:+\-−– %°a-zA-Z]*\d[\d.,:+\-−– %°a-zA-Z]*", key) or obj:
            seen.setdefault(mark, set()).add(key)
    return seen


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    app = args[0] if args else str(ROOT / "build-mobile/mobile/OksaSDR")
    tabs = range(len(TABS))
    drawer = [x for i in tabs for x in (f"drawer {i}", f"whatall c{i}")]
    phone = [x for i, t in enumerate(TABS) for x in [f"drawer {i}", f"whatall c{i}"]
             + (["tapname digiMore", "wait 700", f"whatall c{i}"] if t == "FTx" else [])]
    pinned = ["controls visible"] + [x for i in tabs for x in (f"pin {i}", f"whatall c{i}")]
    setup = [x for i in range(SETUP) for x in (f"click setupTab{i}", "wait 700", f"whatall s{i}")]
    loose = ["drawer 0", "tapname detachControls", "wait 900"] + [
        x for i, t in enumerate(TABS) for x in (f"taptext {t}", "wait 700", f"whatall c{i}")]
    forms = {
        "pinned (tablet)": ("1366x1024", pinned),
        "drawer (tablet)": ("1366x1024", drawer),
        "loose (tablet)": ("1366x1024", loose),
        "phone upright": ("440x956", phone),
        "phone on its side": ("956x440", phone),
        "smallest phone": ("320x568", phone),
        "Setup (tablet)": ("1366x1024", ["popup radioSetup"] + setup),
        "Setup (phone)": ("440x956", ["popup radioSetup"] + setup),
    }
    with ThreadPoolExecutor(4) as pool:
        jobs = {n: pool.submit(run, app, n, *v) for n, v in forms.items()}
        seen = {n: j.result() for n, j in jobs.items()}
    behind = set().union(*(s.get("base", set()) for s in seen.values()))
    bad = 0
    for kind, count, title in (("c", len(TABS), lambda i: TABS[i]), ("s", SETUP, lambda i: f"Setup tab {i}")):
        for i in range(count):
            mark = f"{kind}{i}"
            here = {n: s[mark] - behind for n, s in seen.items() if mark in s}
            if len(here) < (6 if kind == "c" else 2):
                sys.exit(f"reach-check: {title(i)} was not seen in every form: {', '.join(here)}")
            for key in sorted(set().union(*here.values())):
                without = [n for n, s in here.items() if key not in s 
                           and not (NOT_PHONE if "phone" in n else ONLY_PHONE).match(key)]
                if without and key not in MEANT:
                    bad += 1
                    print(f"{title(i)}: “{key}” is missing in: {', '.join(without)}")
            if "-v" in sys.argv:
                print(title(i), {n: len(s) for n, s in here.items()})
    print(f"reach-check: {len(TABS)} Controls tabs in 6 forms, {SETUP} Setup tabs in 2, {bad} missing")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
