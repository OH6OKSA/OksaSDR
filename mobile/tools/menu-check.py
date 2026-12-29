#!/usr/bin/env python3
"""Does a tap beside a menu close it, and tune nothing? Roadmap 593.

    mobile/tools/menu-check.py [APP] [-v]

Builds 279 and 280 went out with menus that a tap beside them did not close:
the new explanation layer over the page took part in the press, so the menu
stayed open and the tap reached the waterfall, which tuned the radio (the
user, on a foldable, 2026-12-29). No check pressed beside a menu.

This opens the main page's menus and choosers one by one on the built-in demo
radio, on a tablet, a foldable and a phone, taps beside each with the mouse
and with a finger, and reads which are still open and the frequency. Exit 1
when a menu stays open or the frequency changes.
"""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SIZES = {"tablet": "1366x1024", "foldable": "751x698", "phone": "440x956", "phone on its side": "956x440"}
# How each is opened: a test plan's step.
# #1: one of a name's popups (the page has a chooser more than once).
MENUS = ["tapname topMore"] + [f"popup {name}#1" for name in (
    "modeChooser", "agcChooser", "filterChooser", "stepChooser", "rxAntennaChooser", "txAntennaChooser",
    "volumePopup", "bandChooser", "rfGainChooser", "voxPanel")]
# A tap lands beside a menu in at least one of these; the page's own taps
# there tune (the display's), so one that goes through shows.
BESIDE = ["0.08,0.72", "0.90,0.72"]


def run(app, size, how):
    """One app run; the lines popupsopen wrote, by mark."""
    steps = ["wait 6000", "settle 120", "popupsopen start"]
    for i, menu in enumerate(MENUS):
        for n, at in enumerate(BESIDE):
            steps += [menu, "wait 300", f"popupsopen {i}:open{n}", f"tap {at}{how}", "wait 250",
                      f"popupsopen {i}:{n}", "close"]
    with tempfile.TemporaryDirectory(prefix="menus-") as home:
        plan = Path(home, "plan")
        plan.write_text("\n".join(steps) + "\n", encoding="utf-8")
        env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home + "/.config", XDG_DATA_HOME=home + "/.local/share",
                   QT_QPA_PLATFORM="offscreen")
        out = subprocess.run(["dbus-run-session", "--", "timeout", "100", app, "--size", size, "--font-px", "17", "--demo",
                              "--shot-plan", str(plan), "--shot-dir", home], env=env, capture_output=True, text=True,
                             errors="replace")
    found = {}
    for m in re.finditer(r"shot-plan: popups open (\S+) \| ?(.*?) ?\| ([\d.]+)", out.stdout + out.stderr):
        found[m[1]] = ([p for p in m[2].split(",") if p and not p.endswith("~")], m[3])
    return found


def main():
    args = [a for a in sys.argv[1:] if a != "-v"]
    app = args[0] if args else str(ROOT / "build-mobile/mobile/OksaSDR")
    if not os.access(app, os.X_OK):
        sys.exit(f"menu-check: no app at {app}")
    jobs = [(name, size, how) for name, size in SIZES.items() for how in ("", ",finger")]
    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(lambda j: run(app, j[1], j[2]), jobs))
    bad, tried, absent = [], 0, set()
    for (name, _, how), found in zip(jobs, results):
        where = f"{name}, {'a finger' if how else 'the mouse'}"
        if "start" not in found:
            bad.append(f"{where}: the app did not run")
            continue
        for i, menu in enumerate(MENUS):
            what = menu.split(" ", 1)[1]
            closed, tuned = [], ""
            for n in range(len(BESIDE)):
                was, before = found.get(f"{i}:open{n}", ([], ""))
                now, after = found.get(f"{i}:{n}", (["?"], ""))
                # Not open (this page has none): the tap was the page's own.
                if not was:
                    continue
                closed.append(not now)
                if after != before:
                    tuned = f"{before} -> {after}"
            if not closed:
                absent.add(f"{what} ({name})")
                continue
            tried += 1
            if not any(closed):
                bad.append(f"{where}: {what} stays open after a tap beside it")
            if tuned:
                bad.append(f"{where}: a tap beside {what} tuned {tuned} MHz")
    if "-v" in sys.argv and absent:
        print("not on the page:", ", ".join(sorted(absent)))
    print(f"menu-check: {tried} menus tried, {len(bad)} faults")
    for line in bad:
        print("  " + line)
    return 1 if bad or not tried else 0


if __name__ == "__main__":
    sys.exit(main())
