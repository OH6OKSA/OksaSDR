# OksaSDR: the mobile client (`mobile/`)

OksaSDR is a client for iPhone, iPad, Mac (Apple silicon), Android, Linux and
Windows that links `libaethercore` in-process and talks to the radio directly, with
no PC, `aetherd` or SmartSDR in between. It is configured only when
`AETHER_MOBILE` is ON (see `BUILD-OPTIONS.md`).

Status: beta, on TestFlight (iPhone, iPad, Mac) and in GitHub Releases
(Android, Linux and a Windows preview). What it does is in the [README](../README.md) and the
[user manual](../docs/mobile/MANUAL.md); what changed and what comes next is
in the [roadmap](ROADMAP.md) (what is done: [ROADMAP-DONE.md](ROADMAP-DONE.md)). Privacy policy: [PRIVACY.md](PRIVACY.md).

The code: `src/MobileEngine*.cpp` composes the engine for the QML pages
(radio, slices, audio, transmit, FT8 / FT4, RADE, the log, FreeDV
Reporter), `src/SpectrumItem` and the 3D surface draw the display, and
`qml/` holds the tablet and phone pages, the controls drawer and its tabs.
`ios/` and `android/` carry the platform code and packaging; `linux/` the
Linux desktop's entry and icon for its AppImage (roadmap 91, built by
`.github/workflows/mobile-linux.yml`).

## Develop on Linux or macOS

```bash
scripts/setup/setup-qt.sh            # pinned Qt, includes Qt Quick
cmake -B build-mobile -DAETHER_MOBILE=ON
cmake --build build-mobile --target aether-mobile --parallel
build-mobile/mobile/OksaSDR --demo
```

The `--demo` option connects to the simulator as soon as it is listed;
`--connect IP` connects to a real radio. Add `--screenshot out.png` to save
the window after a delay and quit, which also works with
`QT_QPA_PLATFORM=offscreen` (the 3D view needs a GPU and stays blank
there). `--help` lists the development options (layouts, popups, drawer
tabs, receive-only tests and the transmit tests, which key the radio).

On Linux the app keeps its settings in `~/.config/OksaSDR`, apart from
upstream AetherSDR's `~/.config/AetherSDR`, and its passwords and sign-ins
in the desktop's keyring (Secret Service) when qtkeychain is found
(`scripts/setup/setup-qtkeychain.sh`); without it, in a file only you can
read.

## README screenshots

`mobile/tools/update-screenshots.sh [RADIO_IP]` builds the app and renders
the README's iPad mini portrait and iPhone portrait and landscape shots
(`docs/mobile/*.jpg`), plus the LSB passband from the demo radio;
`mobile/tools/update-manual-screenshots.sh [RADIO_IP]` renders the
manual's (`docs/mobile/manual/*.jpg`), most of them with `--shot-plan`
(`src/ShotPlan.h`): one run per window size connects once, lets the display
fill and then opens each chooser, takes it and closes it, so the whole set
takes about 15 minutes against a remote radio instead of 45 s a picture.
`--only NAME,...` renders just the pictures that changed (names as the
files; `--list` prints them, `--dry-run` shows the runs and plans), a
minute or two each. Runs that move this app's slice or the TX slice (the
modes, CW paddles, RADE, FT8) put them back, and their logs say so. The
iPad landscape and Android pictures are taken on the devices (the developer
link below). Run them with every user-interface change and commit the
images with it.

## Keeping GitHub up to date

What GitHub shows (README, manual, tester guide, roadmap, TestFlight notes,
Android releases) is checked and partly published automatically:

- `mobile/tools/update-docs.sh RADIO_IP [--only NAME,...] [--sweep NEW_DIR
  --baseline OLD_DIR]` refreshes the README and manual screenshots against
  the radio (receive only), then runs the check below. `--sweep` runs the
  layout sweep (`render-sweep.py`, every window size) and compares it with
  the previous build's (`layout-diff.py`) first, once, before the
  screenshot runs; a changed layout decision stops it there.
- `mobile/tools/docs-check.py` checks the unpushed commits: an app change
  needs new `mobile/TESTFLIGHT_WHATS_NEW.txt` and a `mobile/ROADMAP.md`
  update; a UI change (`mobile/qml`) needs `docs/mobile/MANUAL.md` and new
  screenshots. The notes must fit 4000 characters in English; every link,
  image and anchor in the docs must resolve; no old repository names,
  phone numbers or serial numbers. A rule that does not apply is waived
  with a commit trailer that says why, e.g. `Manual: unchanged (internal
  fix)` (also `Screenshots:`, `Roadmap:`, `Notes:`).
- `mobile/tools/classic-check.sh` keeps Classic, the screen every user has,
  as it is while options are added: it sweeps the last release's page
  (the newest `android-beta-N` tag, built once and kept in
  `~/.cache/oksasdr-baselines`) and the tree's against the radio at every
  window size, compares the layouts (`layout-diff.py`) and makes a
  difference mask of each size (only the live display may differ). After
  looking, `--approve "what differs and why"` records the verdict.
