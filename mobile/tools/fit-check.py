#!/usr/bin/env python3
"""Does every view fit every screen? Roadmap 429.

    mobile/tools/fit-check.py [OUT_DIR] [--radio IP] [--sizes WxH,...] [--approve "..."]

The scaling rule (the user, 2026-12-16, after Big buttons broke on the
OnePlus Open's inner screen: "meidän ei tarvitse tietää laitekohtaisia
resoluutioita vaan me ymmärrämme miten skaalautuvuus tapahtuu"): a view is
sized from the room it has, so it holds on any screen. This script tests
that rule at sizes spread over the whole range, in-between shapes too
(foldables opened, split windows, small tablets, small desktop windows):
for each size it opens Big buttons with − and + and with the knob and
checks that

  - no text is off the window or past its side (the shot plan's cuttext),
  - with the knob, the spectrum and waterfall keep at least MIN_SPECTRUM px.

Before that reach-check.py compares every form of the Controls and Setup, so
that no button is left out of one of them, and menu-check.py taps beside
every menu: it closes, and nothing tunes.

One app run on one connection (receive only; the window resized through
the sizes, as a foldable opens), in a copy of this user's settings so the
real ones are untouched. A run with no failure on a committed tree leaves
pending-<key>; --approve "..." after looking at OUT_DIR's pictures turns
it into fit-ok-<key>, which mobile/tools/githooks/pre-push requires (with
classic-check's ok-<key>) when the pushed commits change mobile/qml or
mobile/src.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# Phones upright and on their side; foldables' inner screens (OnePlus Open,
# iPhone Duo, Galaxy Z Fold sizes) both ways and a Flip; a split window;
# small and large tablets both ways; desktop windows from small to large.
SIZES = ("375x667 390x844 412x915 440x956 466x678 412x1004 667x375 844x390 915x412 956x440 678x466 "
         "626x890 890x626 698x668 751x616 683x735 673x841 841x673 748x832 832x748 533x505 "
         "744x1133 1133x744 820x1180 1180x820 1024x1366 1366x1024 "
         "1100x700 1440x900 1470x890 1920x1015 2560x1375").split()
# The layout's own floor for the spectrum on a phone on its side (one touch
# target, BigButtonsView's KnobSpectrum minimumHeight): the agreed low phone
# on its side (667x375: 52 px) passes; a squeezed sliver does not.
MIN_SPECTRUM = 44
STORE = Path.home() / ".cache/oksasdr-baselines"


def plan(sizes):
    p = ["wait 9000", "drawer View", "wait 1500", "showname bigTunePlusMinus", "tapname bigTunePlusMinus",
         "wait 500", "showname bigButtonsOpen", "tapname bigButtonsOpen", "wait 800", "close", "wait 2000"]
    for s in sizes:
        p += [f"size {s}", "wait 2500"]
        for mode, button in (("pm", "bigTunePlusMinus"), ("knob", "bigTuneKnob")):
            p += ["drawer View", "wait 2200", f"showname {button}", f"tapname {button}", "wait 500", "close",
                  "wait 2200", f"cuttext {mode}-{s}", "where @bigKnobSpectrum", f"shot {s}-{mode}"]
    # No clean-up: the run's settings are a throwaway copy (in Big buttons the
    # View tab's exit is not reachable by name, and a miss fails the run).
    return p


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=str(Path(tempfile.gettempdir()) / "oksasdr-fit-check"))
    ap.add_argument("--radio", default="192.168.0.40")
    ap.add_argument("--sizes", default=",".join(SIZES))
    ap.add_argument("--approve")
    args = ap.parse_args()
    os.chdir(ROOT)
    tree = lambda p: subprocess.run(["git", "rev-parse", f"HEAD:{p}"], capture_output=True, text=True).stdout.strip()
    key = f"{tree('mobile/qml')}-{tree('mobile/src')}"
    STORE.mkdir(parents=True, exist_ok=True)
    if args.approve:
        pending = STORE / f"fit-pending-{key}"
        if not pending.exists():
            print("fit-check: no passing run of this commit's UI to approve: run it first", file=sys.stderr)
            return 1
        (STORE / f"fit-ok-{key}").write_text(pending.read_text() + f"approved {datetime.now().isoformat(timespec='seconds')}: {args.approve}\n")
        pending.unlink()
        print(f"fit-check: approved ({STORE / f'fit-ok-{key}'})")
        return 0

    app = ROOT / "build-mobile/mobile/OksaSDR"
    # First, on the demo radio: every control in every form of the panel.
    if subprocess.run([sys.executable, str(ROOT / "mobile/tools/reach-check.py"), str(app)]).returncode:
        print("fit-check: stopped: a control is missing in some form of the panel (reach-check above)")
        return 1
    if subprocess.run([sys.executable, str(ROOT / "mobile/tools/menu-check.py"), str(app)]).returncode:
        print("fit-check: stopped: a tap beside a menu does not close it, or tunes (menu-check above)")
        return 1
    out = Path(args.out)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    sizes = [s for s in args.sizes.split(",") if s]
    (out / "fit.plan").write_text("\n".join(plan(sizes)) + "\n")
    home = out / "home"
    real = Path.home() / ".config/OksaSDR"
    if real.exists():
        shutil.copytree(real, home / ".config/OksaSDR")
    env = {**os.environ, "HOME": str(home), "XDG_CONFIG_HOME": str(home / ".config"),
           "XDG_DATA_HOME": str(home / ".local/share"), "QT_QPA_PLATFORM": "offscreen"}
    with (out / "fit.log").open("w") as log:
        rc = subprocess.run([str(app), "--font-px", "17", "--size", sizes[0], "--connect", args.radio,
                             "--shot-plan", str(out / "fit.plan"), "--shot-dir", str(out)],
                            stdout=log, stderr=subprocess.STDOUT, env=env, timeout=240 + 45 * len(sizes)).returncode
    shutil.rmtree(home, ignore_errors=True)
    text = (out / "fit.log").read_text(errors="replace")
    fails, seen, current = [], set(), None
    for line in text.splitlines():
        m = re.search(r'shot-plan: cuttext (pm|knob)-(\d+x\d+) (off|out) "([^"]*)"', line)
        if m:
            fails.append(f"{m.group(2)} {m.group(1)}: \"{m.group(4)}\" {m.group(3)} the window")
        m = re.search(r'shot-plan: cuttext (pm|knob)-(\d+x\d+) total', line)
        if m:
            current = (m.group(2), m.group(1))
            seen.add(current)
        m = re.search(r'shot-plan: where @bigKnobSpectrum at \d+,\d+ (\d+)x(\d+)', line)
        if m and current and current[1] == "knob" and int(m.group(2)) < MIN_SPECTRUM:
            fails.append(f"{current[0]} knob: the spectrum {m.group(2)} px high (at least {MIN_SPECTRUM})")
    missing = [f"{s} {m}" for s in sizes for m in ("pm", "knob") if (s, m) not in seen]
    qml = len(re.findall(r"\.qml:\d+", text))
    summary = f"{len(seen)} views at {len(sizes)} sizes, {len(fails)} failures, {len(missing)} not reached, qml warnings {qml}"
    print("\n".join(fails + [f"not reached: {m}" for m in missing]))
    print(f"fit-check: {summary}; pictures in {out}")
    ok = rc == 0 and not fails and not missing and not qml
    clean = subprocess.run(["git", "diff", "--quiet", "HEAD", "--", "mobile/qml", "mobile/src"]).returncode == 0
    if ok and clean:
        (STORE / f"fit-pending-{key}").write_text(f"fit-check {datetime.now().isoformat(timespec='seconds')}: {summary}\n")
        print(f"fit-check: passed; look at the pictures, then --approve \"...\"")
    elif ok:
        print("fit-check: passed on an uncommitted tree: commit and run again for the push")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
