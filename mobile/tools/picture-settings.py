#!/usr/bin/env python3
"""The settings the published pictures are taken with.

  picture-settings.py keep FILE   note this machine's own values in FILE, set the pictures'
  picture-settings.py back FILE   put the values of FILE back

Every published picture shows the Classic layout with the Real 3D radio skin,
in dark (2026-12-30); another skin or layout only in the pictures that present
it. This machine's alerts are put aside: a banner would lie over the pictures,
and an alert that a run left behind must not reach the next run.
"""
import json
import os
import sqlite3
import sys

PICTURES = {"MobileAlertRules": None, "MobileRealLook": "True"}


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("keep", "back"):
        sys.exit(__doc__)
    what, kept = sys.argv[1:]
    path = os.path.expanduser("~/.config/OksaSDR/AetherSDR.db")
    if not os.path.isfile(path) or (what == "back" and not os.path.exists(kept)):
        return
    db = sqlite3.connect(path)
    if what == "keep":
        own = {}
        for key in PICTURES:
            row = db.execute("select value from app_settings where key=?", (key,)).fetchone()
            own[key] = row[0] if row else None
        with open(kept, "w", encoding="utf-8") as f:
            json.dump(own, f)
        values = PICTURES
    else:
        with open(kept, encoding="utf-8") as f:
            values = json.load(f)
    for key, value in values.items():
        db.execute("delete from app_settings where key=?", (key,))
        if value:
            db.execute("insert into app_settings(key, value) values(?, ?)", (key, value))
    db.commit()


main()