- The pre-push hook runs the docs check for mobile/** and android/**
  branches, and refuses a push whose commits change `mobile/qml` or
  `mobile/src` until classic-check has been approved for that exact UI.
  Turn it on once per clone: `git config core.hooksPath mobile/tools/githooks`.
- `.github/workflows/mobile-docs.yml` runs the same check on GitHub for
  every push; a red mark there names the stale doc.
- Android releases: when `mobile/android/release.env` names a tag that is not
  on GitHub yet, the Android build of `mobile/oksasdr` publishes the
  release-signed APK as that release, marked Latest (so `releases/latest`
  is always the newest version), with `mobile/android/RELEASE_NOTES.md` as the
  page's text: the download links first, then that beta's own notes. The
  notes of the beta before move into `mobile/android/RELEASE_HISTORY.md`,
  so the files are never far down the page.
- Preview before release: with a file `mobile/PREVIEW` in the tree, a push
  builds as usual but the iOS build goes to the internal TestFlight group
  only and the Android APK stays a run artifact (release-signed, so it
  installs over the beta with `adb install -r`). Once the own iPad and
  Android device have tested it, run the **Mobile release** workflow with
  the iOS build number and the Mobile Android run number: the same builds go
  to the TestFlight testers and the Android release. Then remove
  `mobile/PREVIEW` (that starts no build).

## iOS

`.github/workflows/mobile-ios.yml` builds the engine and the app for iOS arm64
(iPadOS / iOS 18+, also run on Macs with Apple silicon) on a GitHub-hosted
macOS runner (the xcode-27 image). No Mac is needed. A push to a `mobile/**`
branch that changes the app (engine, `mobile/src`, `mobile/qml`,
`mobile/ios`, shaders) builds it; on `mobile/oksasdr` the build is signed
and uploaded to TestFlight, and its build number is the workflow's run
number. Docs, screenshots and tools do not start a build. Without the
signing secrets the workflow uploads `OksaSDR-unsigned.ipa` as a run
artifact (sideload it with your own Apple ID if you like).

### TestFlight for your own fork

1. **Bundle ID.** In developer.apple.com → Certificates, IDs & Profiles →
   Identifiers, register an App ID such as `fi.example.aethersdr`.
2. **App record.** In App Store Connect → Apps → "+" → New App, choose
   iOS, the bundle ID from step 1 and any name and SKU.
3. **API key.** In App Store Connect → Users and Access → Integrations →
   App Store Connect API, create a key with the *App Manager* role. Note
   the Issuer ID and Key ID, and download the `.p8` file. Apple allows the
   download only once.
4. **Team ID.** Copy it from developer.apple.com → Membership details.
5. **GitHub.** In the fork, open Settings → Secrets and variables → Actions:
   - Secrets: `APPLE_TEAM_ID`, `APPSTORE_API_KEY_ID`,
     `APPSTORE_API_ISSUER_ID`, and `APPSTORE_API_KEY_P8` (paste the whole
     `.p8` file, including the BEGIN/END lines).
   - Variable: `AETHER_MOBILE_BUNDLE_ID` set to the bundle ID from step 1.

The workflow uploads only from the branch it names (`mobile/oksasdr`; change
it for your fork). After Apple finishes processing a build (usually 5–30
minutes), add testers in App Store Connect → TestFlight. Testers install
the TestFlight app and accept the invitation; each enters their own radio's
IP address in the app or signs in to SmartLink; on the radio's own network
it is listed under *On this network*. The iOS build carries Apple's Multicast
Networking entitlement (mobile/ios/OksaSDR.entitlements; the workflow signs
the archived app with it before the export, mobile/tools/ios-entitlements.sh).

## Android

`.github/workflows/mobile-android.yml` builds the arm64 APK from the same
code (Qt for Android, FFTW cross-built by `tools/build-fftw-android.sh`) on
`mobile/**` and `android/**` branches when the app changes. With the
secrets `ANDROID_KEYSTORE_B64`, `ANDROID_KEYSTORE_PASSWORD`,
`ANDROID_KEY_ALIAS` and `ANDROID_KEY_PASSWORD` the APK is release-signed;
on `mobile/oksasdr`, when `android/release.env` names a tag that is not on
GitHub yet, it is published as that release (see Keeping GitHub up to
date). The app shows the build number in brackets (`android-beta-N` shows
N). From build 271 on N is the iOS run number, so every platform shows the
same build (roadmap 525); the pre-push hook refuses another number.

## Developer link

For on-device debugging the app can stream its log to a developer PC and
take screenshots on request. It is off by default; turn it on in the app
(Log page → Developer link, enter the PC's address). On the PC run

    mobile/tools/devlink.py serve --out /some/dir
    mobile/tools/devlink.py send '{"cmd":"screenshot"}'

The app connects out to port 47100 (allow it in the PC's firewall). It
accepts only receive and display commands (screenshot, state, set on an
allow-list, tune, mode, band, zoom, drawer); nothing on the link can key
the transmitter.

A test plan of the render tool's shot-plan lines (see `src/ShotPlan.h`)
runs on the device itself, for what needs a real touch screen or screen
reader:

    mobile/tools/devlink.py plan my-test.plan [--device ios197]

Its results arrive as `shot-plan:` lines in `devlink.log` and its shots as
`plan-DEVICE-NAME.jpg` (nothing is saved on the device); `{"cmd":"planstop"}`
ends it after the line it is on (a `wait` included). Only looking,
tapping, dragging, reading, tuning and view commands are accepted (PTT,
power, amplifiers, the radio's setup and the rest are refused), and the
app blocks every transmission while a plan runs: a tap on PTT, TUNE or CQ
keys nothing, and no hold arms the transmit lock.
