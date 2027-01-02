#!/usr/bin/env bash
# Renders the manual's screenshots (docs/mobile/manual/*.jpg).
#
#   mobile/tools/update-manual-screenshots.sh [RADIO_IP] [--only NAME,...]
#   mobile/tools/update-manual-screenshots.sh --list
#   mobile/tools/update-manual-screenshots.sh [RADIO_IP] [--only ...] --dry-run
#
# --only renders just those pictures (names as the files, without .jpg; e.g.
# --only mode-psk,tab-digi): only the runs that take them, and of the
# plans only their steps, a minute or two instead of the whole set's 15-18.
# --list prints every name. Names this script does not make are left to
# update-screenshots.sh (update-docs.sh passes --only to both). --dry-run
# prints the runs and their plans without running anything.
#
# As update-screenshots.sh: with RADIO_IP the pages show that FlexRadio,
# receive only (nothing is keyed); without it the built-in demo. Most
# pictures come from one run per window size (--shot-plan, ShotPlan.h:
# connect once, let the display fill, then open each chooser, take it and
# close it), a few minutes in all instead of 45 s a picture. The modes run
# and the last three change this app's own slice on the radio, receive only,
# and put it back on 14.074 DIGU: the modes, CW (the paddles), RADE on
# 14.236 (it makes this app's slice the TX slice; the run waits for the test
# to give TX back to the slice that had it) and FT8 decoding. Needs a
# configured AETHER_MOBILE build in build-mobile/.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-mobile}"
OUT="$ROOT/docs/mobile/manual"
RADIO=""
ONLY=""
LIST=0
DRY=0
while [ $# -gt 0 ]; do
    case "$1" in
        --only) ONLY="${2:?--only needs NAME,...}"; shift 2 ;;
        --list) LIST=1; shift ;;
        --dry-run) DRY=1; shift ;;
        -*) echo "unknown option $1" >&2; exit 2 ;;
        *) RADIO="$1"; shift ;;
    esac
done

tabs=(dsp audio tx essb cw view spots profiles memory log digi freedv rtty)
# Each run and its pictures; infopanel, slicerow and spectrum are cut from
# overview. The modes run's segments (one per mode) run only when wanted.
ipad_shots=(overview infopanel slicerow spectrum filter agc antenna mode frequency step volume split
            network setup tnf noslice tx-meters meter)
phone_shots=(phone-portrait phone-menu memory-edit log-page ft8-hound big-buttons big-buttons-log big-buttons-knob park-spots)
for t in "${tabs[@]}"; do phone_shots+=("tab-$t"); done
sstv_shots=(mode-sstv sstv-send)
modes_shots=(mode-usb mode-cw mode-am mode-fm fm-tx tx-lock what-does-this-do mode-rtty rtty-panel tab-rtty digi-operating mode-psk tab-js8)
amp_shots=(tab-amp amp-controls amp-confirm amp-tune setup-amp setup-txband setup-rx setup-kiwi setup-usb meter-amp)
midi_shots=(setup-midi)
logging_shots=(setup-logging setup-contest)
kpa_shots=(tab-kpa kpa-controls)
elecraft_shots=(tab-kpa500 kpa500-controls kat500-controls setup-elecraft)
layout_shots=(layout-edit layout-own)
new_layout_shots=(layout-kx3 controls-detached background-picture)
look_shots=(look-real look-real-maestro look-real-kx3 look-real-kx3plain)
theme_shots=(theme-light setup-app setup-spots setup-spot-feeds setup-ftx setup-ftx-colours setup-alert setup-phonecw setup-transmit spot-alert)
spot_colour_shots=(spots-by-log setup-spot-colours)
all_shots=(connect station-buttons setup-otherflex setup-watch rotator meter-all freedv-stations "${ipad_shots[@]}" "${spot_colour_shots[@]}" ipad-portrait pans-several "${layout_shots[@]}" "${new_layout_shots[@]}" "${look_shots[@]}" "${theme_shots[@]}" "${phone_shots[@]}" phone-landscape phone-landscape-bs ptt-place bandchooser calls-pad rade-microphone cw-tuning setup-ptt-button
           "${modes_shots[@]}" "${sstv_shots[@]}" "${amp_shots[@]}" "${midi_shots[@]}" "${logging_shots[@]}" "${kpa_shots[@]}" "${elecraft_shots[@]}" tab-genius cw-paddles macros app-setups rade-on ft8-running ft8-list-only ft8-tablet ft8-card)
if [ "$LIST" = 1 ]; then
    printf '%s\n' "${all_shots[@]}" | sort -u
    exit 0
fi
# want NAME...: true when any of them is to be rendered
want() {
    [ -z "$ONLY" ] && return 0
    local n
    for n in "$@"; do
        [[ ",$ONLY," == *",$n,"* ]] && return 0
    done
    return 1
}
DELAY="${SCREENSHOT_DELAY_MS:-40000}"
# How long a plan lets the display fill before its first picture.
FILL="${SCREENSHOT_FILL_MS:-30000}"
APP="$BUILD/mobile/OksaSDR"
if [ -n "$ONLY" ] && ! want "${all_shots[@]}"; then
    echo "No manual pictures among: $ONLY"
    exit 0
fi
TMP="$(mktemp -d)"
# The pictures' settings (picture-settings.py): Classic with the Real 3D skin,
# and none of this machine's own alerts; its own choices come back at the end.
own_settings() { # keep | back
    [ "${DRY:-0}" = 0 ] || return 0
    python3 "$ROOT/mobile/tools/picture-settings.py" "$1" "$TMP/settings.kept"
}
trap 'own_settings back; rm -rf "$TMP"' EXIT
own_settings keep

if [ "$DRY" = 0 ]; then
    cmake --build "$BUILD" --target aether-mobile --parallel "$(nproc)" >/dev/null
fi
mkdir -p "$OUT"

if [ -n "$RADIO" ]; then
    src=(--connect "$RADIO")
else
    src=(--demo)
fi

# The radio takes two GUI clients, and a run's client is freed some seconds
# after it quits: with a phone connected, back-to-back runs found both taken
# and rendered the connect page. A pause after each run on the radio.
settle() {
    if [ -n "$RADIO" ] && [ "$DRY" = 0 ]; then sleep 20; fi
}
shot() { # name size args...: one picture, one run (only when wanted)
    local name="$1" size="$2"
    shift 2
    want "$name" || return 0
    if [ "$DRY" = 1 ]; then
        echo "== run $name $size $*"
        return 0
    fi
    QT_QPA_PLATFORM=offscreen timeout 90 "$APP" --size "$size" \
        --screenshot "$TMP/$name.png" --screenshot-delay "$DELAY" "$@" >"$TMP/$name.log" 2>&1 || true
    echo "  $name ($size)"
    settle
}
plan() { # name size args...: the plan on stdin, many pictures in one run
    local name="$1" size="$2"
    shift 2
    cat > "$TMP/$name.plan"
    if [ "$DRY" = 1 ]; then
        echo "== plan $name $size $*"
        cat "$TMP/$name.plan"
        return 0
    fi
    QT_QPA_PLATFORM=offscreen timeout 300 "$APP" --size "$size" \
        --shot-plan "$TMP/$name.plan" --shot-dir "$TMP" "$@" >"$TMP/$name.log" 2>&1 || true
    echo "  $name: $(command grep -c '^shot ' "$TMP/$name.plan") pictures ($size)"
    settle
}
# jpg NAME [CROP] [RESIZE]: write docs/mobile/manual/NAME.jpg (when wanted)
jpg() {
    local name="$1" crop="${2:-}" resize="${3:-}"
    local args=()
    want "$name" || return 0
    [ "$DRY" = 1 ] && return 0
    if [ ! -f "$TMP/$name.png" ]; then
        echo "  MISSING: $name (the run did not take it; see its log)" >&2
        missing=1
        return 0
    fi
    [ -n "$crop" ] && args+=(-crop "$crop" +repage)
    [ -n "$resize" ] && args+=(-resize "$resize")
    magick "$TMP/$name.png" "${args[@]}" -strip -quality 85 "$OUT/$name.jpg"
}

echo "Rendering manual screenshots (${RADIO:-demo radio})${ONLY:+, only $ONLY}..."
missing=0
if want connect; then
    # The Connect page from settings of its own: a copy of this machine's
    # with each saved radio shown by its model alone (a radio's nickname is
    # its operator's and stays out of a public picture) and no SmartLink
    # sign-in, so the section shows its form. The desktop's keyring is out
    # of reach for this one run: the kept sign-in is neither read nor
    # changed.
    CH="$TMP/connect-home"
    mkdir -p "$CH/.config/OksaSDR" "$CH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$CH/.config/OksaSDR/"
        python3 - "$CH/.config/OksaSDR/AetherSDR.db" "$RADIO" <<'CONNECT_SETTINGS'
