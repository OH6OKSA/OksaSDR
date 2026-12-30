#!/usr/bin/env python3
"""android-trial-dir.py SOURCE TARGET ID NAME: the Android package folder of a trial build (CMake's OKSASDR_TRIAL).

A copy of mobile/android whose app installs beside the released one and shares nothing with it: another application id
and name and an icon of another colour. Two things of the released app are left out, because they belong to its id:
the push service's receiver (OksaSDR Alert's pushes with the app closed) and the oksasdr:// links other apps open.
"""
import os, re, shutil, subprocess, sys

source, target, app_id, name = sys.argv[1:5]
shutil.rmtree(target, ignore_errors=True)
shutil.copytree(source, target)

path = os.path.join(target, "AndroidManifest.xml")
text = open(path, encoding="utf-8").read()


def change(pattern, new, count):
    global text
    text, n = re.subn(pattern, lambda m: new, text, flags=re.S)
    if n != count:
        sys.exit(f"android-trial-dir: {pattern!r} found {n} times in the manifest, not {count}")


change(r'package="fi\.oh6oksa\.oksasdr"', f'package="{app_id}"', 1)
change(r'<activity\s+android:name="fi\.oh6oksa\.oksasdr\.LinkActivity".*?</activity>', "", 1)
change(r'<receiver\s+android:name="fi\.oh6oksa\.oksasdr\.AlertReceiver".*?</receiver>', "", 1)
change(r'<uses-permission android:name="com\.google\.android\.c2dm\.permission\.RECEIVE" />', "", 1)
change(r'android:label="OksaSDR"', f'android:label="{name}"', 2)
open(path, "w", encoding="utf-8").write(text)

# The icon in another colour: the names may be cut short on the home screen.
if shutil.which("magick"):
    for folder, _, files in os.walk(os.path.join(target, "res")):
        for f in files:
            if f in ("ic_launcher_background.png", "ic_launcher.png", "ic_launcher_round.png"):
                png = os.path.join(folder, f)
                subprocess.run(["magick", png, "-modulate", "100,100,200", png], check=True)
