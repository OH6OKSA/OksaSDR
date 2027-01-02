# OksaSDR

**One app runs the whole station.** A FlexRadio client for iPhone, iPad, Mac, Android, Linux and Windows (preview) with the digital modes, the log, the spots, the amplifier and the tuner built in. Nothing else runs beside it: no SmartSDR, no WSJT-X, no fldigi, no logging program, no cluster client, no virtual audio cables. Built on the [AetherSDR](https://github.com/aethersdr/AetherSDR) engine.

[![Mobile iOS build](https://github.com/OH6OKSA/OksaSDR/actions/workflows/mobile-ios.yml/badge.svg?branch=mobile/oksasdr)](https://github.com/OH6OKSA/OksaSDR/actions/workflows/mobile-ios.yml)
[![Mobile Android build](https://github.com/OH6OKSA/OksaSDR/actions/workflows/mobile-android.yml/badge.svg?branch=mobile/oksasdr)](https://github.com/OH6OKSA/OksaSDR/actions/workflows/mobile-android.yml)
![Platform](https://img.shields.io/badge/platform-iPadOS%20%7C%20iOS%2018%2B%20%7C%20macOS%20(Apple%20silicon)%20%7C%20Android%209%2B%20%7C%20Linux%20%7C%20Windows%2010%2F11%20(preview)-blue)
![Status](https://img.shields.io/badge/status-beta-orange)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

**The site: [oksasdr.com](https://oksasdr.com)**: one button for each device, how the app looks, the videos, help and the shop.

**Get it:** [iPhone, iPad, Mac: join on TestFlight](https://testflight.apple.com/join/NevPHEWt) ([how](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md)) · [Android, on Google Play](https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr) · [Linux: the AppImage](https://github.com/OH6OKSA/OksaSDR/releases/latest) · [Windows (preview): the zip](https://github.com/OH6OKSA/OksaSDR/releases/latest) · [User manual](docs/mobile/MANUAL.md) · [OksaSDR Users on Facebook](https://www.facebook.com/groups/1468327561855382)

**Stores:** Google Play (Android) since 29 December 2026; coming soon the App Store (iPhone, iPad, Mac) and the Microsoft Store (Windows); for Linux the AppImage stays here on GitHub.

**Video tour:** [OksaSDR: one app for the whole FlexRadio station](https://youtu.be/RqsEaMzjZ30), 26 minutes from installing the app to the last menu, with English subtitles.

OksaSDR runs the AetherSDR engine (`libaethercore`) on the device itself and
talks to the radio directly: at home on the same network, or from anywhere
over SmartLink or your own VPN. A phone in the hand, a tablet on the desk or
a laptop is the complete station.

## One tool for everything you operate

A FlexRadio station on a desktop usually means several programs working
together: the radio's own program, WSJT-X for FT8, fldigi for RTTY and PSK,
MMSSTV for SSTV pictures,
a logging program, a cluster client, the amplifier's and the tuner's own
apps, and virtual audio and serial cables between them. Each one is one more
thing to set up and one more thing that can break. OksaSDR does all of it in
one app. That is simpler on a PC too, and on a phone or tablet it is the
only way to have it all.

| What you do | In OksaSDR | Instead of |
|---|---|---|
| **Run the radio** | Slices and panadapters, a waterfall for each panadapter on a large screen, the waterfall or the 3D view, filters, DSP, profiles, memories, multiFLEX, SmartSDR's Radio Setup pages, SmartLink, a KiwiSDR receiver or another FLEX of yours as a slice's receive antenna, a sleep timer | SmartSDR or another client on a PC |
| **FT8 and FT4** | Decoding on several slices at once, Answer CQ, Keep CQ, Hound for DXpeditions, new-DXCC colours, PSK Reporter | WSJT-X and DAX |
| **RTTY, PSK31 / PSK63, Olivia** | Decoding, macros with Repeat, a tap on a signal tunes it in, band buttons on the usual frequencies | fldigi |
| **SSTV pictures** | Every usual mode received and kept, your pictures or a camera photo sent from F1–F8 with your call on them | MMSSTV |
| **CW** | Keyer for paddles or a straight key, memories, a decoder | a keyer program |
| **Digital voice** | RADE with FreeDV Reporter | the FreeDV program |
| **Other languages** | Live translation: received speech in 36 languages as English text over the waterfall, on the device itself without the internet (since 1.1 (285)) | |
| **Log** | Its own log with QRZ.com lookups, contest mode for every mode with the exchange, dupes and a Cabrillo file, the QRZ Logbook, Wavelog / Cloudlog, LoTW confirmations and the confirmed DXCC count, ADIF, a shared ADIF file for a desktop logger, entry by voice | a logging program |
| **Find stations** | DX cluster, POTA and WWFF, the Reverse Beacon Network and PSK Reporter, alerts for the calls and DXCC you need; a tap on a spot tunes and answers | a cluster client, the POTA site |
| **Amplifier and tuner** | Elecraft KPA1500, KPA500 / KAT500, RF-KIT RF2K-S, 4O3A Power Genius XL and Tuner Genius XL: readings on the meters, control and tune | each device's own app |
| **Antenna rotator** | PstRotator, Hamlib, Green Heron and web controllers: a compass on the display, and a tap on a spot asks whether to turn there (since build 279) | the rotator's own window |
| **Voice** | The device's microphone or a Bluetooth or USB-C headset, a voice keyer, eSSB processing with recordings to compare microphones, the radio's recording played on the air | |
| **On your wrist** | An Apple Watch as a remote control of the OksaSDR on your iPhone: the frequency by the crown, band, mode, S meter, mute and PTT (since 1.1 (285)) | |
| **Your way to operate** | Touch, a keyboard (Space is PTT), MIDI controllers (a ready map for the Hercules DJControl Starlight), a Bluetooth dial, FlexRadio's FlexControl knob, Big buttons for the car, your own screen layouts (ready-made: Radio face and a Maestro-style panel), light and dark themes, VoiceOver and TalkBack | |
| **Special stations** | QO-100 and transverters: TX kept on its slice, a slice that follows another | |

The [user manual](docs/mobile/MANUAL.md) has every function with pictures and
how to operate each mode: SSB, CW, AM, FM, FT8 / FT4, RTTY, PSK31 / PSK63,
SSTV and RADE.

> OksaSDR is maintained by Niko Oksa, OH6OKSA, and was called *AetherSDR
> Mobile* until build 74. It is **not** an official AetherSDR app: the
> AetherSDR project plans its own mobile app. Engine work was offered
> upstream in
> [discussion #6409](https://github.com/aethersdr/AetherSDR/discussions/6409).

<p align="center">
  <img src="docs/mobile/ipad-landscape.jpg" width="70%" alt="OksaSDR on an iPad (a screenshot from the device, build 113): 80 m in the 3D spectrum and waterfall, the white dashed slice line with its frequency, analog meters, and the controls pinned at the right with the Audio and TX sections"/>
  &nbsp;
  <img src="docs/mobile/iphone-portrait.jpg" width="22%" alt="OksaSDR on iPhone in portrait"/>
</p>

**[Join the TestFlight test group](https://testflight.apple.com/join/NevPHEWt)** (iPhone, iPad, Mac with Apple silicon): anyone can join with this public link; [what you need and how it works](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md).

**[Linux: download the AppImage](https://github.com/OH6OKSA/OksaSDR/releases/latest)** (x86_64, Ubuntu 22.04 / Linux Mint 21 or newer): the same app on a Linux desktop, from the release page. After downloading, allow it to run (right-click › *Properties* › *Permissions* › *Allow executing file as program*, or `chmod +x`), then double-click it; from build 236 it tells you when a newer beta is out (Setup › App › New versions). See the [tester guide](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#linux).

**[Windows preview: download the zip](https://github.com/OH6OKSA/OksaSDR/releases/latest)** (64-bit Windows 10 and 11, since build 257): the same app on a Windows PC, on the same release page. Unpack it (right-click › *Extract All*) and start *OksaSDR.exe* in the folder; nothing is installed. If SmartScreen says *Windows protected your PC*, *More info › Run anyway* starts it; with Smart App Control on (some new Windows 11 installations) Windows does not start it. [Manual: Windows](docs/mobile/MANUAL.md#14-windows)

**[Android: OksaSDR on Google Play](https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr)** (Android 9 or newer, 64-bit ARM): see the
[tester guide](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#android) for installing it.

**[User manual](docs/mobile/MANUAL.md)** — every function, with screenshots,
and how to operate each mode: SSB, CW, AM, FM, FT8 / FT4, RTTY, PSK31 / PSK63, SSTV and RADE
(also the app's *Manual* button).

**[OksaSDR Users on Facebook](https://www.facebook.com/groups/1468327561855382)** — questions, problem reports,
setups and news of new builds (for licensed radio amateurs; give your
callsign when you join).

## Support

<h1 align="center"><a href="https://buymeacoffee.com/oh6oksa">☕ Buy me a coffee</a> · <a href="https://www.paypal.me/NikoOksa">🍻 Buy me a beer</a> · <a href="https://oksasdr.com/shop">👕 OksaSDR shop</a></h1>

OksaSDR is free. If it is useful to you and you would like to buy
me a coffee or a beer, you can do it through the links above: by card,
Apple Pay or Google Pay on Buy Me a Coffee, or through PayPal. The desktop project that
makes all of this possible takes support through
[Open Collective](https://opencollective.com/aethersdr).

**[The OksaSDR shop](https://oksasdr.com/shop)** has T-shirts, hoodies,
mugs, caps and more with your own callsign. For supporters there is a plaque
with your callsign and your own number, and a numbered Founding Member award
of which only 100 are made. Zazzle prints and ships them worldwide.

**Questions?** Ask the [AI support](https://oksasdr.oksa.fi/support), day and
night, in your own language. It answers from the user manual; an AI can be
wrong. Ideas are welcome there too, with its **Feedback** button.

## About the author

I'm Niko Oksa, OH6OKSA, a licensed radio amateur since 18 July 1994, from
Finland. I build OksaSDR in my spare time and use it with my own FLEX.
By profession I run [Oksa Consulting Oy](https://oksa.fi), helping B2B
companies with strategy, sales and growth.

## Why

The desktop AetherSDR already runs on a Raspberry Pi. An iPad or iPhone has
more than enough CPU for the same engine, a better screen and a touch
interface. A tablet in the shack, or a phone on the couch, can be the whole
radio interface, with no computer running alongside.

## Features

**Receive**
- Live panadapter and waterfall, or the 3D stacked trace: the desktop's
  3DSS renderer and shaders, drawn on the GPU (Metal on Apple devices,
  OpenGL ES on Android), with the desktop's 768 frequency columns on a
  tablet or computer and 512 on a phone (build 196). Spectrum,
  waterfall and 3D levels follow the noise floor as on the desktop. Tap to tune (snapped to the tuning step). Drag inside the
  filter passband to tune, anywhere else to move the view, as on the
  desktop; while tuning, holding the finger at either edge keeps scrolling,
  faster nearer the edge. Pinch or use −/+ (bottom left of the waterfall)
  to zoom around the slice. A frequency scale runs along the top of the
  waterfall, as on the desktop.
- Your own transmission shows in the waterfall.
- dBm scale on the spectrum: drag it up or down to move the trace, as
  the reference level in SmartSDR and AetherSDR.
- Waterfall black level and colour gain, the spectrum's reference level
  and range (or Auto), the desktop's **FFT smooth** and **De-comb** for
  the 2D trace (build 196: De-comb draws a zoomed-in SSB voice as one
  outline instead of a comb of its pitch harmonics), and the 3D floor,
  gain and smoothing in the View tab, remembered on the device; plus the
  radio's own FFT average, FFT frames/s and waterfall speed.
- **Band** beside −/+ zooms out to the whole band. Setup › App › Zoom buttons
  puts −/+, Band and B/S at the right for a right hand. In landscape with
  B/S hiding the band and step rows, these buttons move into the row under
  the waterfall (build 196).
- RF gain; the radio's memory channels (recall, save, edit name,
  frequency and mode, delete).
- **Spots and DX cluster**: the radio's spots (from every program on it)
  as callsigns on the display, tap to tune; the app's own DX cluster
  connection sends its spots to the radio, as the desktop does; a status
  line says whether it is connected, to which server and as whom.
  **Park spots** (build 195): the POTA and WWFF activators on the air now,
  from pota.app and wwff.co once a minute, to the radio the same way; a
  tap tunes to one and the Log tab's call button fills Their park too. The parks you
  have hunted come from your log and logbooks and from pota.app's *My
  Hunted Parks* file (**Import Hunted Parks (CSV)**, build 237), so a park
  you still need can be called out.
- **Band conditions** (build 260, Vesa OH6HPS's idea): on each band
  button, how many stations receivers within your radius heard there in
  the last 15 minutes (PSK Reporter's live feed); quiet bands dim (Radio
  Setup › App).
- **RTTY, received and sent**, on the Controls **Digi** tab: in the radio's
  RTTY mode (lower sideband, the standard) or as AFSK in DIGL or DIGU, the
  decoder following the sideband (on the upper sideband the mark is the
  upper tone); switching between them keeps the station tuned in. Macros
  as fldigi's (CQ, Answer, QSO, BTU, 73 SK...; tap sends, press and hold
  edits, F1-F8 or ⌘1-⌘8), a text field, Stop, the calls heard as buttons and Log
  (RTTY on the mark frequency). Shift, speed, reverse, mark, a squelch and
  the text so far, which also runs along the top of the waterfall. A tap
  on a signal, an RTTY spot or Autotune tunes it in.
- **PSK31 and PSK63, received and sent**, on the same **Digi** tab (Mode),
  in DIGU as the standard has them: a tap on a signal puts the decoder
  there (a green band marks it), AFC follows it, and the same macros, text
  field and Log (ADIF PSK31 / PSK63 on the signal's frequency) work; text
  goes out on the frequency received. A PSK spot tunes to the signal.
  The band buttons under Mode tune to each band's usual RTTY or PSK
  frequency; the macros Repeat as in CW.
- **Olivia, received and sent** (build 258, Ian VK1HF's wish), on the same
  **Digi** tab (Mode Olivia): 8/250 to 32/1000 and fldigi's other
  combinations behind More (build 260) on fldigi's MFSK code, with the band
  buttons on the Olivia calling frequencies, the centre typed and locked,
  and **RSID** (build 260): fldigi's mode identifier heard (the app goes to
  the station's mode and centre) and sent before each transmission. **Text
  at top** puts the decoded text line at the top of the spectrum.
- **SSTV pictures, received and sent**, on the same **Digi** tab (Mode
  SSTV): Martin, Scottie, Robot, PD, Wraase SC-2 and Pasokon pictures are
  taken by themselves (by the VIS code, or by their lines when the start
  was missed) and kept on the device; **F1–F8** send your own pictures or
  a camera photo with your call on them, the power held at Digital max.
- **Big buttons** (View › Big buttons, or ⋯ on a phone): a few large
  controls over the main screen for the car (mounted, used as the law
  allows), gloves or a glance: the frequency and S meter large, − and +
  by the tuning step (held, they repeat), the step in two halves (smaller,
  larger), and PTT across the bottom; Space or a Bluetooth PTT button keys there too. **Log** beside
  Step logs a contact in big type (the call, the reports with − / +).
  Hold Exit to leave.
- **Own layouts** (iPad, Mac, Android tablet, Linux, Windows; View › Layout, thanks Larry
  W9FLA): arrange the main screen yourself, after the desktop's Workspace
  Canvas. Drag its blocks (frequency, mode, step, info line, bands, meter 1,
  slices, meter 2, display, steps, controls, macros, PTT) to move them, size
  them by their handles, hide what you do not use; edges snap to each
  other, a block stops where its content would no longer fit, and none
  drops on another. Several layouts, landscape and portrait apart, Undo,
  Reset, and an arrange bar with exact steps that the screen reader speaks.
  Classic stays as it is. **Radio face** (build 256, Ian VK1HF's idea) is a
  ready-made layout beside Classic: a large VFO knob, analog meters, the
  bands and steps, no waterfall. **Maestro** (build 258) puts a FlexRadio
  Maestro's front panel beside the display: concentric AF / AGC-T and
  filter knobs for slices A and B, MOX, TUNE, ATU, F1–F6 you program,
  RX / TX A / B with RIT and XIT, A·B, Step, Lock and two VFO knobs.
  **KX3** and **KX3, no waterfall** (build 278) are the front panel of an
  Elecraft KX3, thanks Ian VK1HF: one display, and the keys and knobs in the
  radio's places doing what its owner's manual says. Without the waterfall
  the panel keeps the radio's own proportions on every screen (build 281).
- **Real 3D radio skin** (Setup › App, or Controls › View): the same controls drawn as a radio's
  front panel, with raised keys that light up, machined knobs and sunken
  meters, and faces of their own for the Maestro, KX3 and Radio face
  layouts. *Simple* stays the default and is the lighter one.
- **Light theme** (Setup › App › Theme, thanks Larry W9FLA): a light page for
  daylight and tired eyes, text at 4.5:1 or more; the display stays dark as
  a radio's screen. Dark stays the default; **Auto** follows the device's
  own appearance and switches with it.
- **MIDI controllers** (iPhone, iPad, Mac, Android, Linux, Windows): Radio Setup › MIDI/Keys takes a
  controller such as Lynovation's CTR2-MIDI over Bluetooth (paired there
  on an iPhone or iPad, found by the app's own search on Android) or USB,
  as a VFO knob and buttons: Learn each
  function, or import the controller's SmartSDR map (.map) or an
  AetherSDR profile (.xml); F1–F12 play the voice keyer, the CW memories
  or the Digi macros as a keyboard's F-keys. Transmitting from it (PTT,
  MOX, TUNE, ATU, the CW paddles, F1–F12) is off until turned on, and what it keyed ends when it
  goes. A VFO knob that sends a position instead of turns (a CTR2's knob
  outside its Home mode) is named there and does not tune, and a Learn
  that catches a control another function has asks before taking it.
- **Ulanzi Dial** (the D100H, a Bluetooth keyboard): paired as a keyboard
  it is one more controller for Learn: its knob tunes by the step or sets a
  level (slice volume, AGC-T, RF power, CW speed), its press and top keys
  step the tuning and key **MOX** (build 233).
- **FlexControl** (Linux and Windows): FlexRadio's knob on the computer's
  USB, its port chosen in Radio Setup › MIDI/Keys › FlexControl. The knob
  tunes the VFO by the step and its press makes the step larger until
  learned otherwise; Learn puts its three buttons on any function, a tap, a
  double tap and a hold each on their own (build 268).
- **Amplifier: RF-KIT RF2K-S**: its address in Radio Setup › Amp, and
  Controls gets an **Amp** tab with what the amplifier reports over its
  own network port: Operate / Standby, forward power with a 3-second peak
  marker, reflected power, SWR, temperature, voltage, current, band,
  frequency, tuner, antenna and interface (twice a second, four times
  while transmitting); every meter can show its readings too. With
  *Control the amplifier* on (off by default): Operate / Standby, the
  internal antenna and the error reset, each confirmed first, none while
  the radio transmits, shown only as the amplifier reads it back; and
  **Tune**, the carrier the amplifier's own tuner needs (in STANDBY, 4-39
  W, kept while you open the amplifier's screen over VNC to press its
  Tune, stopping once it has tuned or after 20 s). The phone reaches the
  amplifier directly (same network or VPN).
- **Amplifier: Elecraft KPA1500**: its address in Radio Setup › Amp ›
  Elecraft, and the **Amp** tab shows Operate / Standby or its supplies
  off, a fault with the amplifier's own text, forward and reflected power,
  SWR, the drive, temperature, the fan speed and its minimum, the PA's
  voltage and current, band, antenna, ATU and firmware; every meter can
  show its readings. Read over
  the amplifier's UDP server. With *Control the amplifier* on (off by
  default, over its one TCP connection): Operate / Standby, ANT1 / ANT2,
  the ATU in line / bypass, the fault clear, the fan minimum (− / +, also
  while transmitting) and **Tune** (the ATU's full
  search in STANDBY, so the carrier is never amplified, with the radio's
  TUNE carrier at 10-50 W, stopped once tuned),
  each confirmed first and none while the radio transmits, but the fan
  minimum, which asks nothing and switches no RF. Experimental:
  tested only against a simulator so far; no responsibility is taken for
  any problems using OksaSDR may cause to your equipment.
- **Amplifier and tuner: Elecraft KPA500 and KAT500** (build 194): each
  through a raw TCP serial bridge at the station (a Raspberry Pi Pico W,
  ser2net), its bridge's address and port in Radio Setup › Amp ›
  Elecraft. The **Amp** tab shows the KPA500's Operate / Standby, a fault,
  forward power, SWR, temperature, voltage, current, band and fan minimum,
  and the KAT500's mode, antenna, network in line or bypassed, SWR, band
  and frequency; every meter can show their readings. With Control on
  (off by default): **Power** On / Off for both (build 195; the KPA500's
  On wakes it while it is off and silent, its rear power switch on), the
  KPA500's Operate / Standby, fault clear, fan
  minimum and its band following the radio's TX frequency; the KAT500's
  mode, antenna, bypass, fault clear and **Tune** (the KPA500 in STANDBY,
  the radio's own ATU bypassed, the tuner's full search with the radio's
  TUNE carrier at 10-100 W, stopped once tuned); each confirmed first and
  none while the radio transmits. Experimental: the KPA500's readings,
  Operate / Standby and band following and both devices' power used on a
  tester's own, the KAT500's other controls and its tune against
  simulators; no responsibility is taken for any problems
  using OksaSDR may cause to your equipment.
- **Drive limit for a club station** (build 256, Radio Setup › Amp; asked
  in FlexRadio Enthusiasts): watts per band and for FT8 / RTTY, locked by
  an admin PIN. While an amplifier is in Operate the radio's own Max power
  follows the band's limit, so every client on the radio is held to it, and
  the amplifier goes to Standby if anything drives over it.
- **Keying an amplifier from Radio Setup**, as in SmartSDR, so no other
  program is needed: on Transmit each keying output's delay after PTT
  (RCA TX1-TX3, ACC TX), the TX REQ inputs' polarity, the TX band
  settings (per band: RF and tune power, which outputs and TX REQ inputs
  work there, PTT inhibit, hardware ALC) and the outputs held open during
  TUNE; on USB the radio's USB-serial cables (CAT, BCD, Bit, LDPA,
  passthrough) that give an amplifier or antenna switch the frequency or
  band.
- **Notch filters (TNF)**: press and hold on the display (or *+ TNF*) for
  a new notch, set its width, depth and permanent and *Add* it, so an accidental
  hold adds none; tap one for its settings or remove; drawn through
  spectrum and waterfall as on the desktop.
- The radio's global, TX and mic profiles: load, save and delete, as in
  SmartSDR and AetherSDR. **Save** with no name typed saves over the
  profile chosen in the list, after asking.
- **Auto AGC-T**: the radio's own on Early Access radios; on every other
  radio the app finds the right AGC-T on a clear spot and keeps it per band
  and mode group, and **Follow** keeps AGC-T on the noise as it rises and
  falls (as Thetis's Auto AGC). The info line reads **AGC-A** while AGC-T
  is set automatically.
- **Noise floor line** (the AGC panel's Noise line, or View): the noise
  floor as a dashed line with its dBm, 2D and 3D.
- **App setups** (Prof tab): the app's own settings saved under a name,
  switched in a tap, exported as a file and imported on another device.
- Filter passband drawn on the display, on the correct side for USB/LSB and
  centred for CW/AM.
- Mode: tap the mode next to the frequency for the mode buttons.
- **STEP** under the mode: the tuning step, from the radio's step list.
- Info panel next to the frequency, after the slice flag of SmartSDR-style
  clients: the settings that are always there first (slice letter and TX
  tag, RX and TX antenna, filter width, AGC, speaker, tuning lock), then
  split and the DSP flags (lit when on). Each is a
  touch target with its choices behind it: the antennas open their
  list; the width and the flags the mode's eight filter widths and the
  radio's DSP (NR, NB, ANF, APF in CW, NRL/ANFL/ANFT and NRS/RNN/NRF where
  the radio has them, and WNB; every one the radio offers is listed, lit
  when on), with a level slider for each DSP that is on; AGC its modes, AGC
  threshold and RF gain; the speaker every slice's volume, mute and pan;
  the lock locks.
- Connected stations (multiFLEX): every program on the radio, and
  disconnecting one to free its slices.
- **Split**, as SmartSDR and AetherSDR: SPLIT on the info panel adds a TX
  slice 1 kHz (CW, DIGU, DIGL, RTTY) or 5 kHz (voice) up, muted, with transmit and focus to tune the
  offset; tap again to end it. Press and hold SPLIT for +1, +5 or +10 kHz.
- RF gain shown at the top right of the spectrum; a preamp or attenuator
  step shows on the waterfall and trace, as on the desktop.
- **Beat cancel (BC)**, as on Kenwood rigs: the app finds steady carriers
  in the receive audio (someone tuning up on the frequency) and notches
  them out within ~0.15 s, leaving voice alone. Voice modes only.
- RIT and XIT −/+ run while held, faster the longer.
- Notices and refusals pop up in the middle of the display.
- Two meters on the slice row, SmartSDR style (on a tablet or a computer
  three or four at each end where the row has the room, since build 256). Tap either one to choose S,
  Power, SWR, ALC, Mic, Compression, PA temperature or supply voltage,
  separately for receive and transmit (e.g. S, then SWR on the air). Each
  meter is **Analog** (arc, needle, S1–S9 and +20…+60 in red; also while
  transmitting), **Bar** or **Two bars**, each bar with its own receive and
  transmit choice, so up to four readings show at once. Bars carry the
  analog scale; **All scales** (tablets and computers, Leon Singh 9Z4BM's
  idea) has S, PO, SWR, ALC and COMP as arcs under one needle. Peak hold is
  Off, Fast, Medium or Slow (an amber needle or
  marker). The choices are remembered.
- Band buttons (160 m … 6 m, WWV, GEN and the radio's transverter bands)
  use the radio's own band stack, so each band comes back to its last
  frequency and mode.
- Step buttons from ±1 Hz to ±1 kHz land on round frequencies: +10 Hz from
  14.100002 goes to 14.100010, not 14.100012.
- RIT and XIT, squelch (FM/AM).
- Several slices and panadapters: add, select, close, choose the TX slice
  (marked with a red TX tag). The active slice is a white dashed line with
  its frequency; other slices are marked with their letter and tap to
  select.
- Direct frequency entry from a keypad or a hardware keyboard.
- RX audio on the device, also in the background (home screen, other
  apps). The screen stays awake while connected.

**Transmit**
- TX audio passband (low and high cut) and the radio's 8-band RX and TX
  equalizer, as in SmartSDR.
- TUNE carrier with tune power, the radio's ATU (tune or bypass,
  memories) and the speech processor (PROC NOR/DX/DX+), VOX (level, delay)
  and DEXP when the radio's own microphone is in use, AM carrier, monitor
  and mic level (the device microphone's own gain, up to +30 dB, as the
  radio has no gain stage for its PC input).
- **Voice keyer**: twelve voice macros F1–F12. With SmartSDR+ they are the
  radio's DVK; without it the app records and plays them itself, kept on
  the device. *Listen* plays one back without transmitting.
- **Macros by PTT**: a button beside PTT opens the macros of the mode
  you are in over the display, buttons only, so no scrolling past the
  tabs' sliders: the CW memories with the call being worked, the RTTY /
  PSK macros or the voice keyer; a tap sends, Stop stops, and PTT stays
  in use while it is open. **Repeat** sends a voice keyer slot or CW
  memory again every few seconds until PTT, Stop or any key.
- **eSSB**: the processing of the device's microphone, AetherSDR's
  client-side TX chain, on a tab of its own as on the desktop: gate, EQ
  (low cut, bass, presence), compressor, de-esser, tube, EVO, a short
  delay (since build 279, by Ian VK1HF) and reverb,
  with the Mic meter reading the processed audio on the air, and
  Recordings A–D (since build 258; with the radio's own microphone too
  since build 259) to hear and compare what the chain sends without
  transmitting, and the **TX audio chain** (build 259, by Ian VK1HF): the
  whole way from the microphone to the air in one view, this device's
  stages and the radio's, what is on and where MON is taken; since build
  260 its tick boxes turn stages on and off and eSSB's stages drag into
  another order, and the TX tab's sliders that set the radio carry an
  amber corner.
- **VOX** beside TUNE and ATU in the voice modes (build 259): one tap on
  or off.
- Hold-to-talk PTT from the device's microphone (the radio's mic input is
  set to `PC` when the app connects), with RF power and mic level, plus forward power and SWR
  while transmitting. The microphone is open while the app is connected
  and in front, so the level can be set in receive; the radio transmits
  only at PTT or by its VOX, and the speaker goes quiet at the press, so
  receive never reaches the air.
- **PTT's place on a phone** (Setup › App › PTT): *Left* for a phone held in
  the left hand, *Wide* across the page, *Right* as always, or *Hidden* for
  listening and for a foot switch, VOX or a key.
- **Transmit lock** (TX tab, off by default): nothing transmits in
  standby until PTT, KEY, Space, TUNE or CQ is held for a second; then it
  stays unlocked for five minutes after the last transmission, counting down
  on PTT. With the lock off, **At start: Hold to unlock** keeps PTT in
  standby at each start until held once.
- CW: in CW modes the PTT button is the straight key or two paddles (dit,
  dah) with the app's iambic keyer (A/B, squeeze; also [ ] or left/right
  Ctrl on a keyboard or USB paddle adapter), with the sidetone played on
  the device; editable memories ({CALL} = your callsign) and CWX
  text sent by the radio at the set speed, with sidetone too; speed, pitch and break-in, plus the CW decoder
  with the decoded text along the top of the waterfall (what you send shows
  there too). Twelve memories, also on F1–F12 from a keyboard (⌘1–⌘0 on an
  iPad's Magic Keyboard; Esc stops),
  and a Live mode that sends letters as you type; {CALL} sends the
  radio's callsign, set in Radio Setup.
- Safety first. Keying goes through AetherSDR's `TxController`, and every TX
  audio packet passes the engine's `TxCoordinator` dispatch fence. The
  transmitter unkeys on release, on disconnect, when the app loses focus,
  when the layout changes and when the mic input leaves the device.

**Digital modes and logging**
- **FT8 and FT4** in the app (Controls › FTx), no computer, DAX or
  WSJT-X: every slice in DIGU / DIGL decodes at once, rows marked with the slice
  and coloured as in WSJT-X (CQ, your call, new DXCC, CQ zone or
  continent, new call, worked before), with a filter (All, CQ, CQ POTA,
  New, New DXCC, New call). Tap a
  call to answer it (TX and the display move to its slice; the call goes
  out at once in the slot already running, its past part left out, as
  WSJT-X's late start) or call CQ;
  the app runs the QSO and logs it; a tap on a row sent to you answers with
  the message that follows it, as WSJT-X's double-click (build 260). *Keep CQ* goes on calling; *Answer CQ*
  answers CQs by itself (the rarest first, five calls each, then the
  next); both stop after a time without a touch on the app, which you
  set. Drag the red TX band to a free
  frequency on the display. *List only* keeps just the CQ row and the QSO's
  state fixed and gives the decodes the rest. **Hound** (FTx › DXpedition) works a
  DXpedition's Fox by WSJT-X's FT8 DXpedition mode rules; the Fox's
  combined messages and contest exchanges (Field Day, RTTY Roundup, EU
  VHF) show as in WSJT-X.
- **RADE digital voice** (FreeDV's Radio Autoencoder) in the app, on any
  Flex (Controls › FreeDV): receive with the callsign each station sends,
  transmit with PTT as usual, report to FreeDV Reporter (qso.freedv.org)
  and see who is on it, on this band or all bands, with a tap to tune
  there.
- **Live translation** (since 1.1 (285), Controls › Audio): what a station
  says in one of 36 languages as English text over the waterfall, while it
  speaks. It works on the device itself, without the internet; you download
  only the languages you want. A strong, clear station reads well, a medium one
  gives the subject, a weak one is left out.
- **OksaSDR on an Apple Watch** (since 1.1 (285), Setup › App › Watch in the
  iPhone app): tune by the crown, change the band and the mode, read the S
  meter, mute, and transmit with PTT once you have chosen it. It works through
  the OksaSDR on the iPhone, which keeps the connection to the radio. The app
  for Wear OS watches is made and not out yet.
- **Log** tab: quick QSO logging with QRZ.com lookup (or the country from
  the prefix), worked-before and dupe check, POTA / WWFF references, the
  calls the CW decoder heard offered for the Call field, **Spot** to the DX
  cluster (the exact line shown first), **Self-spot** of your own POTA
  activation to pota.app (shown first), the call spelled **by voice**
  (🎤, the app's own offline recogniser, Vosk, held to the alphabet on
  every device, nothing leaving it; the international
  alphabet and the older and DX spelling words; nothing logs until you
  tap Log), a Name field, a logged contact **edited
  or deleted** with a tap, **All contacts…** for the whole log with a call
  search and **Share ADIF**, **New log…** and **Delete all…** under it, the
  same list from the Connect page's **Logbook** with no radio (build 256,
  thanks Eddie K3CU), **Send again** of a contact to the logging program, contest
  **serial numbers** (`{NR}` in the CW memories and RTTY / PSK macros,
  logged as STX), **contest mode** for every mode (Setup › Logging ›
  Contest: the exchange sent and received, dupes in the contest's own log,
  ADIF CONTEST_ID / STX / SRX and a Cabrillo file), the run's count and
  rate per hour, the cursor
  back in the call field after Log if you choose, and
  the log as an ADIF file in Files (iPhone, iPad) or Documents (Android,
  computer): share it to your logbook or LoTW, or import contacts from
  another logbook. **New log…** starts a fresh log for each activation,
  named by your park and the day; the earlier logs stay under Setup ›
  Logging › Logs to share or open again, and still count as worked
  before. Every QSO can also go straight to your **Wavelog** or
  **Cloudlog** logbook, queued while offline, and your **Wavelog** logbook
  can be read back so worked before, dupes, New call / DXCC and the FTx
  colours know every QSO in it, in every mode. The **QRZ.com Logbook** both
  ways (each QSO sent, its QSOs read back), and a **shared ADIF file** in
  iCloud Drive, Google Drive or OneDrive for a desktop logger without a
  cloud connection (read for worked before, each QSO added to it, an
  edit or deletion in the Log tab made there too).
- **PSK Reporter**: report the stations you decode, as WSJT-X does (off by
  default).
- **Transverters** set up in Radio Setup (XVTR).

**Remote (SmartLink)**
- **Station buttons** (Ian Gilchrist VK1HF's idea): under a radio on the
  start page, buttons of your own that open a web address, such as *Access
  on* and *Radio on*, and *Start station*, which presses them in order and
  waits until the radio is there.
- Sign in with your FlexRadio SmartLink account and connect to your radio
  from anywhere, with Opus-compressed audio. The sign-in is kept on this
  device only (the iOS Keychain, the Android Keystore, the Linux desktop's
  Secret Service or the Windows Credential Manager); the password is never
  stored.
- Several accounts on one device (**+ Account**, a tap changes between
  them) and **☆ favourite radios** of any account that connect in one tap.
- **Forgot password?** on the sign-in form: FlexRadio's sign-in service
  mails a reset link; the new password is set on its page, never in the
  app.
- **LoTW confirmations** (build 239): the app reads which of your QSOs
  LoTW has confirmed (Setup › Logging; the logbooks it reads carry them
  too), so **New DXCC** in the FTx colours and filter can mean a DXCC *not
  confirmed* yet, the way DXCC counts. The confirmed DXCC are counted by
  the entity LoTW gives with each QSL (build 241).

**Made for the device**
- A tablet layout and a phone layout. They switch live on rotation, Split
  View, Stage Manager and folding (iPhone Duo).
- The waterfall gets the screen. On iPhone, the controls (DSP, Audio, TX,
  eSSB, CW, View, Spots, Prof, Mem, Log, FTx, FreeDV, Digi) live in a panel that slides in over it when needed. On iPad the side
  panel can be hidden the same way. PTT/KEY always stays on screen:
  the panel carries it at the bottom, never covering it.
- Apple Pencil drags tune 10× finer, for zero-beating.
- Magic Keyboard and trackpad: arrows tune, Space is PTT, +/− zoom, F opens
  frequency entry, scroll tunes and ⌘-scroll zooms; a slider, switch or
  list used on the page never keeps the keyboard from them. Any key a
  button sends, or a key combination such as Option + Space, can be learned as PTT (Setup › Transmit › PTT key: a handset's side key, a
  Bluetooth button or a foot switch, thanks Rob VA3MET), and a Bluetooth
  push-to-talk button that is not a keyboard (PTT-Z and its kind) is found
  in the same place (thanks Sloan N3UPS).
- Safe-area aware: notch, Dynamic Island and the home indicator.
- VoiceOver and TalkBack: every control has a spoken name; a double tap
  acts and a swipe moves a slider one step.
- On a Mac with Apple silicon the iPad app runs from TestFlight; text
  fields take the Mac's keyboard (Backspace too, since build 142), and a
  field pressed and held opens a text box where a Mac's keys do not reach
  it.
- Network quality in the top row (as the desktop's indicator), with
  link timing, packet loss per stream and traffic on tap.
- **4O3A Power Genius XL and Tuner Genius XL** on the Amp tab: readings
  through the radio and directly, Operate / Standby, the fan, Tune, the
  tuner's relays and antenna switch (control off until turned on, each
  change confirmed). **APD** on a FLEX-8000 or Aurora.
- **Several radios by IP address or host name** on the Connect page, each
  with your name for it or the radio's own: a dynamic DNS or Tailscale
  MagicDNS name is looked up at each connect.
- **Straight to your radio at a start** (Setup › App › At start › *Last
  radio*): the app connects to the radio used last, the way it was used,
  and shows the radio list when that radio does not turn up.
- **Radio Setup** (top row), as SmartSDR's: callsign, radio and station
  names, remote, multiFLEX, license, GPS, restarting the radio, transmit
  limits and timing, keying an amplifier (output delays, TX REQ, TX band
  settings), USB cables, microphone, CW keyer and sideband, the RTTY mark,
  the radio's audio outputs, receive (frequency calibration, the 10 MHz
  reference, filter sharpness) and the radio's network address (DHCP or
  static); offered once when a radio has no callsign yet (a new radio).
- App version and build in the top row; **Manual** opens the
  [user manual](docs/mobile/MANUAL.md).
- Built-in demo radio, so you can try it without a radio.
- **Ask the support** (build 278) opens the AI support page with how the app
  is set, so that you need not explain it; you can take that line away.
- **What does this do?** (build 279) Every button and setting explains itself in
  a sentence or two: rest the mouse on it, or tap **?** in the top row, in
  Controls or in Setup and then the button, which is then explained and not
  pressed.
- In-app **Log** with Send to the developer and Share, so testers can report exactly what happened.

<p align="center">
  <img src="docs/mobile/iphone-landscape.jpg" width="56%" alt="iPhone landscape layout"/>
  &nbsp;
  <img src="docs/mobile/ipad-mini-portrait.jpg" width="25%" alt="iPad mini portrait layout"/>
</p>
<p align="center">
  <img src="docs/mobile/iphone-landscape-drawer.jpg" width="56%" alt="iPhone landscape with the controls slid in over the waterfall"/>
  &nbsp;
  <img src="docs/mobile/passband-lsb.jpg" width="38%" alt="LSB filter passband: fill over the spectrum, edge lines through the waterfall"/>
</p>

<p align="center">
  <img src="docs/mobile/android-foldable.jpg" width="40%" alt="OksaSDR on Android (beta 29): a OnePlus Open's inner screen, 80 m in the 3D spectrum and waterfall"/>
  &nbsp;
  <img src="docs/mobile/android-foldable-controls.jpg" width="40%" alt="OksaSDR on Android (beta 29) with the controls open on the CW tab: memories, CW text, speed and pitch"/>
  &nbsp;
  <img src="docs/mobile/android-phone.jpg" width="16%" alt="OksaSDR on Android (beta 29): the OnePlus Open's outer screen in portrait, with bar meters"/>
</p>
<p align="center"><sub>Android beta 29 on a OnePlus Open: inner screen, controls open, outer screen. Taken from the device over the developer link.</sub></p>

<sub>The iPhone, iPad mini and passband screenshots are rendered by
[`mobile/tools/update-screenshots.sh`](mobile/tools/update-screenshots.sh)
against a FLEX and refreshed with every user-interface change; the iPad
landscape and Android pictures are taken from the devices.</sub>

## Status

Beta, in daily use on the air. More than a hundred testers run it on iPhones,
iPads, Macs, Android phones and tablets, Linux desktops and Windows PCs, and
a new build goes out every day or two: [what each one brought](mobile/android/RELEASE_HISTORY.md).
Test your first transmissions at low power or into a dummy load.

| State | What |
|---|---|
| ✅ In daily use by testers | Receive and voice transmit, also with Bluetooth headsets and in the background; the home network, SmartLink and your own VPN (OpenVPN, WireGuard, Tailscale; also over 5G); FT8 / FT4 with QSOs logged on the air, Answer CQ and several slices decoding at once; CW with memories and paddles; the log with QRZ.com, Wavelog / Cloudlog and LoTW; spots, POTA and alerts; the Macros panel and the voice keyer; Big buttons; the iPad app on a Mac; several devices on one radio (multiFLEX) |
| ✅ Used on the air | RTTY (sent at 10 W and decoded by RBN skimmers across Europe), PSK31 (a QSO at 25 W), SSTV (Martin M2 pictures received from France, Robot 36 sent at 10 W), RADE (on qso.freedv.org), a QO-100 station, a wired USB-C headset on Android |
| ✅ Confirmed by owners on their own devices | Elecraft KPA1500 (readings, Tune), Elecraft KPA500 and KAT500, RF-KIT RF2K-S (readings), 4O3A Power Genius XL and Tuner Genius XL, a CTR2 MIDI controller, VoiceOver on a Mac (a screen-reader user's own improvements are in the app) |
| ✅ Checked on the developer's FLEX-6600M and devices | SmartSDR's Radio Setup pages written and read back; amplifier keying and the TX band settings; the transmit lock; PTT keys and held F-keys; eSSB processing measured with a test tone; CW keying on time at 30 WPM; own layouts; the light theme; App setups; LAN discovery on iOS and Android; live translation of received German on an Android phone |
| 🧪 Built in, waiting for an owner's report | RF2K-S control (Operate / Standby, antenna) on a real amplifier; APD on a FLEX-8000 or Aurora; USB cables other than CAT; a self-spot to pota.app and a spot to a public DX cluster sent for real; live translation on other devices than an Android phone |

**Next:** see the [roadmap](mobile/ROADMAP.md).

## Try it

- **TestFlight beta.** Anyone can join with the public link,
  **[testflight.apple.com/join/NevPHEWt](https://testflight.apple.com/join/NevPHEWt)**;
  see **[how to join the test group](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md)**.
  You need iPadOS or iOS 18 or newer (or a Mac with Apple silicon) and a FlexRadio: on the same network,
  through SmartLink from anywhere, or over your own VPN.
- **Android.** Install it from
  **[Google Play](https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr)**
  (Android 9 or newer, 64-bit ARM); Google Play brings the new versions. The
  [tester guide](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md#android)
  has the steps.
- **Linux and Windows betas.** The same release has the Linux AppImage
  (x86_64; Ubuntu 22.04, Linux Mint 21 or newer) and, since beta 148, a
  Windows preview zip (64-bit Windows 10 or 11): the
  [tester guide](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/docs/mobile/TESTING.md)
  has the steps for both.
- **Build it yourself.** Linux or macOS works for development with the
  built-in demo radio; see [`mobile/README.md`](mobile/README.md):

  ```bash
  scripts/setup/setup-qt.sh
  cmake -B build-mobile -DAETHER_MOBILE=ON
  cmake --build build-mobile --target aether-mobile --parallel
  build-mobile/mobile/OksaSDR --demo
  ```

## How it is built

- **Same engine as the desktop.** The new CMake option `AETHER_MOBILE`
  builds `libaethercore` without QtWidgets or desktop peripherals. Desktop
  builds are unchanged, and the option is documented in
  [BUILD-OPTIONS.md](BUILD-OPTIONS.md).
- **New touch UI** in Qt Quick/QML under [`mobile/`](mobile/): the engine
  composition (`MobileEngine`), the spectrum and waterfall view (`SpectrumItem`), and the
  tablet and phone pages.
- **iOS support in core** is limited to platform guards. macOS-only
  IOKit/CoreAudio code sits behind `Q_OS_MACOS`, process helpers behind
  `QT_CONFIG(process)`, and the unused FFmpeg media plugin is excluded.
- **CI** ([`mobile-ios.yml`](.github/workflows/mobile-ios.yml)) builds on
  GitHub's macOS runners (the xcode-27 image, iOS 27 SDK). It cross-compiles
  FFTW, archives the app and signs it with cloud-managed distribution signing
  through an App Store Connect API key. Each push to `mobile/oksasdr` that
  changes the app uploads a build to TestFlight; the Android workflow
  ([`mobile-android.yml`](.github/workflows/mobile-android.yml)) builds the
  signed APK from the same code. No Mac is needed.
- Developed with Claude Code, following the upstream
  [constitution](CONSTITUTION.md) and [AGENTS.md](AGENTS.md) conventions.
  Commits are signed.

## Relationship to AetherSDR

The radio, DSP and protocol engine is AetherSDR's: this fork adds a mobile
build option, iOS platform guards and a new touch client on top, plus a few
engine additions that were offered upstream: beat cancel (BC) and
per-stream VITA packet-loss tracking. FT8 / FT4 use the MIT-licensed
[ft8_lib](https://github.com/kgoba/ft8_lib) (in `third_party/ft8_lib`; its
contest and DXpedition message decoding added after WSJT-X 2.7). For the
desktop application (Linux, macOS, Windows), downloads, supported radios and
the full feature list, see the upstream project:
**https://github.com/aethersdr/AetherSDR**

Upstream issue [#3128](https://github.com/aethersdr/AetherSDR/issues/3128)
plans a mobile client (AetherLink). OksaSDR is a standalone alternative and
goes its own way, taking upstream engine changes when they are useful.

## Privacy, license, contact

- Privacy: the app collects no personal data. See [mobile/PRIVACY.md](mobile/PRIVACY.md).
- License: GPLv3, like AetherSDR ([LICENSE](LICENSE), [THIRD_PARTY_LICENSES](THIRD_PARTY_LICENSES)).
- Questions and ideas: the [support page](https://oksasdr.oksa.fi/support) first.
- Contact: Niko Oksa, OH6OKSA, oh6oksa@gmail.com. 73!