import json
import sqlite3
import sys

db = sqlite3.connect(sys.argv[1])
row = db.execute("select value from app_settings where key='MobileSavedRadios'").fetchone()
if row:
    radios = json.loads(row[0] or '[]')
    for radio in radios:
        # Roadmap 383: the top row shows a saved radio's name; the radio the
        # pictures are taken on gets a neutral one, so no picture shows the
        # radio's own nickname. Other names stay out.
        if radio.get('address') == sys.argv[2]:
            radio['name'] = 'Home'
        else:
            radio.pop('name', None)
        learned = radio.pop('radio', '')
        if ' \u2014 ' in learned:          # "nickname \u2014 model": the model
            radio['radio'] = learned.split(' \u2014 ')[-1]
    db.execute("update app_settings set value=? where key='MobileSavedRadios'",
               (json.dumps(radios, separators=(',', ':')),))
for key in ('MobileSmartLinkAccounts', 'MobileSmartLinkActive', 'MobileSmartLinkFavourites',
            'MobileLastRadio', 'SmartLinkEmail'):
    db.execute('delete from app_settings where key=?', (key,))
db.commit()
CONNECT_SETTINGS
    fi
    printf 'wait 3000\nshot connect\n' | HOME="$CH" XDG_CONFIG_HOME="$CH/.config" XDG_DATA_HOME="$CH/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan connect 1366x1024
fi

# Station buttons (roadmap 413) under a radio on the start page: two made-up
# radios and buttons of their own, no radio needed.
if want station-buttons; then
    SH="$TMP/station-home"
    mkdir -p "$SH/.config/OksaSDR" "$SH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$SH/.config/OksaSDR/"
        python3 - "$SH/.config/OksaSDR/AetherSDR.db" <<'STATION_SETTINGS'
import json
import sqlite3
import sys

db = sqlite3.connect(sys.argv[1])
host = 'station.example.net'
buttons = [{'id': 'a1', 'name': 'Access on', 'host': host},
           {'id': 'a2', 'name': 'Access off', 'host': host, 'ask': True},
           {'id': 'r1', 'name': 'Radio on', 'host': host},
           {'id': 'r2', 'name': 'Radio off', 'host': host, 'ask': True},
           {'id': 'c1', 'name': 'Start station', 'steps': ['a1', 'r1'], 'pause': 3, 'wait': True}]
radios = [{'address': '10.0.0.21', 'name': 'Home', 'radio': 'FLEX-6600'},
          {'address': 'cabin.example.net', 'name': 'Cabin', 'radio': 'FLEX-6700'}]
for key in ('MobileSmartLinkAccounts', 'MobileSmartLinkActive', 'MobileSmartLinkFavourites',
            'MobileLastRadio', 'SmartLinkEmail'):
    db.execute('delete from app_settings where key=?', (key,))
for key, value in (('MobileSavedRadios', json.dumps(radios)),
                   ('MobileStationButtons', json.dumps({'address:cabin.example.net': buttons})),
                   ('MobileSimpleStart', 'True')):
    db.execute('insert or replace into app_settings(key, value) values(?, ?)', (key, value))
db.commit()
STATION_SETTINGS
    fi
    printf 'wait 3000\nshot station-buttons\n' | HOME="$SH" XDG_CONFIG_HOME="$SH/.config" XDG_DATA_HOME="$SH/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan station-buttons 440x956
fi

# The rotator's panel (roadmap 184) against a stand-in (rotator-mock.py): in a
# home of its own with that rotator and a made-up locator. With a radio, a
# made-up spot is tapped first, so the panel has the station's bearing.
if want rotator; then
    RH="$TMP/rotator-home"
    mkdir -p "$RH/.config/OksaSDR" "$RH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$RH/.config/OksaSDR/"
        python3 - "$RH/.config/OksaSDR/AetherSDR.db" <<'ROTATOR_SETTINGS'
import json
import sqlite3
import sys

db = sqlite3.connect(sys.argv[1])
rotators = [{'kind': 'web', 'name': 'Tower', 'address': '127.0.0.1:9471', 'device': '',
              'favourites': [{'name': 'Europe', 'az': 135}, {'name': 'Japan', 'az': 45}, {'name': 'USA', 'az': 330}]}]
for key, value in (('MobileRotators', json.dumps(rotators)), ('MobileMyGrid', 'KP20'), ('MobileSpotModes', '')):
    db.execute('insert or replace into app_settings(key, value) values(?, ?)', (key, value))
db.commit()
ROTATOR_SETTINGS
        python3 "$ROOT/mobile/tools/rotator-mock.py" web 9471 60 >"$TMP/rotator-mock.log" 2>&1 </dev/null &
        romock=$!
    fi
    {
        printf 'ready\nwait 3000\n'
        if [ -n "$RADIO" ]; then
            printf 'freq 14.250\nmode USB\nwait %s\nspottest spot=VK9XY,14.256,OH2BH,DXCluster,SSB\nwait 2500\ntapname spot:VK9XY\nwait 1500\ntapname rotatorOfferNo\nwait 800\n' "$FILL"
        fi
        printf 'tapname rotatorLabel\nwait 1500\nshot rotator\nclose\nwait 500\n'
        if [ -n "$RADIO" ]; then printf 'spottest clear\nfreq 14.250\nmode USB\nwait 1500\n'; fi
    } | HOME="$RH" XDG_CONFIG_HOME="$RH/.config" XDG_DATA_HOME="$RH/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan rotator 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$romock" 2>/dev/null || true
        wait "$romock" 2>/dev/null || true
    fi
fi

# Another FLEX as a slice's receive antenna (roadmap 413 d): one made-up radio
# saved in a home of its own; it is only shown, nothing connects to it.
if want setup-otherflex; then
    FH="$TMP/otherflex-home"
    mkdir -p "$FH/.config/OksaSDR" "$FH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$FH/.config/OksaSDR/"
        python3 - "$FH/.config/OksaSDR/AetherSDR.db" <<'OTHERFLEX_SETTINGS'
import json
import sqlite3
import sys

db = sqlite3.connect(sys.argv[1])
db.execute('insert or replace into app_settings(key, value) values(?, ?)',
           ('MobileFlexReceivers', json.dumps([{'name': 'Cabin', 'address': 'cabin.example.net'}])))
db.commit()
OTHERFLEX_SETTINGS
    fi
    printf 'ready\nwait 4000\npopup radioSetup:4\nwait 1500\nscroll 6000\nwait 800\nshot setup-otherflex\nclose\n' \
        | HOME="$FH" XDG_CONFIG_HOME="$FH/.config" XDG_DATA_HOME="$FH/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan setup-otherflex 440x956 "${src[@]}"
fi

# The watch turned on (roadmap 531): settings of its own and the demo radio. The
# test link stands in for a watch's, which a desktop does not have.
if want setup-watch; then
    WH="$TMP/watch-home"
    mkdir -p "$WH/.config/OksaSDR" "$WH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$WH/.config/OksaSDR/"
        sqlite3 "$WH/.config/OksaSDR/AetherSDR.db" "insert or replace into app_settings(key, value) values
            ('MobileWatch', 'True'), ('MobileWatchPtt', 'True'), ('MobileWatchPttToggle', 'True'), ('MobileWatchMic', 'True')"
    fi
    printf 'ready\nwait 4000\npopup radioSetup\nwait 1500\nclick setupTab11\nwait 1500\nshowname watchPttNote\nwait 500\nshowname watchMicWatch\nwait 800\nshot setup-watch\nclose\n' \
        | HOME="$WH" XDG_CONFIG_HOME="$WH/.config" XDG_DATA_HOME="$WH/.local/share" OKSASDR_WATCH_TEST=9477 \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan setup-watch 440x956 --demo
fi

# popup_shot NAME POPUP: open a chooser, take it, close it (when wanted)
popup_shot() {
    want "$1" || return 0
    printf 'popup %s\nshot %s\nclose\n' "$2" "$1"
}
if want "${ipad_shots[@]}"; then
    {
        echo "wait $FILL"
        if want overview infopanel slicerow spectrum; then echo "shot overview"; fi
        # In USB: a voice mode shows every DSP, this device's own noise
        # reduction too (roadmap 381); back to the station's DIGU after.
        if want filter; then printf 'mode USB\nwait 2500\npopup filterChooser\nshot filter\nclose\nmode DIGU\nwait 2500\n'; fi
        popup_shot agc agcChooser
        popup_shot antenna rxAntennaChooser
        popup_shot mode modeChooser
        if want frequency; then printf 'frequency-dialog\nshot frequency\nclose\n'; fi
        popup_shot step stepChooser
        popup_shot volume volumePopup
        popup_shot split splitChooser
        popup_shot network networkDialog
        popup_shot setup radioSetup
        popup_shot tnf tnfPopup
        if want noslice; then printf 'no-slice on\nshot noslice\nno-slice off\n'; fi
        # Two bars at the left, analog at the right, as while transmitting;
        # the meter chooser after it with both analog (styles are remembered).
        if want tx-meters; then
            printf 'meter-style two,analog\npreview-tx on\nshot tx-meters\npreview-tx off\nmeter-style analog,analog\n'
        fi
        if want meter; then
            want tx-meters || echo "meter-style analog,analog"
            printf 'popup meterChooser\nshot meter\nclose\n'
        fi
    } | plan ipad 1366x1024 "${src[@]}" --controls visible
