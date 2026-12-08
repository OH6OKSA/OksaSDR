**OksaSDR for Android and Linux — beta 140.** One app runs the whole station: the radio, FT8 / FT4, CW, RTTY, PSK, RADE, a voice keyer, the log, the spots, the amplifier and the tuner, with no WSJT-X, logging program or cluster client beside it. The same app as on the iPhone, iPad and Mac (TestFlight build 242), from the same code, built on the [AetherSDR](https://github.com/aethersdr/AetherSDR) engine.

📺 **A video tour of the whole app** (26 minutes, English subtitles): [youtu.be/RqsEaMzjZ30](https://youtu.be/RqsEaMzjZ30)

## Download

| For | File | To start |
|---|---|---|
| **Android** phone or tablet (Android 9 or newer, 64-bit ARM) | **[OksaSDR-android-beta140.apk](https://github.com/OH6OKSA/OksaSDR/releases/download/android-beta-140/OksaSDR-android-beta140.apk)** | Open the file on the device and allow the install. It goes over an earlier beta and keeps your settings. [Steps](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#android) |
| **Linux** desktop (x86_64; Ubuntu 22.04, Linux Mint 21 or newer) | **[OksaSDR-linux-beta140-x86_64.AppImage](https://github.com/OH6OKSA/OksaSDR/releases/download/android-beta-140/OksaSDR-linux-beta140-x86_64.AppImage)** | Allow it to run (right-click › *Properties* › *Permissions*, or `chmod +x`), then double-click it. [Steps](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#linux) |
| **iPhone, iPad, Mac** | TestFlight | [How to join the test group](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md) |

The same two files are under *Assets* at the foot of this page. The app says so itself when a newer beta is out (Setup › App › New versions).

## New in beta 140
- **PTT sends this device's microphone after Disconnect and Connect** (roadmap 348; Larry Averbeck W9FLA, with his logs): connecting again in the same run, the app switched the radio's microphone input to PC a moment before the radio had taken it in as its client, and the radio kept its own input (MIC): PTT then keyed with nothing on it, the power and SWR meters stayed at zero. The app now sends PC once more when the radio reports another input right after.
- **Refusals pop up** (roadmap 349; the user, whose FTx band buttons seemed dead): a tune the tuning lock refuses now says *Slice A's tuning lock is on: tap the padlock to tune* in the middle of the display, also over an open Controls panel; the lock stays on the radio from an earlier session. Every refusal of something you did that was only in the log shows there too: a tuning step, a USB cable setting, calibration, a DX cluster or POTA spot, an amplifier, tuner or antenna switch command, Auto AGC-T.

- **FT4 on 60 m and 2 m** (roadmap 351; Dean Landis II N7VBN): FT4's band buttons now have 60 m (5.357, the same as FT8) and 2 m (144.170), as WSJT-X's frequency list; 160 m has no FT4 there.

## New in beta 139 (out 2026-12-08; also in beta 140)
- **FT8 / FT4 follows the band's dial** (roadmap 345): on a band's FT8 frequency, **FT4** on the FTx tab moves the slice to the band's FT4 frequency and **FT8** back (40 m: 7.074 and 7.0475), as WSJT-X's frequency list does; a slice elsewhere (a DXpedition's frequency) stays, and on 160 m, 60 m and 2 m (no FT4) too.
- **FT8 / FT4 ends in LSB after the slices were made again** (roadmap 346): back from the background or after a profile the radio can give the app its slice again, and decoding then missed the slice's mode: after a band memory in LSB the TX / RX marks stayed and PTT stayed hidden. The new slice is now watched as before.

## New in beta 138 (out 2026-12-08; also in beta 140)
- **SSTV: a crash fixed** (roadmap 343; Charles Reiche N3CRT on a Pixel 9 and Jared Peck on a Galaxy S25, both Android 17, with their logs): seconds after the SSTV decoder started again, as at a band change, the app could close. A VIS start or a sync in the decoder's first moments made it read before the start of its own history; newer phones check memory in hardware and stopped the app there. It now reads only what it holds.
- **The slice buttons after a band change** (roadmap 338): for a moment a button could hold no slice and the log showed errors; it now waits for its slice.

## New in beta 137 (out 2026-12-07; everything below is in beta 140 too)
- **SSTV: pictures received and sent** (roadmap 327; Charles Reiche N3CRT: "How about a SSTV mode … load images to transmit into slots by name? mode by picklist. Auto capture and viewing."): Controls › Digi › Mode › **SSTV**. Every picture is taken by itself, its mode from the VIS code or from its lines when the start was missed: Martin, Scottie, Robot (also B/W), PD, Wraase SC-2 and Pasokon, each line placed by its own sync so a sender's slightly fast or slow sound card gives a straight picture. The pictures are kept (the newest 100) in an SSTV folder beside the log, with Share and Delete. **F1–F8** hold your pictures as the voice keyer's slots hold messages: a tap sends, a press and hold picks the picture, takes one with the **camera** (Android's own camera app; the first time it asks for the camera permission), names or clears the slot. The mode and the text on the picture (`{CALL}` is your call) are set under them, their captions saying the mode's length and the text as it will go out. **Digital max** holds the power while a picture goes, in any sideband. Tested on the air: Martin M2 pictures received from France, Robot 36 sent on 14.227 at 10 W.
- **Contest mode for every mode** (roadmap 334): Setup › Logging › **Contest**: *Contest mode* On, the contest's Cabrillo name, the **Exchange sent** (`{NR}` is the serial number), **Dupes** per band or per band and mode, **Report in the exchange** Yes / No (CWT, Field Day). The Log tab's Sent / Rcvd row then takes the exchange; every mode logs the contest and both exchanges (ADIF CONTEST_ID, STX, SRX), a dupe counts only in the log in use, and **Share the log in use as Cabrillo…** makes the Cabrillo 3.0 file. Start a contest in a log of its own (Log tab › New log…).
- **A KiwiSDR as a slice's receive antenna** (roadmap 50; Dean Landis II N7VBN and Henrik Fredskild OZ1BFM): Radio Setup › RX › **KiwiSDR receivers** keeps the receivers you use (**Find receivers…** opens the public list); the slice's RX antenna › **KIWI:** and a name plays that receiver in place of the Flex's own audio, its waterfall and S meter follow, the slice's tuning moves the Kiwi, and its audio goes quiet while you transmit. ANT1 brings the Flex back.
- **Sleep timer** (roadmap 341; Ian Gilchrist VK1HF, who falls asleep to 80 m ragchews): the speaker's panel › **Sleep** 15 / 30 / 60 / 90 min ends the session as Disconnect does when the time is up; the minutes left show beside the volume.
- **A Profiles block for own layouts** (roadmap 335; Larry Averbeck W9FLA): **+ Add › Profiles** puts a button on the screen naming the Global profile; a tap opens the Global profile list, Save as…, Save and Delete without the whole Prof tab.
- **View tab: − / + beside every slider** (roadmap 324; Larry Averbeck W9FLA, on a Galaxy Tab): drag near the value, then a tap steps it.
- **Meters name their transmit reading** (roadmap 325; Larry Averbeck W9FLA): while receiving a meter shows in small red letters what it shows on the air (SWR, PWR, ALC …).
- **DIGU / DIGL: PTT gives way whenever nothing keys by it** (roadmap 342; Dean Landis II N7VBN): with FT8 / FT4 off too; RADE keeps it, RTTY and PSK keep the row for their Macros.
- **FT8 / FT4 decoding ends when its slice changes mode** (roadmap 337; Larry Averbeck W9FLA, whose log showed the FT4 decoder running through an hour of CW).
- **Smoother tuning** (roadmap 338): each frequency step made every slice button again; on Linux the Ulanzi Dial froze in steady beats. **Lighter with an amplifier or a tuner** (roadmap 313): closed pages no longer follow its readings.
- **Linux: the sound and microphone follow the desktop's default** (roadmap 339): with *System default*, a speaker or headset that becomes the default while the app runs takes the sound.

## Earlier betas

What every earlier beta brought: [the release history](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/mobile/android/RELEASE_HISTORY.md). How to use each function: [the manual](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/MANUAL.md). Questions and news: [OksaSDR Users on Facebook](https://www.facebook.com/groups/1468327561855382).
