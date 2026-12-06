**OksaSDR for Android and Linux — beta 136.** One app runs the whole station: the radio, FT8 / FT4, CW, RTTY, PSK, RADE, a voice keyer, the log, the spots, the amplifier and the tuner, with no WSJT-X, logging program or cluster client beside it. The same app as on the iPhone, iPad and Mac (TestFlight build 242), from the same code, built on the [AetherSDR](https://github.com/aethersdr/AetherSDR) engine.

📺 **New: a video tour of the whole app** (26 minutes, English subtitles): [youtu.be/RqsEaMzjZ30](https://youtu.be/RqsEaMzjZ30)

## Download

| For | File | To start |
|---|---|---|
| **Android** phone or tablet (Android 9 or newer, 64-bit ARM) | **[OksaSDR-android-beta136.apk](https://github.com/OH6OKSA/OksaSDR/releases/download/android-beta-136/OksaSDR-android-beta136.apk)** | Open the file on the device and allow the install. It goes over an earlier beta and keeps your settings. [Steps](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#android) |
| **Linux** desktop (x86_64; Ubuntu 22.04, Linux Mint 21 or newer) | **[OksaSDR-linux-beta136-x86_64.AppImage](https://github.com/OH6OKSA/OksaSDR/releases/download/android-beta-136/OksaSDR-linux-beta136-x86_64.AppImage)** | Allow it to run (right-click › *Properties* › *Permissions*, or `chmod +x`), then double-click it. [Steps](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#linux) |
| **iPhone, iPad, Mac** | TestFlight | [How to join the test group](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md) |

The same two files are under *Assets* at the foot of this page. The app says so itself when a newer beta is out (Setup › App › New versions).

## New in beta 136
- **Contest serial numbers** (roadmap 8; Sebastian Schumann DG5CST, after a contest: "Just the counting numbers would be fine"): `{NR}` in a CW memory or an RTTY / PSK macro sends the serial number, three digits at least (*5NN {NR}* sends *5NN 017*). Press and hold a memory: **Serial numbers** *Off* / *On*, **Next** with − / + and **Reset to 1**. While *On*, each CW, RTTY or PSK contact you log takes the number as its sent serial (ADIF STX) and the next goes up by one; the memory's button shows the number. *Off* (the default) sends nothing for `{NR}`.
- **The whole log as a list, and Send again** (roadmap 332; Christoph Steinert DM5HF): the Log tab showed the newest ten. **All contacts…** beside the count lists every contact, newest first, with a call search; a tap opens it to edit or delete with all of its fields (an old one read from the file). With a logging program set (WSJT-X UDP or Logger32), the edit dialog's **Send again** sends that contact to the program once more.
- **A tap on an FT8 / FT4 spot follows Tune / Answer** (roadmap 330; Kent Winrich K9EZ, in the 160 m contest): Setup › Spots › *A tap on a spot* now covers FT8 and FT4 too. On *Tune* such a spot is tuned and its station marked, and its CQ row waits for your tap; *Answer* (the default) calls at once as before.
- **FT8 / FT4: Skip Tx1** (roadmap 336; Dean Landis II N7VBN): answering a CQ, the first message carried your grid (WSJT-X's Tx1). Setup › FTx › **Answer a CQ with** › *Report* answers with the report at once (*W1AW OH6ABC -14*), as WSJT-X's Skip Tx1; the QSO goes on as when a station calls you. *Grid* stays the default. It works with a standard call of your own only: a nonstandard call (OH6OKSA) rides the report as a hash the other station cannot read until it has had the call in full, so its first message still sends the call (tested on the air). Hound mode keeps its own call.
- **Long decoder sessions no longer slow the app** (roadmap 328; Larry Averbeck W9FLA, whose Galaxy Tab A9 reached a full GUI thread after some 20 minutes of CW on 160 m, and **Clear** took it from 99 % to 31 %): the CW tab laid out all of its decoded text, up to 2000 letters, for each new letter, and the heard calls were worked out from all of it three times over. Now the text box holds the latest part, and the calls are read twice a second from the newest text.
- **LoTW: the confirmed DXCC count right after an update** (roadmap 329; Ranjith Unnikrishnan VU2OY: 7 too many): a logbook copy saved before beta 135 has no DXCC column, so the count fell back on the callsign. Such a copy is now read whole once, and the count follows LoTW's own entities.
- **Linux: the Ulanzi Dial** (roadmap 331): on the AppImage the dial's knob and keys reach the app as on Android, read straight from the dial, and the app keeps them for itself while its switch is on (the knob no longer turns the desktop's volume). Linux lets a program read the dial only with a udev rule, installed once: see the manual (*Ulanzi Dial*, *Linux*). Tried with a virtual dial, not yet with the real one.

## Earlier betas

What every earlier beta brought: [the release history](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/mobile/android/RELEASE_HISTORY.md). How to use each function: [the manual](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/MANUAL.md). Questions and news: [OksaSDR Users on Facebook](https://www.facebook.com/groups/1468327561855382).