fi

if want ipad-portrait; then
    printf 'wait %s\nshot ipad-portrait\n' "$FILL" | plan ipad-portrait 1024x1366 "${src[@]}" --controls visible
fi

# Roadmap 269: two panadapters' views on an iPad (+ Pan); slice A taken back
# into focus first, so Close other pans leaves A (and its TX) as it was.
if want pans-several; then
    printf 'wait %s\naddpan\nwait 7000\nshot pans-several\nslice A\nwait 1500\nclosepans\nwait 3000\n' "$FILL" \
        | plan pans-several 1366x1024 "${src[@]}"
fi

# An own layout (roadmap 113): View > Layout > Edit a copy of Classic, PTT
# narrower, the steps in the corner beside it, the display taller; the
# editor with the steps selected, then the layout in use. The blocks are
# chosen through the screen reader (a tap on a title can land on the
# arrange bar), and the layout is deleted at the end (Classic again).
if want "${layout_shots[@]}"; then
    {
        echo "wait $FILL"
        printf 'pin View\nshowname layoutEdit\ntapname layoutEdit\nwait 2000\na11y on\n'
        printf 'a11ypress PTT block\ndragname edit:ptt:e 0.5,0.5 -427,0 700\nwait 400\n'
        printf 'a11ypress Steps block\ndragname edit:steps:e 0.5,0.5 -544,0 800\nwait 400\n'
        printf 'dragname edit:steps 0.5,0.5 544,69 800\nwait 400\ndragname edit:steps:s 0.5,0.5 0,28 500\nwait 400\n'
        printf 'a11ypress Display block\ndragname edit:display:s 0.5,0.5 0,69 600\nwait 400\n'
        printf 'a11ypress Steps block\nwait 600\nlayoutitems land\nshot layout-edit\n'
        printf 'tapname layoutDone\nwait 1500\nshot layout-own\n'
        printf 'showname layoutEdit\ntapname layoutEdit\nwait 1500\ntapname layoutDelete\nwait 800\ntapname layoutDeleteYes\nwait 1500\nlayoutitems land\n'
    } | plan layouts 1366x1024 "${src[@]}" --controls visible
fi

# The KX3 layout (roadmap 558), the Controls detached over the display (557)
# and a background picture (163), each put away again after.
if want layout-kx3; then
    # The first choice adds it as an own layout, so it is deleted at the end
    # (Classic again), or the next run would find no KX3 to add.
    {
        printf 'ready\nwait 4000\nspan 60\nwait 1500\ndrawer View\nwait 1500\ntapname layoutKx3\nwait 2000\nclose\nwait %s\nshot layout-kx3\n' "$FILL"
        printf 'drawer View\nwait 1500\nshowname layoutEdit\ntapname layoutEdit\nwait 1500\ntapname layoutDelete\nwait 800\ntapname layoutDeleteYes\nwait 1500\nclose\nwait 500\n'
    } | plan layout-kx3 1366x1024 "${src[@]}" --controls hidden
