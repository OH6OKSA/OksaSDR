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

The same layer also counted as an open panel all the time (TnxQSO, issue 44):
with Controls open the page had no keyboard, so Space PTT and the arrows did
nothing, and the hints after the first connect never came. So this also reads
who has the keyboard with Controls and Setup opened, used and closed, and
starts once as a new user.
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
# The panels at the side of a wide page; on a phone they fill it.
PANELS = {"tablet": ["popup radioSetup", "popup controlsDrawer"]}
# Who has the keyboard: the page, except in a text field.
KEYBOARD = ["hintsseen", "wait 5000", "settle 150", "focus", "drawer Audio", "wait 700", "focus", "drawer TX", "wait 700",
            "tap 0.93,0.667", "wait 700", "focus", "close", "wait 900", "focus", "popup radioSetup", "wait 700",
            "click setupTab11", "wait 500", "close", "wait 900", "focus",
            # A notice ("The last slice cannot be closed.") over the display
            # as Controls opens: the panel itself kept the keyboard then
            # (1.1 (279) to (282), found 2027-01-02).
            "closeslice A", "wait 600", "drawer TX", "wait 1500", "focus"]
WHERE = ["at the start", "Controls open", "after a slider in Controls", "Controls closed", "Setup closed",
         "Controls opened under a notice"]
# A tap lands beside a menu in at least one of these; the page's own taps
# there tune (the display's), so one that goes through shows.
BESIDE = ["0.08,0.72", "0.90,0.72"]


# --real: the same in the Real 3D skin.
REAL = "--real" in sys.argv


def play(app, size, steps, new=False):
    """What one run of the app on the demo radio wrote."""
    with tempfile.TemporaryDirectory(prefix="menus-") as home:
        plan = Path(home, "plan")
        plan.write_text("\n".join((["look real"] if REAL else []) + steps) + "\n", encoding="utf-8")
        env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home + "/.config", XDG_DATA_HOME=home + "/.local/share",
                   QT_QPA_PLATFORM="offscreen",
                   # No session bus: a keyring started by dbus-run-session
                   # stays behind with our pipe open, and the check waits for
                   # ever (KDE's ksecretd; TnxQSO, GitHub #48). And a test
                   # must not reach the real keyring either.
                   DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus")
        out = subprocess.run(["timeout", "240", app, "--size", size, "--font-px", "17", "--demo",
                              "--shot-plan", str(plan), "--shot-dir", home], env=env, capture_output=True, text=True,
                             errors="replace")
    return out.stdout + out.stderr


def run(app, size, how, menus):
    """One run of the menus; the lines popupsopen wrote, by mark."""
    steps = ["hintsseen", "wait 6000", "settle 120", "popupsopen start"]
    for i, menu in enumerate(menus):
        # A panel slides in and out.
        slow = i >= len(MENUS)
        for n, at in enumerate(["0.10,0.50"] if slow else BESIDE):
            steps += [menu, f"wait {900 if slow else 300}", f"popupsopen {i}:open{n}", f"tap {at}{how}", f"wait {900 if slow else 250}",
                      f"popupsopen {i}:{n}", "close"]
    found = {}
    for m in re.finditer(r"shot-plan: popups open (\S+) \| ?(.*?) ?\| ([\d.]+)", play(app, size, steps)):
        found[m[1]] = ([p for p in m[2].split(",") if p and not p.endswith("~")], m[3])
    return found


def keyboard(app, name, size):
    """The faults of the page's keyboard on one screen."""
    has = re.findall(r"shot-plan: focus keyboardOnPage (\w+)", play(app, size, KEYBOARD))
    if len(has) != len(WHERE):
        return [f"{name}: the keyboard was read {len(has)} times of {len(WHERE)}"]
    return [f"{name}: the page has no keyboard, {w} (Space PTT, the arrows)" for h, w in zip(has, WHERE) if h != "true"]


def hints(app):
    """A new user gets the hints about 9 s after the connect."""
    # A new home folder has not seen them. Looked at every 2 s: one look at
    # 23 s missed them now and then on a busy computer.
    out = play(app, SIZES["tablet"], ["wait 8000"] + ["wait 2000", "focus"] * 15)
    return [] if "(hintsDialog)" in out else ["the hints after the first connect do not come"]


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    app = args[0] if args else str(ROOT / "build-mobile/mobile/OksaSDR")
    if not os.access(app, os.X_OK):
        sys.exit(f"menu-check: no app at {app}")
    jobs = [(name, size, how) for name, size in SIZES.items() for how in ("", ",finger")]
    with ThreadPoolExecutor(min(13, os.cpu_count() or 4)) as pool:
        menus = [pool.submit(run, app, size, how, MENUS + PANELS.get(name, [])) for name, size, how in jobs]
        keys = [pool.submit(keyboard, app, name, size) for name, size in SIZES.items()]
        results = [m.result() for m in menus]
        bad = [line for k in keys for line in k.result()]
    # By itself: beside the others the connect came too late for its clock on
    # a busy computer, and the hints were missed though they came.
    bad += hints(app)
    tried, absent = 0, set()
    for (name, _, how), found in zip(jobs, results):
        where = f"{name}, {'a finger' if how else 'the mouse'}"
        if "start" not in found:
            bad.append(f"{where}: the app did not run")
            continue
        for i, menu in enumerate(MENUS + PANELS.get(name, [])):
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
    print(f"menu-check: {tried} menus, the keyboard on {len(SIZES)} screens and the first hints tried, {len(bad)} faults")
    for line in bad:
        print("  " + line)
    return 1 if bad or not tried else 0


if __name__ == "__main__":
    sys.exit(main())