fi
# All scales on one meter (roadmap 582), receive only. In a home of its own:
# the app remembers a meter's style, and the other pictures and classic-check
# would get this one.
if want meter-all; then
    MH="$TMP/meter-home"
    mkdir -p "$MH/.config/OksaSDR" "$MH/.local/share"
    if [ "$DRY" = 0 ] && [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
        cp "$HOME/.config/OksaSDR/AetherSDR.db" "$MH/.config/OksaSDR/"
    fi
    printf 'ready\nwait %s\nshot meter-all\n' "$FILL" | HOME="$MH" XDG_CONFIG_HOME="$MH/.config" XDG_DATA_HOME="$MH/.local/share" \
        plan meter-all 1366x1024 "${src[@]}" --controls hidden --meter-style all,all --meters "S,S"
fi
# The FreeDV stations and the arrows (roadmap 589): made-up stations, so no
# operator's callsign is in a public picture.
if want freedv-stations; then
    t=TEST
    printf 'ready\nwait 4000\nfreq 14.236\ndrawer FreeDV\nwait 4000\nfreedvtest G4%s,14.236,tx DL1%s,14.236,hears F5%s,14.2365,2 OH1%s,14.240,1 W1%s,14.225,3 I2%s,14.240,40 SP1%s,14.236,95 JA1%s,21.313,tx VK2%s,21.313,1 ZL1%s,28.330,3 K1%s,18.118,2 DL5%s,7.177,tx DL6%s,7.177,hears PA1%s,7.177,1 ON4%s,3.643,1 HB9%s,3.643,4\nwait 1500\nshot freedv-stations\nfreedvtest clear\nclose\nmode USB\nfreq 14.250\nwait 1500\n' $t $t $t $t $t $t $t $t $t $t $t $t $t $t $t $t \
        | plan freedv-stations 1366x1024 "${src[@]}" --controls hidden
fi
# The Real look (roadmaps 566 and 574): the ordinary page with the TX tab
# open, and the Maestro and both KX3 layouts, in SSB so that PTT shows; Simple,
# Classic and the slice's frequency put back after.
if want look-real; then
    printf 'ready\nwait 4000\nfreq 7.145\nmode LSB\nspan 120\nlook real\nwait %s\ndrawer TX\nwait 1500\nshot look-real\nclose\nmode USB\nfreq 14.250\nwait 1500\n' "$FILL" \
        | plan look-real 1366x1024 "${src[@]}" --controls hidden
fi
for layout in maestro:layoutMaestro kx3:layoutKx3 kx3plain:layoutKx3Plain; do
    if want "look-real-${layout%%:*}"; then
        {
            printf 'ready\nwait 4000\nfreq 7.145\nmode LSB\nspan 120\nlook real\ndrawer View\nwait 1500\ntapname %s\nwait 2000\nclose\nwait %s\nshot look-real-%s\n' "${layout#*:}" "$FILL" "${layout%%:*}"
            printf 'drawer View\nwait 1500\nshowname layoutEdit\ntapname layoutEdit\nwait 1500\ntapname layoutDelete\nwait 800\ntapname layoutDeleteYes\nwait 1500\nclose\nmode USB\nfreq 14.250\nwait 1500\n'
        } | plan "look-real-${layout%%:*}" 1366x1024 "${src[@]}" --controls hidden
    fi
done
if want controls-detached; then
    printf 'ready\nspan 60\nwait %s\ntapname topControls\nwait 1200\ntapname detachControls\nwait 1200\ntapname controlsTabs@TX\nwait 1500\nshot controls-detached\ntapname dockControls\nwait 1500\n' "$FILL" \
        | plan controls-detached 1366x1024 "${src[@]}" --controls hidden
fi
if want background-picture; then
    # A drawing of our own: a mast with a beam against the evening sky.
    cat > "$TMP/background.svg" <<'SVG'
<svg xmlns="http://www.w3.org/2000/svg" width="2400" height="420" viewBox="0 0 2400 420">
<defs><linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0b1b3f"/><stop offset=".5" stop-color="#5b3d75"/><stop offset=".85" stop-color="#e0803c"/><stop offset="1" stop-color="#f3c063"/></linearGradient></defs>
<rect width="2400" height="420" fill="url(#s)"/>
<path d="M0 370 Q300 290 640 350 T1300 330 T1900 355 T2400 310 V420 H0Z" fill="#16202e"/>
<path d="M0 395 Q450 350 1050 385 T2400 370 V420 H0Z" fill="#0c131d"/>
<g stroke="#0a1018" stroke-width="6" fill="none"><path d="M1740 385 L1758 95 L1776 385 M1743 340 L1772 290 M1773 340 L1746 290 M1747 260 L1768 215 M1767 260 L1749 215 M1751 180 L1764 140"/><path d="M1540 92 H1980" stroke-width="8"/><path d="M1552 42 V142 M1640 48 V136 M1758 36 V148 M1856 52 V132 M1968 56 V128" stroke-width="5"/><path d="M1758 140 L1240 360 M1758 140 L2140 345" stroke-width="2"/></g>
</svg>
SVG
    rsvg-convert "$TMP/background.svg" -o "$TMP/background.png"
    printf 'ready\nspan 60\nwait %s\ndisplaypicture %s 40\nwait 1500\nshot background-picture\ndisplaypicture off\nwait 1000\n' "$FILL" "$TMP/background.png" \
        | plan background-picture 1180x820 "${src[@]}" --controls hidden
fi

# The light theme (roadmap 118): the iPad's page with the View tab pinned;
# dark put back (the theme is remembered). Then Setup's tabs of this
# device's own settings, moved there from the Controls tabs (roadmap 131):
# App (Theme and the rest), Spots, FTx, and the first parts of Phone/CW
# (the keying) and Transmit (the PTT key).
if want "${theme_shots[@]}"; then
    {
        echo "wait $FILL"
        if want theme-light; then printf 'pin View\ntheme light\nwait 1500\nshot theme-light\ntheme dark\nwait 800\n'; fi
        if want setup-app setup-spots setup-spot-feeds setup-ftx setup-ftx-colours setup-alert setup-phonecw setup-transmit; then printf 'popup radioSetup\nwait 800\n'; fi
        if want setup-app; then printf 'click setupTab11\nwait 1500\nshot setup-app\n'; fi
        if want setup-spots setup-spot-feeds; then printf 'click setupTab12\nwait 1500\n'; fi
        if want setup-spots; then printf 'shot setup-spots\n'; fi
        # RBN, PSK Reporter and Heard me (roadmap 136), their switches off.
        if want setup-spot-feeds; then printf 'scroll 395\nwait 800\nshot setup-spot-feeds\nscroll 0\nwait 500\n'; fi
        if want setup-ftx setup-ftx-colours; then printf 'click setupTab13\nwait 1500\n'; fi
        if want setup-ftx; then printf 'shot setup-ftx\n'; fi
        # Decode colours (roadmap 389) at the tab's end, WSJT-X's defaults.
        if want setup-ftx-colours; then printf 'scroll -1\nwait 800\nshot setup-ftx-colours\nscroll 0\nwait 500\n'; fi
        # Setup › Alert (roadmap 563): two alerts of its own made and one
        # open, both deleted after. The needed one last and at once in the
        # picture: its first spots come in seconds, and their banner with them.
        if want setup-alert; then
            printf 'click setupTab14\nwait 1200\ntapname alertNew\nwait 700\ntapname alertText0\nkeys 3Y0*,VK9XY\nkeys <Enter>\nwait 500\ntapname alertNew\nwait 500\ntapname alertWhat_needed\nwait 200\ntapname alertNeededBand\nwait 200\ntapname alertFrom_continent\nwait 400\nshot setup-alert\ntapname alertDelete\nwait 500\ntapname alertRule0\nwait 500\ntapname alertDelete\nwait 500\n'
        fi
        if want setup-phonecw; then printf 'click setupTab2\nwait 1500\nshot setup-phonecw\n'; fi
        if want setup-transmit; then printf 'click setupTab1\nwait 1500\nshot setup-transmit\n'; fi
        if want setup-app setup-spots setup-spot-feeds setup-ftx setup-ftx-colours setup-alert setup-phonecw setup-transmit; then printf 'close\nwait 600\n'; fi
        # A spot alert (roadmap 132): an alert on VK9XY, a test spot given
        # by OH2BH, the banner; the alert deleted and the spot taken off
        # after.
        if want spot-alert; then
            printf 'popup radioSetup\nwait 800\nclick setupTab14\nwait 1200\ntapname alertNew\nwait 700\ntapname alertText0\nkeys VK9XY\nkeys <Enter>\nwait 500\nclose\nwait 600\n'
            printf 'spottest spot=VK9XY,14.0235,OH2BH,DXCluster,CW\nwait 3000\nshot spot-alert\ntapname spotAlertDismiss\nwait 500\nspottest clear\nwait 1000\n'
            printf 'popup radioSetup\nwait 800\nclick setupTab14\nwait 1200\ntapname alertRule0\nwait 500\ntapname alertDelete\nwait 500\nclose\nwait 600\n'
        fi
    } | plan theme 1366x1024 "${src[@]}" --controls visible
fi

if want "${phone_shots[@]}"; then
    {
        echo "wait $FILL"
        if want phone-portrait; then echo "shot phone-portrait"; fi
        if want phone-menu; then printf 'tap 0.93,0.03\nshot phone-menu\nclose\n'; fi
        if want memory-edit; then printf 'drawer Memory\npopup memoryEditDialog\nshot memory-edit\nclose\n'; fi
        popup_shot log-page logPage
        for i in "${!tabs[@]}"; do
            # The Digi tab's picture comes from the modes run (RTTY on).
            [ "${tabs[$i]}" = rtty ] && continue
            if want "tab-${tabs[$i]}"; then printf 'drawer %s\nshot tab-%s\n' "$i" "${tabs[$i]}"; fi
        done
        # Big buttons from the View tab, as the user opens it; its Log with a
        # call typed (W1AW, ARRL's station: a public lookup), cancelled;
        # held Exit leaves.
        if want big-buttons big-buttons-log; then
            printf 'drawer View\ntapname bigButtonsOpen\nwait 1500\n'
            if want big-buttons; then printf 'shot big-buttons\n'; fi
            if want big-buttons-log; then
                printf 'tapname bigLog\nwait 800\nkeys W1AW\nwait 2500\nshot big-buttons-log\ntapname bigLogCancel\nwait 800\n'
            fi
            printf 'holdname bigExit\nwait 1200\n'
        fi
        # Big buttons tuned with the VFO knob (roadmap 289): chosen on the
        # View tab as the user does, then − and + chosen again.
        if want big-buttons-knob; then
            printf 'drawer View\nshowname bigTuneKnob\ntapname bigTuneKnob\ntapname bigButtonsOpen\nwait 1500\nshot big-buttons-knob\n'
            printf 'holdname bigExit\nwait 1200\ndrawer View\nshowname bigTunePlusMinus\ntapname bigTunePlusMinus\nwait 300\n'
        fi
        # Setup › Spots (roadmap 131: from the View tab, by its Spot
        # sources… button) › Park spots: POTA and WWFF on (off as the app
        # starts), the line with what the lists hold now, then off again and
        # the spots they put on the radio taken off.
        if want park-spots; then
            printf 'drawer Spots\nshowname openSpotsSetup\ntapname openSpotsSetup\nwait 1500\nshowname parkSpotsPOTA\ntapname parkSpotsPOTA\ntapname parkSpotsWWFF\nwait 5000\n'
            printf 'showname parkSpotsStatus\nshot park-spots\ntapname parkSpotsPOTA\ntapname parkSpotsWWFF\nspottest clearparks\nwait 1500\nclose\nwait 600\n'
        fi
        # Hound on (it starts decoding), then off and decoding off again.
        if want ft8-hound; then
            printf 'drawer Digi\ntapname digiHound\nwait 2500\nshot ft8-hound\ntapname digiHoundOff\nwait 800\ntapname digiDecode\nwait 1500\n'
        fi
    } | plan phone 440x956 "${src[@]}"
fi

if want phone-landscape; then
    printf 'wait %s\nshot phone-landscape\n' "$FILL" | plan phone-landscape 956x440 "${src[@]}" --controls visible
fi
# Landscape with B/S hiding the band and step rows (roadmap 110): the
# waterfall's buttons in the row under it; B/S ▲ there brings the rows back.
if want phone-landscape-bs; then
    printf 'wait %s\ntapname tuneRowsButton\nwait 2500\nshot phone-landscape-bs\ntapname tuneRowsButtonBelow\nwait 1000\n' "$FILL" \
        | plan phone-landscape-bs 852x393 "${src[@]}"
fi
# PTT's place on a phone (roadmap 191): Setup › App › PTT set to Left, Wide,
# Hidden (565) and Right in turn and the page taken after each; its foot is cut out of
# each below. Right, the default, comes last and stays.
if want ptt-place; then
    {
        # A voice mode: in DIGU / DIGL the button is away whatever is chosen.
        printf 'ready\nfreq 14.200\nmode USB\nwait %s\n' "$FILL"
        for p in left wide hidden right; do
            printf 'popup radioSetup\nwait 800\nclick setupTab11\nwait 1500\nshowname pttPlace_%s\ntapname pttPlace_%s\nwait 600\nclose\nwait 1500\nshot ptt-place-%s\n' "$p" "$p" "$p"
            # Wide with the phone on its side (roadmap 204): PTT in the
            # middle of the one row; its row is added under the three.
            if [ "$p" = wide ]; then
                printf 'size 956x440\nwait 4000\nshot ptt-place-wide-side\nsize 440x956\nwait 3000\n'
            fi
        done
        printf 'mode USB\nfreq 14.250\nwait 1500\n'
    } | plan ptt-place 440x956 "${src[@]}"
fi
if want bandchooser; then
    printf 'wait %s\npopup bandChooser\nshot bandchooser\n' "$FILL" | plan bandchooser 844x390 "${src[@]}"
fi

# Each mode on a phone (Operating by mode): this app's active slice tuned
# to a frequency for the mode, receive only, the waterfall given time to
# fill; the TX tab's FM repeater section and Lock row; RTTY with a test
# text through the decoder, its panel and the Digi tab with RTTY on (the
# top, then the calls heard and macros); PSK31 on 14.0695 with a test
# signal 6 Hz off the carrier. Each mode's steps only when one of its
# pictures is wanted. Back on 14.074 DIGU after.
if want "${modes_shots[@]}"; then
    {
        printf 'ready\nwait 20000\n'
        if want mode-usb; then printf 'freq 14.200\nmode USB\nwait 20000\nshot mode-usb\n'; fi
        if want mode-cw; then printf 'freq 14.030\nmode CW\nwait 20000\nshot mode-cw\n'; fi
        if want mode-am; then printf 'freq 7.150\nmode AM\nwait 20000\nshot mode-am\n'; fi
        if want mode-fm fm-tx tx-lock; then
            printf 'freq 29.600\nmode FM\nwait 20000\n'
            if want mode-fm; then echo "shot mode-fm"; fi
            printf 'drawer TX\nwait 1500\nscroll 0\nwait 800\nshot fm-tx\nscroll 650\nwait 800\nshot tx-lock\nclose\n'
        fi
        # ? in Controls: a tap on TUNE tells and does not transmit (roadmap 593).
        if want what-does-this-do; then
            printf 'freq 14.250\nmode USB\nwait 20000\ndrawer TX\nwait 1500\nscroll 0\ntapname whatIsThis\nwait 800\ntapname tuneGroupTune\nwait 1200\nshot what-does-this-do\ntapname whatDone\nwait 500\nclose\n'
        fi
        if want mode-rtty rtty-panel tab-rtty digi-operating; then
            printf 'freq 14.085\nmode RTTY\nwait 15000\n'
            echo "rttyfeed CQ CQ DE OH2XYZ OH2XYZ OH2XYZ PSE K"
            printf 'wait 8000\nshot mode-rtty\npopup rttyPanel\nwait 1500\nshot rtty-panel\nclose\n'
            printf 'drawer RTTY\nwait 1500\nscroll 0\nwait 800\nshot tab-rtty\nscroll 200\nwait 800\nshot digi-operating\nclose\n'
        fi
        if want mode-psk; then
            printf 'textmode PSK31\nwait 2000\nfreq 14.0695\nwait 15000\ntextclear\n'
            echo "pskfeed +6 CQ CQ CQ de OH2XYZ OH2XYZ OH2XYZ pse k"
            printf 'wait 14000\nshot mode-psk\ntextmode RTTY\nwait 2000\n'
        fi
        # Roadmap 468: JS8 on the Digi tab, its demo rows (js8demo).
        if want tab-js8; then
            printf 'textmode JS8\nwait 2000\nfreq 7.078\nwait 8000\njs8demo\nwait 2000\n'
            printf 'drawer RTTY\nwait 1500\nscroll 0\nwait 800\nshot tab-js8\nclose\ntextmode RTTY\nwait 2000\n'
        fi
        printf 'freq 14.074\nmode DIGU\nwait 3000\n'
    } | plan modes 440x956 "${src[@]}"
fi

# Spot colours By my log (roadmap 555) with settings and a log of its own: a
# few made-up contacts on 20 m, some more on 40 m only, one on 20 m in CW
# only, and test spots, which are taken off the radio at the end. Receive only.
if want "${spot_colour_shots[@]}"; then
    CS="$TMP/spots-home"
    mkdir -p "$CS/.config/OksaSDR" "$CS/.local/share" "$CS/Documents/OksaSDR"
    if [ "$DRY" = 0 ]; then
        if [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
            cp "$HOME/.config/OksaSDR/AetherSDR.db" "$CS/.config/OksaSDR/"
            # The spots and the alerts as the app starts, so every test spot
            # shows and none of them raises an alert.
            python3 -c "import sqlite3, sys; db = sqlite3.connect(sys.argv[1]); db.execute(\"delete from app_settings where key like 'MobileSpot%' or key like 'MobileAlert%'\"); db.commit()" \
                "$CS/.config/OksaSDR/AetherSDR.db"
        fi
        {
            echo 'Made up for a picture<ADIF_VER:5>3.1.4<EOH>'
            for c in K1ABC,20m DL1ABC,20m G3ABC,20m SM5ABC,20m F5ABC,20m JA1ABC,40m PY2ABC,40m ZS6ABC,40m ZL3ABC,20m,CW; do
                IFS=, read -r call band mode <<< "$c,SSB"; mode="${mode%%,*}"
                echo "<CALL:${#call}>$call<QSO_DATE:8>20261101<TIME_ON:6>120000<BAND:3>$band<MODE:${#mode}>$mode<EOR>"
            done
        } > "$CS/Documents/OksaSDR/oksasdr-log.adi"
    fi
    {
        printf 'ready\nwait 1000\nmode USB\nfreq 14.225\nwait 1500\nspan 120\nwait 1000\n'
        printf 'popup radioSetup\nwait 800\nclick setupTab12\nwait 1200\nshowname spotColours_log\ntapname spotColours_log\nwait 500\n'
        printf 'showname spotDxccColour_other\nwait 500\n'
        if want setup-spot-colours; then echo 'shot setup-spot-colours'; fi
        printf 'close\nwait 500\nspottest clear\n'
        # The colour as each source gives it.
        t='#D2B48C'
        for s in VK9XY,14.181,DXCluster,$t DL1ABC,14.190,DXCluster,$t JA1ABC,14.200,DXCluster,$t K1ABC,14.210,POTA,#FFFF00 \
                 PY2ABC,14.220,DXCluster,$t G3ABC,14.232,DXCluster,$t SM5ABC,14.241,WWFF,#66FF66 \
                 ZL2ABC,14.250,POTA,#FFFF00 F5ABC,14.260,DXCluster,$t ZS6ABC,14.269,DXCluster,$t; do
            IFS=, read -r call mhz source colour <<<"$s"
            echo "spottest spot=$call,$mhz,OH2BH,$source,SSB,test,$colour"
        done
        printf 'wait 1500\nshot spots-by-log\nspottest clear\nwait 800\nfreq 14.074\nmode DIGU\nwait 2000\n'
    } | HOME="$CS" XDG_CONFIG_HOME="$CS/.config" XDG_DATA_HOME="$CS/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan spot-colours 1366x1024 "${src[@]}"
fi

# SSTV (roadmap 327) in settings and a folder of its own, so the run keeps
# nothing in this machine's SSTV folder and its Send slots: a Robot 36 test
# card coming in on 14.230 USB (fed to the decoder, nothing on the air), and
# the Send slots with two pictures made here, which also stand in the kept
# strip as sent ones.
if want "${sstv_shots[@]}"; then
    SH="$TMP/sstv-home"
    mkdir -p "$SH/.config/OksaSDR" "$SH/.local/share" "$SH/Documents/OksaSDR/SSTV"
    if [ "$DRY" = 0 ]; then
        if [ -f "$HOME/.config/OksaSDR/AetherSDR.db" ]; then
            cp "$HOME/.config/OksaSDR/AetherSDR.db" "$SH/.config/OksaSDR/"
        fi
        magick -size 320x256 gradient:'#123a6b'-'#2a7fd4' -gravity center -fill white -font Liberation-Sans-Bold \
            -pointsize 72 -annotate +0-20 'CQ' -pointsize 30 -annotate +0+50 'SSTV' "$TMP/slot-cq.png"
        magick -size 320x256 gradient:'#5b1f0f'-'#d46a2a' -gravity center -fill white -font Liberation-Sans-Bold \
            -pointsize 72 -annotate +0-20 '73' -pointsize 30 -annotate +0+50 'TNX QSO' "$TMP/slot-73.png"
        cp "$TMP/slot-cq.png" "$SH/Documents/OksaSDR/SSTV/20261206-141200_14.230_M1_tx.png"
        cp "$TMP/slot-73.png" "$SH/Documents/OksaSDR/SSTV/20261206-142500_14.230_M1_tx.png"
    fi
    {
        printf 'ready\nwait 20000\nfreq 14.230\nwait 2000\nmode USB\nwait 2000\ntextmode SSTV\nwait 1500\n'
        printf 'drawer RTTY\nwait 1500\nscroll 0\nsstvfeed R36\nwait 25000\n'
        if want mode-sstv; then echo "shot mode-sstv"; fi
        if want sstv-send; then
            printf 'sstvslot 1 %s CQ\nsstvslot 2 %s 73\nwait 800\nscroll 600\nwait 1200\nshot sstv-send\n' "$TMP/slot-cq.png" "$TMP/slot-73.png"
        fi
        printf 'close\nwait 800\ntextmode RTTY\nwait 1500\nfreq 14.074\nmode DIGU\nwait 3000\n'
    } | HOME="$SH" XDG_CONFIG_HOME="$SH/.config" XDG_DATA_HOME="$SH/.local/share" \
        DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent/bus" plan sstv 440x956 "${src[@]}"
fi

# The Amp tab (with Control on), its confirmation, Radio Setup › Amp and
# Transmit's TX band settings, and the meters with the amplifier's
# readings, against a stand-in RF2K-S (rf2k-mock.py, transmitting, antennas
# 1-3 set up, on this computer's own network address and the API's port
# 8080, so the address reads as an amplifier's would). Nothing is sent to
# it and nothing is keyed (the confirmations, Tune's too, are cancelled);
# the meters get their choices back and the app forgets the amplifier after.
if want "${amp_shots[@]}" && [ "$DRY" = 0 ]; then
    lan="$(ip -4 route get 1.1.1.1 2>/dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p')"
    python3 "$ROOT/mobile/tools/rf2k-mock.py" --bind "${lan:-127.0.0.1}" --port 8080 --keyed --operate \
        --antennas 1,2,3 --name Shack >"$TMP/rf2k-mock.log" 2>&1 &
    mock=$!
    sleep 1
    if ! kill -0 "$mock" 2>/dev/null; then
        echo "  the RF2K-S stand-in did not start (port 8080 taken?): $(tail -1 "$TMP/rf2k-mock.log")" >&2
    fi
fi
if want "${amp_shots[@]}"; then
    {
        printf 'ready\namp %s\nwait 4000\n' "${lan:-127.0.0.1}"
        # Control on, as the user turns it on (the Amp tab's rows need it).
        printf 'popup radioSetup\nwait 800\nclick setupTab7\nwait 1500\ntapname ampControlOn\nwait 1000\n'
        if want setup-amp; then printf 'shot setup-amp\n'; fi
        if want setup-txband; then printf 'click setupTab1\nwait 1500\nshowname txBandHwAlcOn\nwait 800\nshot setup-txband\n'; fi
        # The radio's receiver: calibration, reference and filters (shown).
        if want setup-rx; then printf 'click setupTab4\nwait 2000\nshot setup-rx\n'; fi
        # Its KiwiSDR receivers (roadmap 50): one made-up receiver saved for
        # the picture and taken out again; nothing connects.
        if want setup-kiwi; then printf 'click setupTab4\nwait 1500\nkiwiadd example kiwi.example.org:8073\nscroll 6000\nwait 800\nshot setup-kiwi\nkiwiremove example\nscroll 0\n'; fi
        # The radio's own USB cables, as they are (only shown, nothing set).
        if want setup-usb; then printf 'click setupTab8\nwait 2000\nshot setup-usb\n'; fi
        printf 'close\nwait 600\n'
        if want tab-amp amp-controls amp-confirm amp-tune; then printf 'drawer Amp\nwait 1500\nscroll 0\nwait 800\n'; fi
        if want tab-amp; then printf 'shot tab-amp\n'; fi
        if want amp-controls amp-confirm amp-tune; then printf 'showname ampReset\nwait 800\n'; fi
        if want amp-controls; then printf 'shot amp-controls\n'; fi
        if want amp-confirm; then printf 'tapname ampAntenna2\nwait 1000\nshot amp-confirm\ntapname ampConfirmNo\nwait 600\n'; fi
        if want amp-tune; then printf 'tapname ampTune\nwait 1000\nshot amp-tune\ntapname ampConfirmNo\nwait 600\n'; fi
        if want tab-amp amp-controls amp-confirm amp-tune; then printf 'close\nwait 600\n'; fi
        if want meter-amp; then
            # Amp power at the right and amp SWR at the left in transmit,
            # shown with the transmit preview; then the radio's Power and
            # SWR back, as the other pictures have them.
            printf 'tapname meterRight\nwait 800\ntapname meterKindAmppowerTx\nwait 400\nclose\nwait 500\n'
            printf 'tapname meterLeft\nwait 800\ntapname meterKindAmpSWRTx\nwait 400\nclose\nwait 500\n'
            printf 'preview-tx on\nwait 2000\nshot meter-amp\npreview-tx off\nwait 800\n'
            printf 'tapname meterRight\nwait 800\ntapname meterKindPowerTx\nwait 400\nclose\nwait 500\n'
            printf 'tapname meterLeft\nwait 800\ntapname meterKindSWRTx\nwait 400\nclose\nwait 500\n'
        fi
        printf 'amp off\nwait 1000\n'
    } | plan amp 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$mock" 2>/dev/null || true
        wait "$mock" 2>/dev/null || true
        # Nothing sent: the stand-in counts any request that would change it.
        tail -1 "$TMP/rf2k-mock.log" | sed 's/^/  RF2K-S stand-in: /'
    fi
fi

# The Amp tab with an Elecraft KPA1500 against a stand-in (kpa1500-mock.py,
# keyed, on this computer's own network address and the amplifier's port
# 1500, read over its UDP server as the app reads a real one); then Control
# on, as the user turns it on, for its control rows (its TCP link opens,
# nothing is sent). The stand-in counts any command it gets: none. The app
# forgets the amplifier (and Control with it) after.
if want "${kpa_shots[@]}" && [ "$DRY" = 0 ]; then
    klan="$(ip -4 route get 1.1.1.1 2>/dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p')"
    klan="${klan:-127.0.0.1}"
    python3 "$ROOT/mobile/tools/kpa1500-mock.py" --bind "$klan" --port 1500 --keyed >"$TMP/kpa-mock.log" 2>&1 &
    kpamock=$!
    sleep 1
    if ! kill -0 "$kpamock" 2>/dev/null; then
        echo "  the KPA1500 stand-in did not start (port 1500 taken?): $(tail -1 "$TMP/kpa-mock.log")" >&2
    fi
fi
if want "${kpa_shots[@]}"; then
    {
        printf 'ready\nkpa %s:1500\nwait 4000\n' "${klan:-127.0.0.1}"
        if want tab-kpa; then printf 'drawer Amp\nwait 1500\nscroll 0\nwait 800\nshot tab-kpa\nclose\nwait 600\n'; fi
        if want kpa-controls; then
            printf 'popup radioSetup\nwait 800\nclick setupTab7\nwait 1500\ntapname kpaControlOn\nwait 3000\nclose\nwait 600\n'
            printf 'drawer Amp\nwait 1500\nscroll -14\nwait 800\nshot kpa-controls\nclose\nwait 600\n'
        fi
        printf 'kpa off\nwait 1000\n'
    } | plan kpa 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$kpamock" 2>/dev/null || true
        wait "$kpamock" 2>/dev/null || true
        tail -1 "$TMP/kpa-mock.log" | sed 's/^/  KPA1500 stand-in: /'
    fi
fi

# The Amp tab with an Elecraft KPA500 and KAT500 against stand-ins
# (elecraft-mock.py, with readings as while transmitting, each on a raw TCP
# port of its own as a serial bridge gives them), Control on for both as the
# user turns it on; nothing is sent that changes them. The app forgets them
# (and Control with them) after.
if want "${elecraft_shots[@]}" && [ "$DRY" = 0 ]; then
    python3 "$ROOT/mobile/tools/elecraft-mock.py" --host 127.0.0.1 --kpa500 12100 --kat500 12101 --keyed \
        >"$TMP/elecraft-mock.log" 2>&1 </dev/null &
    elmock=$!
    sleep 1
fi
if want "${elecraft_shots[@]}"; then
    {
        printf 'ready\nkpa500 127.0.0.1:12100\nkat500 127.0.0.1:12101\nkpa500 control on\nkat500 control on\nwait 5000\n'
        if want tab-kpa500; then printf 'drawer Amp\nwait 1500\nscroll 0\nwait 800\nshot tab-kpa500\nclose\nwait 600\n'; fi
        # The KPA500's Power and Mode in the middle; the KAT500's controls
        # from its Power row down.
        if want kpa500-controls; then printf 'drawer Amp\nwait 1500\nscroll 0\nwait 500\nshowname ampOperateButton\nwait 800\nshot kpa500-controls\nclose\nwait 600\n'; fi
        if want kat500-controls; then printf 'drawer Amp\nwait 1500\nscroll -60\nwait 800\nshot kat500-controls\nclose\nwait 600\n'; fi
        if want setup-elecraft; then
            printf 'popup radioSetup\nwait 800\nclick setupTab7\nwait 1500\nscroll -14\nwait 800\nshot setup-elecraft\nclose\nwait 600\n'
        fi
        printf 'kpa500 off\nkat500 off\nwait 1000\n'
    } | plan elecraft 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$elmock" 2>/dev/null || true
        wait "$elmock" 2>/dev/null || true
        # grep -c exits 1 on none, the expected count (pipefail).
        { command grep -c -E 'OPERATE|STANDBY|band [0-9]|fan minimum|ANT [0-9]|mode [AMB]|bypass|cleared|tuning' "$TMP/elecraft-mock.log" || true; } \
            | sed 's/^/  Elecraft stand-ins: changes asked: /'
    fi
fi

# Radio Setup › MIDI against a stand-in CTR2-MIDI (ctr2-mock, an ALSA virtual
# MIDI port on this computer), chosen as the user chooses it; nothing is
# learned and the stand-in sends nothing. The functions shown are this
# computer's own MIDI bindings (~/.config/OksaSDR/midi.settings on Linux).
if want "${midi_shots[@]}" && [ "$DRY" = 0 ]; then
    if [ ! -x "$ROOT/build-mobile/ctr2-mock" ]; then
        g++ -O2 -D__LINUX_ALSA__ -I"$ROOT/third_party/rtmidi" "$ROOT/mobile/tools/ctr2-mock.cpp" \
            "$ROOT/third_party/rtmidi/RtMidi.cpp" -lasound -lpthread -o "$ROOT/build-mobile/ctr2-mock" 2>/dev/null
    fi
    "$ROOT/build-mobile/ctr2-mock" sleep:240000 >"$TMP/ctr2-mock.log" 2>&1 &
    ctr2=$!
    sleep 1
fi
if want "${midi_shots[@]}"; then
    printf 'ready\npopup radioSetup\nwait 800\nclick setupTab9\nwait 1500\ntapname midiPort_CTR2MIDI\nwait 1500\nshot setup-midi\n' \
        | plan midi 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$ctr2" 2>/dev/null || true
        wait "$ctr2" 2>/dev/null || true
    fi
fi

# Setup › Logging (roadmap 95): the logbooks and accounts the Log tab had.
# The logbook address shown is the manual's example, not this machine's own
# (typed over, never saved: the field is saved only by its Save).
if want "${logging_shots[@]}"; then
    bs="$(printf '\\b%.0s' $(seq 60))"
    printf 'ready\npopup radioSetup\nwait 800\nclick setupTab10\nwait 1500\ntapname onlineLogUrl\nwait 500\nkeys %s\nkeys https://log.example.com/index.php\nwait 800\nshot setup-logging\nshowname contestOn\nwait 800\ntapname contestOn\nwait 1200\nshot setup-contest\ntapname contestOff\nwait 800\nkeys <Esc>\n' "$bs" \
        | plan logging 440x956 "${src[@]}"
fi

# The Amp tab with a 4O3A Power Genius XL and Tuner Genius XL: the radio's
# device status stood in for by the render tool (radiostatus), the devices'
# direct links by genius-mock.py on this machine. Nothing reaches a device
# and nothing is keyed; control stays off, so no button can send.
if want tab-genius; then
    glan="$(ip -4 route get 1.1.1.1 2>/dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p')"
    glan="${glan:-127.0.0.1}"
    if [ "$DRY" = 0 ]; then
        python3 "$ROOT/mobile/tools/genius-mock.py" --bind "$glan" >"$TMP/genius-mock.log" 2>&1 &
        gmock=$!
        sleep 1
    fi
    printf 'ready
wait 2000
%s
%s
wait 4000
drawer Amp
wait 2500
scroll 0
wait 800
shot tab-genius
close
wait 600
' \
        "radiostatus amplifier 0x00000001 model=PowerGeniusXL ip=$glan serial_num=MOCK ant=ANT1:PORTA,ANT2:NONE state=STANDBY" \
        "radiostatus amplifier 0x00000002 model=TunerGeniusXL ip=$glan serial_num=MOCKT operate=1 bypass=0 tuning=0 relayC1=44 relayL=12 relayC2=8 antA=0 one_by_three=1 ant=ANT1,ANT2" \
        | plan genius 440x956 "${src[@]}"
    if [ "$DRY" = 0 ]; then
        kill "$gmock" 2>/dev/null || true
        wait "$gmock" 2>/dev/null || true
    fi
fi

# Situations (they change this app's slice and put it back: CW, then
# DIGU again; RADE and FT8 restore what they found, 14.074 DIGU).
if want cw-paddles; then
    printf 'ready\nmode CW\nwait 25000\nshot cw-paddles\nmode DIGU\nwait 2000\n' \
        | plan cw-paddles 440x956 "${src[@]}" --cw-paddles on
fi
# The Macros panel in CW (the CW memories), opened by its button and closed
# again; nothing is sent.
if want macros; then
    printf 'ready\nmode CW\nwait 6000\ntapname macrosButton\nwait 1500\nshot macros\ntapname macrosButton\nwait 600\nmode DIGU\nwait 2000\n' \
        | plan macros 440x956 "${src[@]}"
fi
# The Prof tab's App setups (roadmap 17), scrolled to them; nothing saved.
if want app-setups; then
    printf 'ready\ndrawer Profiles\nwait 1500\nscroll 2000\nwait 1000\nshot app-setups\nclose\nwait 600\n' \
        | plan app-setups 440x956 "${src[@]}"
fi
# RADE on 14.236, receive only (nothing is keyed), and off again: RADE off puts
# the slice back as it was.
if want rade-on; then
    printf 'ready\nwait 4000\nfreq 14.236\nmode USB\nwait 2000\nrade on\nwait %s\nshot rade-on\nrade off\nwait 2000\nmode USB\nfreq 14.250\nwait 1500\n' "$FILL" \
        | plan rade-on 440x956 "${src[@]}"
fi
# The test ends its run: FT8 put back at 53 s (not 40 s: the test reads a "40"
# as 40 m). The run's log says what it restored.
shot ft8-running 440x956 "${src[@]}" --ft8-test 45
if want ft8-running && [ "$DRY" = 0 ]; then
    command grep -h "ft8-test: restored" "$TMP/ft8-running.log" | sed 's/^/  /' \
        || echo "  ft8-running: no restore line in its log: check the slice" >&2
fi
# FT8 with real decodes on 40 m (it has them day and night), receive only.
# List only on a phone (roadmap 169): the drawer at full height, Scroll ›
# List only, Decode, two slots of decodes; then Decode off under More, the
# whole tab again and 14.074 back. And a tablet with the drawer at the side
# while FT8 hides PTT: the drawer to the window's bottom, the row's buttons
# left of it.
if want ft8-list-only; then
    printf 'ready\nwait 8000\nfreq 7.074\nwait 1500\ndrawer Digi\nwait 1200\ntapname fullControls\nwait 800\nshowname digiScrollList\ntapname digiScrollList\nwait 800\ntapname digiDecode\nwait 36000\nshot ft8-list-only\ntapname digiMore\nwait 800\ntapname digiDecode\nwait 1000\nshowname digiScrollTab\ntapname digiScrollTab\nwait 800\nclose\nwait 600\nfreq 14.074\nwait 1500\nslices\n' \
        | plan ft8-list-only 440x956 "${src[@]}"
fi
if want ft8-tablet; then
    printf 'ready\nwait 8000\nfreq 7.074\nwait 1500\ndrawer Digi\nwait 1200\ntapname digiDecode\nwait 36000\nshot ft8-tablet\ntapname digiDecode\nwait 1000\nclose\nwait 600\nfreq 14.074\nwait 1500\nslices\n' \
        | plan ft8-tablet 1366x1024 "${src[@]}"
fi
# The calls pad with names and notes (roadmap 257): calls nobody has.
if want calls-pad; then
    printf 'ready\ntxblock on\nfreq 14.200\nmode USB\ncallspad on {"calls":[{"c":"OH1ABC","nc":true,"lg":true,"n":"Matti, new antenna"},{"c":"OH2XYZ","n":"Liisa, ask about 6 m"},{"c":"SM0AAA","n":""},{"c":"LA1AAA","n":"Kari, leaves at 21"}],"cur":1}\nwait %s\ntaptext OH2XYZ\nwait 1500\nshot calls-pad\nclose\ncallspad off\nmode USB\nfreq 14.250\nwait 1500\n' "$FILL" \
        | plan calls-pad 440x956 "${src[@]}"
fi
# The microphone's sliders for RADE (roadmap 571), with something set.
if want rade-microphone; then
    printf 'ready\ntxblock on\nradevoice 120 -3 2\ndrawer FreeDV\nwait 1500\ntapname radeVoiceChange\nwait 1500\nshot rade-microphone\nradevoice 0 0 0\nwait 500\n' \
        | plan rade-microphone 440x956 "${src[@]}"
fi
# The CW tuning indicator (roadmap 238) on a steady signal (the time station
# CHU's carrier unless CWFREQ gives another, in MHz): on it, and 27 Hz above
# it, one over the other; receive only.
if want cw-tuning; then
    f="${CWFREQ:-7.335}"
    printf 'ready\ntxblock on\ncwtune on\nmode CW\nfreq %s\nwait %s\nshot cw-tuning-on\nfreq %s\nwait 4000\nshot cw-tuning-off\ncwtune off\nmode USB\nfreq 14.250\nwait 1500\n' \
        "$f" "$FILL" "$(LC_ALL=C awk -v f="$f" 'BEGIN { printf "%.6f", f + 0.000027 }')" \
        | plan cw-tuning 1366x1024 "${src[@]}"
    if [ "$DRY" = 0 ] && [ -f "$TMP/cw-tuning-on.png" ] && [ -f "$TMP/cw-tuning-off.png" ]; then
        magick \( "$TMP/cw-tuning-on.png" -crop 1366x104+0+40 +repage \) \( -size 1366x10 xc:'#3a4654' \) \
            \( "$TMP/cw-tuning-off.png" -crop 1366x104+0+40 +repage \) -append "$TMP/cw-tuning.png"
    fi
fi
if want setup-ptt-button; then
    printf 'ready\npopup radioSetup:1\nwait 1500\nshot setup-ptt-button\nclose\nwait 500\n' \
        | plan setup-ptt-button 440x956 "${src[@]}"
fi
# The station's card (roadmap 534): a CQ put on the list by the plan (W1AW, the
# ARRL's own station), pressed and held. Nothing is sent: transmit is blocked.
if want ft8-card; then
    printf 'ready\nwait 8000\ntxblock on\ndrawer Digi\nwait 1200\ntapname digiDecode\nwait 800\ndigiheard 1487 -12 0 CQ W1AW FN31\nwait 300\nholdname digiRow@CQ_W1AW_FN31\nwait 4000\nshot ft8-card\ntap 5,5\nwait 600\ntapname digiDecode\nwait 1000\nclose\nwait 600\ntxblock off\nfreq 14.074\nwait 1500\nslices\n' \
        | plan ft8-card 440x956 "${src[@]}"
fi
if want ft8-list-only ft8-tablet && [ "$DRY" = 0 ]; then
    command grep -h "shot-plan: slice" "$TMP"/ft8-list-only.log "$TMP"/ft8-tablet.log 2>/dev/null | tail -n 2 | sed 's/^/  left: /'
fi

# PTT's places side by side: Left, Wide, Right, Hidden (the page's foot).
if want ptt-place && [ "$DRY" = 0 ] && [ -f "$TMP/ptt-place-left.png" ] && [ -f "$TMP/ptt-place-wide.png" ] \
    && [ -f "$TMP/ptt-place-right.png" ] && [ -f "$TMP/ptt-place-hidden.png" ]; then
    magick \( "$TMP/ptt-place-left.png" -crop 440x300+0+656 +repage \) \( -size 8x300 xc:'#0b0f14' \) \
        \( "$TMP/ptt-place-wide.png" -crop 440x300+0+656 +repage \) \( -size 8x300 xc:'#0b0f14' \) \
        \( "$TMP/ptt-place-right.png" -crop 440x300+0+656 +repage \) \( -size 8x300 xc:'#0b0f14' \) \
        \( "$TMP/ptt-place-hidden.png" -crop 440x300+0+656 +repage \) +append "$TMP/ptt-place.png"
    # Under them, Wide on its side: the page's one row, PTT in its middle.
    if [ -f "$TMP/ptt-place-wide-side.png" ]; then
        magick "$TMP/ptt-place.png" \( -size 1784x8 xc:'#0b0f14' \) \
            \( "$TMP/ptt-place-wide-side.png" -crop 956x70+0+370 +repage -background '#0b0f14' -gravity center -extent 1784x70 \) \
            -append "$TMP/ptt-place.png"
    fi
fi
jpg ptt-place
jpg calls-pad 440x470+0+0
jpg rade-microphone 440x490+0+466
jpg cw-tuning "" 1000x
jpg setup-ptt-button 440x560+0+60
jpg connect "" 900x
jpg station-buttons 440x480+0+0
jpg rotator 440x760+0+0 520x
jpg setup-otherflex 418x196+11+714 330x
jpg meter-all 1366x146+0+150 1100x
jpg overview "" 1100x
jpg layout-edit "" 1100x
jpg layout-own "" 1100x
jpg freedv-stations 525x904+841+0
jpg layout-kx3 "" 1100x
jpg look-real "" 1100x
jpg look-real-maestro "" 1100x
jpg look-real-kx3 "" 1100x
jpg look-real-kx3plain "" 1100x
jpg controls-detached "" 1100x
jpg background-picture "" 1100x
jpg theme-light "" 1100x
jpg phone-portrait
jpg big-buttons "" 330x
jpg big-buttons-log "" 330x
jpg big-buttons-knob "" 330x
jpg phone-landscape
jpg phone-landscape-bs
if [ -f "$TMP/overview.png" ]; then
    cp "$TMP/overview.png" "$TMP/infopanel.png"
    cp "$TMP/overview.png" "$TMP/slicerow.png"
    cp "$TMP/overview.png" "$TMP/spectrum.png"
fi
jpg infopanel 500x95+485+45
jpg slicerow 985x140+0+205
jpg spectrum 985x600+0+340 800x
jpg filter 620x497+470+40
jpg agc 560x545+470+40
jpg antenna 620x270+470+40
jpg mode 520x230+320+40
jpg meter 380x730+0+200
jpg step 340x260+505+50
jpg volume 440x300+495+125
jpg split 520x240+470+40
jpg ipad-portrait "" 600x
jpg pans-several "" 1100x
jpg phone-menu 440x230+0+0
jpg bandchooser "" 700x
jpg cw-paddles 440x200+0+756
jpg macros 440x456+0+500
jpg app-setups 440x236+0+636
jpg rade-on 440x620+0+0
jpg ft8-running "" 330x
jpg ft8-list-only "" 330x
jpg ft8-tablet "" 1100x
jpg ft8-card "" 330x
jpg tx-meters 985x140+0+200
jpg frequency 700x720+333+150 500x
jpg noslice 985x600+0+340 800x
jpg network 460x600+448+212
jpg setup 640x600+363+50
jpg setup-app 640x600+363+50
jpg setup-spots 640x600+363+50
jpg setup-spot-feeds 640x700+363+50
jpg setup-spot-colours 640x620+363+50
jpg spots-by-log 1366x225+0+290 1100x
jpg setup-ftx 640x600+363+50
jpg setup-ftx-colours 640x600+363+50
jpg setup-alert 640x940+363+50 520x
jpg setup-phonecw 640x600+363+50
jpg setup-transmit 640x600+363+50
jpg spot-alert "" 1000x
jpg tnf 967x492+13+354 800x
jpg memory-edit 440x380+0+280
# Its buttons only: the log lines below them are the radio's own.
jpg log-page 418x156+11+110
for t in "${tabs[@]}"; do
    jpg "tab-$t" 440x520+0+436
done
for m in usb cw am fm rtty psk sstv; do
    jpg "mode-$m" "" 330x
done
jpg tab-js8 440x520+0+436
jpg ft8-hound 440x520+0+436
jpg park-spots "" 330x
jpg tab-amp 440x520+0+436
jpg tab-genius 440x520+0+436
jpg tab-kpa 440x520+0+436
jpg kpa-controls 440x520+0+436
jpg tab-kpa500 440x520+0+436
jpg kpa500-controls 440x520+0+436
jpg kat500-controls 440x520+0+436
jpg setup-elecraft 418x825+11+40 330x
jpg setup-amp 418x700+11+40 330x
jpg setup-txband 418x700+11+40 330x
jpg setup-rx 418x825+11+40 330x
jpg setup-watch 418x262+11+530 330x
jpg setup-kiwi 418x862+11+40 330x
jpg setup-usb 418x700+11+40 330x
jpg setup-midi 418x825+11+40 330x
jpg setup-logging 418x825+11+40 330x
jpg setup-contest 418x825+11+40 330x
jpg amp-controls 440x520+0+436
jpg amp-confirm 440x420+0+395
jpg amp-tune 440x432+0+383
jpg meter-amp 440x100+0+208
jpg rtty-panel 440x440+0+172
jpg digi-operating 440x332+0+536
jpg sstv-send 440x288+0+590
jpg fm-tx 440x160+0+532
jpg tx-lock 440x110+0+596
jpg what-does-this-do "" 330x
if [ "$missing" = 1 ]; then
    echo "Some pictures are missing (above): their old files are kept." >&2
    exit 1
fi
echo "Updated $OUT${ONLY:+ ($ONLY)}"
