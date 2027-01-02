# OksaSDR — User Manual

OksaSDR turns an iPad, iPhone, Mac, Android phone or tablet, Linux or
Windows computer into a complete FlexRadio client: panadapter and waterfall, all receive controls,
transmit (voice, CW, tune), FT8 / FT4 and RADE digital voice, a log, and
SmartLink or VPN remote operation, with no computer alongside.

This manual describes every function and how it works. Short answers to
common questions are in [Questions and answers](FAQ.md). The screenshots are
taken from the app connected to a real FLEX radio. The app's **Manual**
button (top row) opens this page. OksaSDR's own site is
[oksasdr.com](https://oksasdr.com).

- [Getting started: what each mode needs](#getting-started-what-each-mode-needs)
- [Operating by mode](#operating-by-mode): [SSB](#ssb-voice-usb-and-lsb), [CW](#cw), [AM and SAM](#am-and-sam), [FM and repeaters](#fm-nfm-dfm-and-repeaters), [FT8 / FT4](#ft8-and-ft4-digu), [RTTY](#rtty), [PSK31 / PSK63](#psk31-and-psk63-digu), [Olivia](#olivia-digu), [JS8](#js8-digu), [SSTV](#sstv-slow-scan-tv-pictures), [RADE](#rade-digital-voice-freedv), [in every mode](#in-every-mode)
- [Live translation](#live-translation): a station's speech in another language as English text
- [1. Connecting](#1-connecting)
- [2. The main screen](#2-the-main-screen)
- [3. Frequency, mode and the info panel](#3-frequency-mode-and-the-info-panel)
- [4. Meters and slices](#4-meters-and-slices)
- [5. Panadapter and waterfall](#5-panadapter-and-waterfall)
- [6. Split](#6-split)
- [7. Transmitting: PTT, KEY and TUNE](#7-transmitting-ptt-key-and-tune)
- [8. Controls](#8-controls)
- [9. Radio Setup](#9-radio-setup)
- [10. Notices and problems](#10-notices-and-problems)
- [11. Keyboard and Apple Pencil](#11-keyboard-and-apple-pencil)
- [12. Asking for help and reporting a problem](#12-asking-for-help-and-reporting-a-problem)
- [13. Android](#13-android)
- [14. Windows](#14-windows)

---

## Getting started: what each mode needs

What has to be set before each kind of operating, and where; the linked
sections tell the rest.

**Where things are.** **Controls** opens the control tabs (DSP, Audio, TX,
eSSB, CW, View, Spots, Prof, Mem, Log, FTx, FreeDV, Digi, and Amp with an
amplifier set up): on an iPad, Mac, computer or tablet in the
top row; on a phone the **Controls** button beside PTT at the bottom (in
landscape the ☰ button at the right end of the step row). **Setup** (Radio
Setup) is in the top row, on a phone and in a narrow window (most iPads in
portrait, a foldable's inner screen) behind **⋯**, as are **Manual** and
**Log**.

**Once, for everything**
- **Connect** ([1](#1-connecting)): by the radio's IP address or host name
  on the same network (several radios kept on a list), from anywhere over
  SmartLink, or over your own VPN or Tailscale.
- **A slice of its own**: the app opens one on the radio. When the radio's
  slices are all in use by other programs, *No slice* shows
  ([Notices](#10-notices-and-problems)).
- **Your callsign in the radio**: Setup → Radio → Callsign. FT8 / FT4, the
  CW memories' `{CALL}`, RADE's end of over, the DX cluster and the log
  take it from there. A radio without one offers *Set up* when you connect.
- **Your grid**: *My grid* in Radio Setup › Logging › Station, unless the
  radio has GPS. The
  FT8 / FT4 CQ, PSK Reporter, FreeDV Reporter and the log use it.

**Receive** needs nothing more: tap a band button. A band that stays
silent may have its slice muted: tap the speaker on the info panel.

**Transmit, in every mode**
- **A TX slice**: one slice carries the red **TX** tag; press and hold a
  slice for *Make TX slice*. The FTx band buttons set it themselves.
- **The radio's microphone input on PC** (this device): the app sets it
  when it connects. If another program switched it back, Controls → Audio
  (or TX) → **Microphone** → *This device*.
- **RF power**: Controls → TX. Try low power or a dummy load first.
- When transmit is not possible, the reason shows above PTT
  ([7](#7-transmitting-ptt-key-and-tune)).

**Voice (USB, LSB, AM, FM)**
- **The mode**: tap the mode beside the frequency. PTT does not key in
  DIGU / DIGL.
- **Microphone access**: the app asks once, when transmit first becomes
  possible (Android: on the first connect). Refused: allow it in the
  device's settings › OksaSDR › Microphone.
- **Mic level**: Controls → TX, with Mic on the left meter: speech peaks
  near −10 dB (phone microphones often need +10 to +20 dB).
- **A Bluetooth headset**: Controls → Audio → Audio output (*Auto* takes
  its microphone too).
- Then hold **PTT**, or make it a switch: Controls → TX → PTT *Tap on / off*.

**CW**
- **The mode** CW, and **Break-in** on (Controls → CW): with it off the key
  does not put the radio on the air.
- **Key**: the big button is a straight key; *Paddles* (Setup › Phone/CW,
  the CW tab's **Keying…**) gives dit and dah. Speed and pitch are on the CW tab, and the
  memories M1–M12 send `{CALL}` from the radio's callsign.

**FT8 / FT4**
- **The callsign** (above): without it the app decodes but does not call
  or answer. **The grid**: without it the CQ goes out without a locator
  and PSK Reporter waits.
- **The time** within about a second: online the app takes it from a time
  server by itself; offline set the device's Date & Time to automatic.
- Then Controls → **FTx** → a band button: the active slice becomes the TX
  slice, tunes to the band's FT8 (or FT4) frequency in DIGU and decodes. Tap a
  decode to answer it, or **CQ** to call. The power out follows the TX
  tab's RF power (TX level 0 dB); **Halt TX** stops at once. No computer,
  WSJT-X, DAX or mode setting is needed ([FTx](#8-controls)).

**RADE digital voice**
- **Microphone access** and **Mic level** as for voice, and **the callsign**
  (sent at the end of each over).
- Then Controls → **FreeDV** → *RADE*, and talk with PTT. *Report to
  FreeDV Reporter* (optional) also needs the grid.

**Logging** (optional): the Log tab logs every contact; import your
logbook there (ADIF) so FTx and the log know what you have worked. A
QRZ.com account fills in who each station is; Wavelog / Cloudlog,
Logger32 and a logging program that takes QSOs from WSJT-X (RUMlogNG,
MacLoggerDX, Log4OM…) get every QSO too ([Log](#8-controls)).

---

## Operating by mode

How each mode looks on the app and what you can do in it, step by step.
The pictures are a phone upright, connected to a FLEX; an iPad or a
tablet shows the same with the controls beside the display. Change the
mode with the mode button beside the frequency ([3](#3-frequency-mode-and-the-info-panel)).
What has to be set up first is in [Getting started](#getting-started-what-each-mode-needs).

### SSB voice: USB and LSB

| USB on 20 m | The TX tab |
|---|---|
| ![USB](manual/mode-usb.jpg) | ![TX tab](manual/tab-tx.jpg) |

**Receive**
1. Pick the band (band buttons) and the mode: USB on 20 m and up, LSB on
   40 m and down, by custom. The yellow edges on the display show the
   passband, on the right side of the carrier for the mode. With the
   [band plan lock](#band-plan-lock) on (PLAN by the mode) the app sets
   USB / LSB as you tune into a phone part, and CW in a CW part.
2. Tune: tap a station on the display (snapped to the step), drag inside
   the passband, use the step buttons under the display, or type the
   frequency (tap the frequency).
3. Shape what you hear: the width on the info panel (the mode's eight
   widths, 2.7K here), **AGC** (S / M / F), and the DSP flags (NR, NB,
   ANF, NRL, ANFL and the rest the radio has; tap one for its level). **BC**
   cancels steady carriers. RF gain, squelch, RIT and XIT are on the DSP
   tab; a notch (TNF) by holding a finger on the display.
4. A station speaks a language you do not know: [Live
   translation](#live-translation) writes it in English over the waterfall.

**Transmit**
1. Set **RF power** and **Mic level** on the TX tab: with Mic on the left
   meter, speech peaks near −10 dB.
2. Hold **PTT** and talk (or make it a switch: TX → PTT *Tap on / off*).
   The speaker goes quiet the moment you press, so receive never reaches
   the air; it comes back when you let go.
3. Optional: **PROC** (NOR / DX / DX+) for punch, **MON** to hear yourself,
   the **TX filter** (100-3100 Hz), the radio's TX equalizer (Audio) and
   this device's own processing on the **eSSB** tab (gate, EQ, compressor,
   de-esser, tube, exciter, reverb, in an order of your own).
4. **Voice keyer**: F1-F12 on the TX tab record and send voice macros
   (*Listen* plays one without transmitting). The **Macros** button by
   PTT opens them over the display, without scrolling the TX tab;
   **Repeat** there sends a slot again every few seconds (a CQ for a
   contest or POTA) until PTT, Stop or any key.
5. A headset: Controls → Audio → Audio output (Bluetooth, USB-C on
   Android, or the speaker).
6. **The calls pad** (since build 251 / Android and Linux beta 143, by
   Ian Gilchrist VK1HF): for a net or a pile-up with no pen at hand.
   Turn it on in Setup › App › **Calls pad**. In a voice mode or CW (CW
   since build 258, asked by Ian Gilchrist VK1HF) a call box by
   the frequency shows the call being worked (on a phone it moves to the
   flags line when the frequency row is full, and since build 258 where
   the top has no room for it, upright in CW or on its side, it shows at
   the spectrum's top left corner as on a tablet; on a tablet it takes the
   room at the end of the row, and where the row has none, as with the
   controls pinned beside the display, it shows at the spectrum's top left
   corner since build 255 (asked by Ian Gilchrist VK1HF); in an own layout
   it is a block of its own,
   *Calls pad*, under + Add). Up to five calls stand in order, *1 of 3*,
   **›** for the next, one marked net control (★). A tap opens the pad:
   add a call, tap the one on air now, **≡** to reorder, hold one
   to make it net control, change or remove it; **Clear** empties the pad,
   which otherwise stays on the device. Hold a call › **Name and note…**
   (since build 276, asked by Ian Gilchrist VK1HF) writes a name and a
   short note under it, *Liisa, ask about 6 m*; it stays on the pad and
   does not go into the log. A call goes into the log only
   when you ask: hold it in the pad › *Log this contact*, or swipe the call
   box sideways for the one on air. It is logged at once with 59 / 59 (change
   it later in the Log tab), after a few seconds in which **Undo** takes it
   back; a logged call keeps a ✓ on the pad.

   ![The calls pad with names and notes](manual/calls-pad.jpg)

### CW

| CW with the paddles | The CW tab |
|---|---|
| ![CW](manual/mode-cw.jpg) | ![CW tab](manual/tab-cw.jpg) |

**Receive**
1. Mode CW; a narrow width (500, 250 …) on the info panel. **APF** sharpens
   a weak signal further.
2. Tap beside a CW signal: the slice lands on it to the hertz. **Autotune**
   on the CW tab does the same for the signal in the passband.
   Tuning by hand, the **CW tuning indicator** shows how far you are
   (since build 276, asked by Sergio Landoni LU7YS; Setup › App › *CW
   tuning indicator*, off until you turn it on): seven boxes by the
   frequency and the offset under them. The middle box is the right place;
   lit to its right you are above the signal, to its left below it, each
   box about 13 Hz. **Green** is within 20 Hz, **orange** further off, and
   empty boxes mean no steady signal is heard. It looks up to 150 Hz each
   way inside the filter, and it does not tune by itself. Its colours can
   be changed under the setting. The calls pad uses the same place and goes
   first. It listens to the slice's receive audio, so a muted slice may
   show nothing.

   ![The CW tuning indicator by the frequency](manual/cw-tuning.jpg)
3. **Decoder** on (CW tab): the text runs along the top of the waterfall;
   the calls it hears are offered as *Heard in CW* on the Log tab.

**Transmit**
1. **Break-in** (QSK) on, on the CW tab: without it the key does not put
   the radio on the air. Set the **speed** and **pitch** there too, and
   the **Sidetone** (*On* and its level, apart from the receive volume:
   lower it when the key is too loud with the volume up for weak stations).
2. Key with the big button (a straight key) or choose **Paddles**: dit and
   dah take PTT's place (on a phone at the two edges, one per thumb);
   **Iambic** A or B, **Swap** for dah on the left. A hardware keyboard or
   a USB paddle adapter keys with Ctrl, Alt or [ ]. All of these are in
   Setup › Phone/CW (the CW tab's **Keying…** opens it).
3. **Memories** M1-M12 send text through the radio at the set speed
   (`{CALL}` is your callsign, `{HIS}` the call in the Log tab, `{NR}`
   the contest serial number); on a
   keyboard F1-F12 (⌘1-⌘0 without F-keys), Esc stops. **Live** sends
   letters as you type. The **Macros** button by PTT opens the memories
   over the display, with the call being worked; **Repeat** there sends a
   memory again every few seconds until KEY, Stop or any key.
4. **Prosigns** are typed as one character each, in the CW tab's text, in
   Live and in the memories; the radio's keyer sends them as one sign, as
   SmartSDR's CWX does: `=` BT, `+` AR, `(` KN, `&` BK, `>` SK (since
   build 228; before it the SK key put `$`, which the radio sends as SX and
   sounds as V U: FlexRadio moved CWX to the WinKeyer table in 2025). Give `+`
   a space before it or put it at the end of a word: a `+` right in front
   of a word makes that word faster instead (and `-` slower). Since build
   226 the CW tab has a key for each under the text, **BT AR KN BK SK**,
   and the memory editor too (thanks Ian Gilchrist VK1HF): a key puts its
   character at the cursor, and with **Live** on sends the prosign at once.

### AM and SAM

| AM on 40 m |
|---|
| ![AM](manual/mode-am.jpg) |

1. Mode **AM**, or **SAM** (synchronous AM: steadier under fading and with
   one sideband chosen). The passband sits centred on the carrier; pick a
   width up to the widest the radio offers (6K here).
2. Tune by a tap on the carrier; the step buttons move by the step.
3. Transmit with PTT as in SSB. The **carrier** level is on the TX tab in
   AM, SAM and DSB, with the mic level and power.
4. A broadcast or a station in another language: [Live
   translation](#live-translation) writes it in English. A strong broadcast
   station is the easiest one to read.

### FM, NFM, DFM and repeaters

| FM on 10 m | The TX tab's FM repeater section |
|---|---|
| ![FM](manual/mode-fm.jpg) | ![FM repeater](manual/fm-tx.jpg) |

1. Mode **FM** (wide), **NFM** (narrow, 12.5 kHz channels) or **DFM**. On
   VHF and UHF use a transverter band (the band buttons after 6 m): type
   *439.000* to tune 439 MHz.
2. **Squelch** (DSP tab) keeps the speaker quiet between signals.
3. With an FM step (STEP, e.g. 12.5 kHz) the step buttons move by the
   step, 100 kHz, 1 MHz and 10 MHz, always on the channel grid.
4. **Repeaters** (TX tab, in FM modes): **Offset** Simplex / − / +, the
   **shift** (0.6, 1.6, 5.0, 7.6 MHz or your own) and **Tone** CTCSS with
   its frequency. The radio transmits on the frequency moved by the offset
   and sends the tone; receive stays on the frequency shown.
5. Talk with PTT as in SSB.
6. [Live translation](#live-translation) works on FM too, and a full-strength
   repeater is easy for it to read.

### FT8 and FT4 (DIGU)

| FT8 on 20 m | The FTx tab |
|---|---|
| ![FT8](manual/ft8-running.jpg) | ![FTx](manual/tab-digi.jpg) |

1. Controls → **FTx** → a band button: the active slice becomes the TX
   slice, goes to the band's FT8 (or FT4) frequency in DIGU and decodes.
   No computer, WSJT-X or DAX.
2. The decodes come at the end of each slot, coloured as in WSJT-X; **Show**
   filters them (CQ, CQ POTA, New, New DXCC, New call). Worked before
   counts the Log tab's log, and your Wavelog or QRZ.com logbook with
   **Worked before from the logbook** on, or a **Shared ADIF file** (Log tab).
   Where the station's grid is known (from its CQ or first call, or an
   earlier decode of the same call), the row ends in the bearing from your
   grid, for turning the antenna, and the distance too where the row has
   room (*298°* or *298° 6245 km*); the message keeps its room, so a long
   row on a narrow phone shows neither. A screen reader says both (since
   build 230 / Android beta 129; thanks Ranjith VU2OY). The bearing is to
   the station that sent the grid (on *TO9W 5X7W KJ60* to 5X7W, not to
   TO9W), always the short path, and your own transmission's row shows
   none (its grid is yours; since build 236).
   **Who is it?** Press and hold a decode, or click it with the mouse's
   right button (from build 272, asked by a TestFlight tester): a card opens
   under the row with the station's name, QTH and country, grid, distance
   and bearing, CQ zone, LoTW / eQSL, and whether you have worked it before.
   **Answer** on the card calls the station, as a tap on the row does; a tap
   beside the card closes it and nothing is sent. The name and QTH come from
   QRZ.com (Radio Setup › Logging); without an account the card shows the
   country from the prefix. The Log tab's own fields are left as they are.

   ![A station's card under its decode: name, QTH, country, grid, distance and bearing, and Answer](manual/ft8-card.jpg)

3. **Answer**: tap a decode. The app calls, runs the QSO (report, R-report,
   RR73, 73) and logs it. Answering a CQ, the first message carries your
   grid, as WSJT-X's Tx1; with **Answer a CQ with** › *Report* in Setup ›
   FTx it is the report at once (*W1AW OH6ABC -14*, as WSJT-X's Skip Tx1;
   since build 242 / Android beta 136, asked by Dean Landis II N7VBN).
   Only with a standard call of your own: a nonstandard one (OH6OKSA)
   rides the report as a hash that the other station cannot read until it
   has had the call in full, so its first message still sends the call.
   Hound mode keeps its own call. A tap on a row sent **to you** answers it
   with the message that follows, as WSJT-X's double-click (since build 261,
   Vesa Laulumaa OH6HPS): a report gets your R-report, an R-report your RR73
   and RR73 / RRR your 73 (each closing one logged once); a 73 needs
   nothing more and the status line says that QSO is done. A tap on the station's **spot** in the display
   calls it too (since build 223 / Android beta 123): at once when it was
   heard in the last two minutes, else the app shows *… : called when heard*
   and calls from its next decoded transmission. Up to three spots can wait
   at once (since build 251 / Android and Linux beta 143, asked by Sloan Davis N3UPS): *Called when
   heard: D8JJ2 · VK9XY · 3B8M*; the first one heard is called and the
   others wait for the QSO's end. Tap a waiting spot again to take it out;
   a fourth pushes the oldest out. **Halt TX** ends the wait.
4. **Call CQ**: **CQ** (in the **CQ slot** you choose); **Keep CQ** goes
   back to CQ after each QSO. **CQ to** (FTx settings) directs it: *CQ DX*,
   *CQ NA*, *CQ EU* or your own.
5. **Answer CQ** answers CQs by itself: the rarest first, five calls a
   station (**Answer CQ calls each station … times** in Setup › FTx,
   2 to 20), then the next. **Auto stops after … min untouched** (Setup ›
   FTx) is how long Answer CQ and Keep CQ go on without a touch on
   the app.
   **Out of the front** (since build 241; Ranjith VU2OY, whose screenshot
   ended a QSO): on a phone or tablet a QSO lives through a moment when
   something of the system's covers the app (a screenshot's preview,
   Control Center, a prompt): a transmission under way stops, nothing new
   goes out, and the next slot of yours is sent once the app is in front
   again. After 30 seconds out of the front, or as soon as the app is in
   the background, FT8 / FT4 stops, **Answer CQ**, **Keep CQ** and a wait
   for a station too: nothing is sent while the app is away. On a computer
   (Linux, and the iPad app on a Mac) FT8 / FT4 goes on while another
   window has the keyboard.
6. **Halt TX** stops at once. When the radio refuses to transmit (its
   interlock: a PA or return-loss fault, too high an SWR), the sequence
   stops by itself and says *Stopped: the radio refused to transmit*, with
   the radio's reason in the notice (since build 267; before, it went on
   keying every slot). So do a macro repeat, a text or JS8 message, the
   SWR sweep and ATU pre-tune. Pick a clear TX frequency by dragging the red
   TX band on the display or with **Free**; **TX level** sets the drive
   (0 dB = the TX tab's power); **Report to PSK Reporter** (Setup › FTx)
   shows where you are heard. **Keep TX on the TX slice** (Setup › FTx,
   since build 233 / Android beta 130; asked by Alexander DL5VZ for
   QO-100) is for a station that receives on one slice and transmits on
   another (a satellite's down- and upconverter, a transverter): an answer
   to a station heard on the receive slice goes out from the TX slice, and
   the Digi tab's band buttons leave TX where it is. The TX slice's tag
   shows a lock while it is on.
7. FT4 the same with **FT4**. On a band's FT8 frequency **FT4** moves the
   slice to the same band's FT4 frequency and **FT8** back (40 m: 7.074 and
   7.0475; since build 247 / Android beta 139); a slice elsewhere, such as
   a DXpedition's own frequency, stays, as on 160 m, which has no FT4. The
   FT4 band buttons follow WSJT-X's list: 60 m is 5.357 for both, 2 m FT4
   144.170 (since build 248 / Android beta 140). PTT is hidden while decoding (the app keys
   the radio itself), and in DIGU / DIGL whenever nothing there keys by it
   (voice PTT does not key in DIGU / DIGL; RADE keeps it, and RTTY or PSK
   in DIGU keep the row for their Macros; since build 245). Details:
   [FTx](#8-controls).
8. **A DXpedition (Hound, FT8)**: on the Fox's announced frequency (never
   the usual FT8 one), FTx settings → **DXpedition** → **Hound**, then tap
   the Fox's CQ or a message from it (below 1000 Hz). The app calls it in
   the odd slot at 1000 Hz or higher, four times (tap it again to go on);
   when the Fox sends your report, the app answers R+report by itself on
   the Fox's frequency, and the Fox's RR73 logs the QSO. **All Hz** shows
   the Hounds above 1000 Hz too. With a nonstandard call (such as
   OH6OKSA) a WSJT-X Fox does not complete the QSO. Details:
   [FTx](#8-controls).

   ![Hound on the FTx tab](manual/ft8-hound.jpg)

### RTTY

| RTTY on 20 m | The RTTY panel |
|---|---|
| ![RTTY](manual/mode-rtty.jpg) | ![RTTY panel](manual/rtty-panel.jpg) |

Amateur RTTY is 45.45 baud with a 170 Hz shift, the mark the higher radio
frequency. Received as audio tones (AFSK), the mark is 2125 Hz and the
space 2295 Hz on the lower sideband; on the upper sideband the same tones
come the other way round. Lower sideband is the tradition, but many
stations run AFSK on the upper sideband: on the air the signal is the same
as long as the mark stays the higher frequency, so either way receives it.

A **band** button under Mode (since build 258, thanks Ian Gilchrist VK1HF)
tunes to the band's usual RTTY frequency (3.590, 7.040 (7.080 in Region 2),
10.143, 14.085, 18.105, 21.080, 24.925, 28.080) in the way chosen below,
the display centred on the signal's tones.

1. Controls → **Digi** → **Receive in**: **RTTY (LSB)** is the radio's RTTY
   mode, lower sideband, the frequency shown the mark (the standard; an
   RTTY spot uses it too). **DIGL** and **DIGU** receive AFSK RTTY on the
   lower or upper sideband, the frequency shown the carrier; on DIGU the
   decoder takes the mark from the upper tone by itself. DIGL and DIGU stop
   FT8 / FT4 decoding (they use the same modes), and starting FT8 / FT4, or
   another mode, ends RTTY there. Switching between the three keeps the
   station being received tuned in (the slice moves so its mark stays on
   the mark tone). An RTTY spot keeps DIGL / DIGU and tunes so its mark
   lands on the mark tone. Around 14.080-14.090 on 20 m.
2. **Tap the signal** on the display (either of its two traces, or between
   them): the slice tunes so the mark and space land on their tones (the
   mark on the shown frequency in the RTTY mode; 2125 Hz below it in DIGL;
   2295 Hz above it in DIGU) and the text runs along the top of the
   waterfall. **Autotune** on the tab does the same after tuning by the
   steps.
3. **Operating** (the Digi tab, under the text): **Call** shows the call
   being worked (the Log tab's, as on the CW tab) and the calls the text
   holds (after DE, or twice) as buttons; a tap picks one, ✕ clears it.
   The **macros** (F1-F8 or ⌘1-⌘8 on a keyboard, or the **Macros** button
   by PTT) follow fldigi's set and the QSO
   bpsk31.com describes: **CQ** ("CQ CQ CQ DE OH6OKSA x3 PSE K"),
   **Answer** ("HIS HIS DE OH6OKSA x3 KN"), **QSO** (the report and BTU),
   **BTU**, **73 SK**, **QRZ?**, **AGN?** and **Locator**. A tap sends one,
   press and hold edits it (its name and text, with a line showing what
   it sends to the call being worked; **Default** puts the original in
   the fields, **Save** keeps it). In a macro {CALL} is your call, {HIS} the call being
   worked, {NAME} its first name from the lookup, {RST} 599, {GRID}
   your locator and {NR} the contest serial number (as in the CW memories,
   below: the same counter, *Serial numbers* in the macro editor). **Text to send** and **Send** (or Return) send a line;
   sent while text is going out, a macro or a line follows without
   unkeying. **Stop** (or Esc) stops at once. **Log QSO** puts the call being
   worked into the log as RTTY on the signal's mark (599 both ways; the
   Log tab for anything more), starting when its call was picked.

   ![Operating on the Digi tab](manual/digi-operating.jpg)

4. **Transmitting**: from this slice, which must be the TX slice, at the
   FTx tab's TX level, with the speech processor off while it sends. RTTY
   goes out as audio tones in all three ways, the mark always the higher
   radio frequency (Reverse is only for receiving); a short mark and two
   LTRS before the text, so the other station's decoder is in step. The
   transmitted text shows in the text as [TX] lines.
5. The receive settings below: **Decode on / off**, shift (*Auto* = the
   radio's in the RTTY mode, 170 Hz in DIGL / DIGU), speed (45.45 baud for
   amateur RTTY), **Reverse** for a signal sent the other way round, the
   mark tone, **Squelch** (holds back the letters noise makes), **Clear**.
   The status line says how it listens (e.g. *DIGU, mark 2295 Hz, space
   2125 Hz*), when it has locked on and when it transmits. A tap on the
   text line over the waterfall opens the receive settings over the
   display; with decoding off the line says so, and the tap still opens
   them.
6. **Logging** from the Log tab too: a QSO logged while RTTY is received
   goes in as RTTY on the signal's mark frequency, the same whichever way
   it is received (in DIGL / DIGU not DATA on the carrier, 2 kHz away).

### JS8 (DIGU)

![JS8 on 40 m](manual/tab-js8.jpg)

JS8 (JS8Call's Normal mode: 15 s periods on UTC, 8-FSK about 50 Hz wide)
through JS8Call-improved's modem and message layer, since the Christmas
build (asked by Ian Gilchrist VK1HF):

1. Controls › Digi › **Mode**: **JS8**. The slice goes to DIGU, and the band
   buttons above take JS8's frequencies (7.078, 14.078 MHz … as JS8Call's).
2. The calls heard, newest first, with their SNR and how long ago: a tap
   makes that call the one your text goes to (**To**). Below, the band's
   activity: each station's text in one row by its audio frequency; a tap
   on a row with a call does the same.
3. Type your text and tap **Send** (to the call in **To**, or to everyone
   with none); **CQ** calls everyone with your grid, **HB** sends a
   heartbeat with your grid (your locator in Radio Setup › Logging ›
   Station); **TX Hz** is where you transmit. A text goes from the next
   period, a long one over several; **Stop** ends it, **Clear** empties the
   activity.

### PSK31 and PSK63 (DIGU)

![PSK31 on 20 m](manual/mode-psk.jpg)

PSK31 (G3PLX's keyboard mode, 31.25 baud, about 60 Hz wide) and its faster
PSK63 run in DIGU, upper sideband, as the standard has them: around 14.070
on 20 m (7.040, 3.580, 10.142, 18.100, 21.070, 28.120 on the other bands).
Many signals share a few kilohertz, each on its own audio frequency in the
passband, so the slice stays put and the decoder is moved to the signal.

1. **Choose PSK31 or PSK63** on Controls › Digi (**Mode**): the slice goes to
   DIGU and FT8 / FT4 decoding stops (starting FT8 / FT4 again takes the
   slice back for them). Tune the slice about a kilohertz below the
   signals (e.g. 14.0695 for 14.070-14.073), or tap a **band** under Mode
   (since build 258, thanks Ian Gilchrist VK1HF): the slice goes to that
   band's usual PSK frequency and the display shows the 0-3 kHz above it,
   where the signals are. The frequencies follow the IARU region of the
   band plan chosen in Setup › App (Region 2 and the ARRL / RAC plans:
   7.070 and 1.807; Regions 1 and 3, the SSA and WIA plans: 7.040 and
   1.838; 6 m 50.305 in Region 1, 50.290 in Region 2).
2. **Tap a signal** on the display: the decoder goes to its centre (a green
   band as wide as the signal marks where it listens, with its audio
   frequency, e.g. *PSK31 1590*), and **AFC** holds it within 25 Hz as it
   drifts; −10 / +10 under **Carrier** move it by hand, and a tap on the
   carrier between them types it in hertz (since build 261). The text runs on
   the Digi tab and along the top of the waterfall; **Squelch** keeps band
   noise out of it between transmissions. **RSID** (beside Squelch, since
   build 260, asked by Ian Gilchrist VK1HF) is fldigi's mode identifier: on,
   the app listens for the short burst of tones (about 1.4 s) a station
   sends before its text, goes to its mode and centre (an Olivia
   combination, PSK31 or PSK63, RTTY 45, 50 or 75 baud) and writes
   *[RSID: Olivia 16/500 at 1500 Hz, receiving it]* in the text; and each
   transmission of yours starts with the identifier of what you send, as
   fldigi does. A locked Olivia centre stays where it is. The RSID code is
   fldigi's (Dave Freese W1HKJ, Stelios Bounanos M0GLD, John Douyere VK2ETA;
   GNU GPL v3), as Olivia's is. **Text at top** (beside Squelch,
   since build 261, asked by Ian Gilchrist VK1HF) moves that line, and CW's,
   to the top of the spectrum, left of RF GAIN, so the waterfall's newest
   lines, where a new transmission starts, stay in sight; it covers the dB
   scale's top numbers. A phone on its side keeps the line between the
   display's buttons, as its spectrum is too low for it. A PSK spot on the display puts
   the Digi tab in PSK31 (or PSK63) and tunes so the signal sounds at the
   carrier, then onto the signal itself.
3. **Operating** is as in RTTY (above): the calls heard as buttons, the
   eight macros (F1-F8, ⌘1-⌘8, the **Macros** button by PTT), **Text to
   send**, **Stop**, **Log QSO**.
   PSK has lower case, and most PSK operators type in it.
4. **Transmitting**: on the frequency received (where AFC holds the
   station), as fldigi sends; from this slice, which must be the TX slice,
   at the FTx tab's TX level with the speech processor off. Keep the ALC at
   zero: an overdriven PSK signal splatters over its neighbours. A run of
   phase reversals before the text and a steady carrier after it let the
   other station's decoder lock on and off; the band turns red while
   sending.
5. **Logging**: Log QSO and the Log tab put PSK31 / PSK63 in the log on the
   signal's own frequency (ADIF mode PSK, submode PSK31 or PSK63).

### Olivia (DIGU)

Olivia (Pawel Jalocha's MFSK mode, since build 258; asked by Ian Gilchrist
VK1HF) spreads each character over many tones and a long block with error
correction, so text comes through far below the noise, slowly. The app
receives and sends it with fldigi's own MFSK code. Both stations need the
same tones and bandwidth.

1. **Choose Olivia** on Controls › Digi (**Mode**): the slice goes to DIGU
   and FT8 / FT4 decoding stops. **Tones / bandwidth** right under it:
   **8/250** (the usual calling standard), **8/500**, **16/500**,
   **16/1000** or **32/1000**, each with a word on what it is for inside
   (narrow, common, robust, fast, weak sig.); the other station's choice
   decides. **More** at the row's end has fldigi's other standard
   combinations (4/125 to 64/2000) and shows the one chosen there; a press
   and hold on **Olivia** opens a short guide to them (since build 261,
   asked by Ian Gilchrist VK1HF).
2. A **band** button tunes to the band's usual Olivia calling frequency
   (the Olivia Digital Mode group's list: 3.5815, 7.0385, 10.1415, 14.0715,
   18.0975, 21.0715, 24.9215, 28.1215; 160 m 1.8375, in Region 2 1.8255)
   with the signal's centre at 1500 Hz.
3. **Tap the middle of a signal** on the display: the decoder listens there
   (a band as wide as the signal marks it) and finds the signal within the
   band's width by itself, so no AFC is needed. **Centre** −10 / +10 moves
   it by hand, and a tap on the centre between them types it in hertz
   (since build 261, asked by Ian Gilchrist VK1HF). **Lock** at the row's
   end keeps the decoder on that centre (it searches two tone spacings round
   it instead of eight) and a tap on the display no longer moves it. The status says where it is received and its S/N; the text
   appears after a few seconds, a block at a time (8/250: about 2 s a block,
   several blocks late), and noise can print a few wrong letters around a
   transmission.
4. **Operating** is as in PSK: macros (with **Repeat**), the text field,
   **Send**, **Stop** and **Log QSO**. The text goes out on the centre set,
   with Olivia's start and end tones at the band's edges, as fldigi sends.
5. **Logging**: ADIF mode OLIVIA with the submode, e.g. *OLIVIA 8/250*.

### SSTV (slow-scan TV pictures)

Pictures sent and received as audio, in the usual SSTV modes (asked by
Charles Reiche N3CRT; since build 245 / Android and Linux beta 137). SSTV is
heard on the slice's own sideband: the calling frequencies are 14.230 MHz
USB (20 m), 21.340 and 28.680 USB, and 7.165 (Europe) or 7.171 and 3.735 /
3.845 MHz LSB.

1. **Choose SSTV**: Controls › Digi › Mode › **SSTV**. FT8 / FT4 decoding
   stops (SSTV and the text modes share the receive audio). The slice keeps
   its mode (USB or LSB, also DIGU, DIGL or FM).
2. **Receive**: with **Decode on**, every picture is taken by itself: its
   mode from the VIS code that starts it, or, when the start was missed,
   from the length of its lines (the top is then lost: *joined late*). The
   picture is drawn line by line; the line above it says the mode, the
   line and the tuning error in Hz. **Auto** takes every mode; a mode
   chosen there takes only that one. **Stop** ends a picture where it is.
   Martin M1 / M2 / M3 / M4, Scottie S1 / S2 / DX, Robot 36 / 72 and
   24 / 12 / 8 B/W, PD-50, 90, 120, 160, 180, 240 and 290, Wraase SC-2 120
   / 180 and Pasokon P3 / P5 / P7 are read. Each line is placed by its own
   sync, so a sender's sound card that runs a little fast or slow gives a
   straight picture.
3. **Pictures kept**: every picture received or sent is kept (the newest
   100) in an SSTV folder beside the log, in the app's folder in Files on an
   iPhone or iPad; the strip under the picture shows them, newest first. A
   tap shows one with **Share**, **Delete** and **Live** (back to the
   picture coming in). The pictures are not put in your photo library.
4. **Send**: the slots **F1**–**F8** hold your pictures, as the voice
   keyer's slots hold your messages. Press and hold a slot for its
   **Picture…** (on an iPhone or iPad Apple's photo picker, on Android its
   picker for images, on Linux a file), **Camera…** (on a device with a
   camera: an iPhone or iPad, or Android's own camera app; the first time it
   asks for the camera permission),
   its **Name** and **Clear**; an empty slot asks for a picture when
   tapped. A tap on a slot with a picture sends it from the TX slice, in
   the mode on the button beside the text field (Martin M1 unless chosen),
   filled to the mode's shape, with the text from the field written over
   its top left ({CALL} is your callsign, as in the macros). Over them
   **Mode · 1:54** says how long a picture takes in that mode and **On the
   picture:** the text as it will go out, the macros filled in (in orange
   when one cannot be, with where to fix it). The status says the seconds
   sent; **Stop** ends it. **CW ID** at the end of the row (since build 255,
   asked by Charles Reiche N3CRT): *Off* by default; tap it for **On**, the
   **Speed** (15, 20, 25 or 30 WPM; 20 unless chosen) and the **Tone** (800,
   1000, 1200 or 1500 Hz; 1000 unless chosen, as MMSSTV's CW ID). On, each
   picture ends with "DE" and your callsign in Morse a quarter second after
   it, in the same transmission (about 6 s at 20 WPM, counted in the
   status's seconds); the button shows the speed. Without a callsign (Setup
   › Radio) the picture goes alone and a notice says why.

   ![SSTV Send slots](manual/sstv-send.jpg)
5. **Power**: an SSTV picture is a full carrier for 36 s to almost 5 min.
   **Digital max** (TX tab) holds the power while it goes, in any sideband;
   the power comes back after. The speech processor is off while it sends.

![SSTV on the Digi tab](manual/mode-sstv.jpg)

### RADE digital voice (FreeDV)

| RADE on 20 m | The FreeDV tab |
|---|---|
| ![RADE](manual/rade-on.jpg) | ![FreeDV](manual/tab-freedv.jpg) |

1. Controls → **FreeDV**: the list shows who is on RADE (from FreeDV
   Reporter); tap one to tune there (the view centres on the filter once
   RADE or the station's sideband is set), or tune 14.236 MHz yourself.
2. **RADE** on: the slice goes to DIGU and the app decodes. The button
   beside it shows the RADE version and a tap changes it (since the
   Christmas build; asked by Wolfgang DJ3CW and Scott W5SLS): **V2**, the
   default, is FreeDV 3.0's (DIGU on every band; the callsign goes out
   during the over, so a station's call shows while it talks); **V1** is
   FreeDV 2.4's and other apps' (DIGU or DIGL by band; the call when the
   over ends). V1 and V2 do not hear each other, so a tap on a FreeDV
   Reporter station takes its version. With V2 a station heard more than
   about 31 Hz off says *RADE V2 heard above: tune up ▲* (or *below: tune
   down ▼*), as FreeDV 3.0's arrows do.
3. Talk with PTT as in SSB (mic level as for voice); your callsign goes out
   with each over.
4. **Report to FreeDV Reporter** puts you on qso.freedv.org (needs your
   grid).

### In every mode

#### Band plan lock

For everyday operating the band plan can choose the mode: turn on **Band
plan lock** in the mode list (tap the mode by the frequency) or in
Setup › App (the View tab's **Theme, text size, band plan…**). While it is on, **PLAN** shows by the mode (under it on
a phone); a tap on PLAN turns the lock off. It uses the band plan chosen
in Setup › App (*ARRL (US)*, *IARU Region 1* …; with the strip *Off*,
the one last chosen), on HF (below 30 MHz).

- Tuning into another part of the plan sets its mode: **CW** in a CW
  part, **LSB** below 10 MHz and **USB** above (and on 60 m) in a phone or
  all-mode part. E.g. 14.250 USB, then 7.210 LSB, then 7.030 CW. Also
  from a digital mode: DIGU tuned into the phone part becomes USB.
- A **CW part** allows only CW, a **phone part** (ARRL's PHONE, SSB) the
  voice modes (LSB, USB, AM, SAM, FM; DIGU / DIGL with RADE on). Another
  mode is dimmed in the mode list; choosing it, or a spot or memory
  bringing it, gives a notice and the part's mode.
- An **all-mode part** (IARU's ALL) sets the sideband but allows any mode
  (FT8 on 7.074 in Region 1 stays DIGU); data, beacon and mixed parts
  allow any mode and set none. Nor do the all-mode rows a plan gives to
  digimodes (in *IARU Region 1* and *SSA (Sweden)*: 1.840–1.843,
  3.600–3.620, 7.050–7.060, 14.101–14.112, 18.111–18.120, 24.931–24.940
  and 29.200–29.300 MHz; most of them read DIGI on the strip before build
  212 / Android beta 118): a DIGU slice tuned into them stays DIGU.
- Inside a part the mode you chose stays while you tune.
- For a contest that uses the whole band, turn the lock off (tap PLAN):
  any mode on any frequency.

| PTT and the transmit lock (TX tab) |
|---|
| ![Lock](manual/tx-lock.jpg) |

- **Transmit lock** (TX tab → Lock): in standby (SB) nothing transmits
  until you hold PTT, KEY, Space, TUNE or CQ for a second; then it stays
  unlocked (OA) for five minutes after your last transmission.
- **Macros** by PTT: the mode's memories or macros over the display
  ([7](#7-transmitting-ptt-key-and-tune)).
- **VOX** (voice modes, since build 259), **TUNE**, **ATU** and **MEM** on the info panel's second row (since build
  228 / Android beta 128; no longer on the TX tab), TUNE at the tune power; **Split**
  ([6](#6-split)); memories (Mem tab), spots and the DX cluster on the
  display; **REC** / **PLAY** of the slice in the info panel's row; the
  **Log** tab for every contact.
- **Worked before and dupes** in every mode count this app's log and,
  with **Worked before from the logbook** on (Log tab: Wavelog, QRZ.com
  Logbook) or a **Shared ADIF file** chosen, every QSO in those, each
  contact once: a call typed in the Log tab says how many times it was
  worked and whether it is a dupe on this band and mode (SSB, CW, AM, FM,
  RTTY, RADE, FT8 alike), and the FTx colours and New call / New DXCC know
  them too. Every QSO you log goes to each of them.

---

## 1. Connecting

![Connection page](manual/connect.jpg)

The first page lists the ways to reach a radio. A tap on **OksaSDR** at
the top opens the app's own site, oksasdr.com (what the app is, this manual, the
downloads; since build 230 / Android beta 129).

- **On this network** — FlexRadios found on the local network, on every
  device (an iPhone or iPad too: build 230 carries Apple's Multicast
  Networking permission). Tap a radio's card, or its
  **Connect ›**, to connect: *Connecting…* and **Cancel** open right under
  the card you tapped, and a connect that fails says why there (on every
  list of this page: this network, SmartLink and the saved radios; since
  build 233 / Android beta 130, before at the top of the page). On a phone, and in any
  narrow window, a card gives the radio's name its first row (two lines
  when it needs them) and **Connect ›** sits under it, so a long name is
  whole (since build 214 / Android beta 119). **Connect ›** keeps its own
  size when the device's text size is large, so the line beside it (the
  radio's state or address) stays whole (since build 215 / Android beta
  120). *OksaSDR Demo* is a built-in receive-only demo radio for trying
  the app without a radio; **Demo**, at the right of **Check the
  connection**'s row, shows it (lit) or hides it, remembered (thanks Ian
  Gilchrist VK1HF; since build 230 there, so the network's heading line
  holds only its heading).
- **SmartLink (remote)** — sign in with your FlexRadio SmartLink account
  to use your radio from anywhere. The sign-in is kept on this device only
  (the iOS Keychain; on Android, encrypted under a key in the Android
  Keystore; on Linux the desktop's Secret Service, or a file only you can
  read; on Windows the Windows Credential Manager); the password is never
  stored. Without a network, or while
  SmartLink's server does not answer, the sign-in stays: *SmartLink server
  not reachable. Retrying…* shows, and the app tries again by itself (at
  once when the network or the app comes back); only SmartLink refusing it
  asks you to sign in again. Moving to another network while the app runs
  (Wi-Fi to the mobile network or a phone's hotspot, and back) makes the
  connection to SmartLink again at once, and a remote session that drops
  connects again by itself: *Connecting…* shows meanwhile, with **Cancel**
  beside it to stop. Since build 249 a remote session that still receives
  the radio's data after the device reports a network change is kept as
  it is (some phones report the network gone and back every few minutes
  while their Wi-Fi works; thanks Jim Popelarski W5WN), and RADE that was
  on goes on again after a reconnect the app made by itself. A session that ended without your own Disconnect
  says why on this page (since build 204): *The connection ended: the
  radio closed the connection.*, *…: no answer from the radio to 5
  pings.* (15 over SmartLink since build 226, so a remote path that stalls
  for a few seconds keeps the session; thanks Charles Reiche) and the like, and every end goes into the log with its cause
  (*disconnect: the ⋯ menu's Disconnect (asked)*), so a report tells a
  dropped session from a tap on Disconnect. This works with the app in the background too (the
  radio's audio playing on, the screen off or another app in front): on
  iPhone and iPad the app asks iOS for time to finish the reconnect, which
  takes about 10 s, so the audio comes back without opening the app; on
  Android the *Reconnecting to the radio…* notification stays while the
  app tries, for at most 10 minutes (since build 272). While the app is
  in the background the radio sends it next to no spectrum and waterfall,
  only the audio at full rate, which saves data and battery, and the app
  waits 15 s for an answer before it calls the link lost; back in front
  your own FPS and waterfall speed return at once (since build 272), on
  every band you come to (since build 276).
  After a reconnect in the background the page itself is built only when
  you open the app, a moment after it shows, so the audio does not wait
  for it (since build 272). If the radio no longer has the app's slice then (a
  radio that takes one station still holding the old session), the app
  makes it again on the frequency, mode and filter it had. And when the
  radio gives the app a slice from its own memory on another band (an
  older state, after a session it lost while you were in a phone call),
  the slice goes back to the frequency, mode and filter it had (since
  build 224 / Android beta 124; reported by Ranjith Unnikrishnan: 40 m
  SSB before a call, 15 m CW after it). This holds for the app's own
  reconnect and for a connect you make by hand afterwards, within two
  hours, on the same radio. Since build 225 / Android beta 125 it holds
  also after your own Disconnect and after the app was closed or ended
  by the system in the background (the slice is kept in the app's
  settings): the next connect to the same radio within two hours puts
  the slice back where you left it, instead of the radio's memory
  (Ranjith again: 15 m CW at every new session). With two stations,
  Setup › App › **Slice follows me** *On* (since build 255, asked by Ian
  Gilchrist VK1HF) takes the frequency, mode and filter over to the other
  radio too: a connect to another radio within two hours puts its slice
  where you were on the last one (HF and 6 m; *Off*, the default, each
  radio comes back where it was on it). A phone call takes the
  audio and the microphone while it lasts; to keep calls out of a QSO,
  switch on the device's own **Do Not Disturb** (Android) or a **Focus**
  such as Do Not Disturb (iPhone, iPad) while you operate, with the
  callers you want let through. The app does not switch it itself (asked
  by Ian Gilchrist VK1HF; since build 254 this line). The eye in the password field
  shows what you typed (dots again when you leave the field); the QRZ.com
  password and the Wavelog / Cloudlog API key have the same eye. The
  logbook address and the Wavelog / Cloudlog and QRZ.com Logbook API key
  fields have **Paste** inside them (since build 228 / Android beta 128):
  the clipboard's text in with one tap, also on a Mac, where the iPad
  app's fields took no paste (thanks Ranjith Unnikrishnan VU2OY).
  **Forgot password?** under the password field (since build 215 /
  Android beta 120; asked by Bob Manley WB3BOB): type your SmartLink
  e-mail, tap it and answer *Yes*, and FlexRadio's sign-in service mails a
  reset link to that address. The new password is set on the page the
  link opens, never in this app; then sign in here with it. The line under
  the button says how it went: *Sent…*, or why not (no account with that
  e-mail, too many requests, the service not reached). **Sign out** takes two taps
  (the first turns it into *Sign out?* for three seconds), so an accidental tap
  does not sign you out. Each radio's card says whether it is free
  (*Available*) or *In use by* and the station using it (e.g. another
  computer running SmartSDR).
  **Several accounts** (idea: Ian Gilchrist VK1HF): **+ Account** signs in
  another FlexRadio account (the one signed in now is kept; *Cancel* goes
  back to it, and so does a failed sign-in). With two or more, a row of
  buttons shows them (the callsign and name SmartLink gives, else the
  e-mail), the active one lit: a tap changes to another account, not
  while connected to a radio. **Sign out** signs out the active account
  only and changes to the next one kept; an account whose sign-in is gone
  shows its e-mail in the form, with **Remove** to take it off the list.
  **Favourites**: **☆** beside a radio makes it a favourite (**★**, a tap
  again takes it off); the favourites of every account stay at the top of
  the SmartLink box, with the account under the name. A tap on one
  connects, changing to its account first when another is active (the
  app waits up to 20 s for the radio to show on that account). **✎** gives
  it a name of your own, makes its *Station buttons* (below) and takes it
  off the list (*Remove*, then *Remove it?*); before build 276 this was
  **✕**. The e-mails, the account names and the favourites are
  kept on this device only, each account's sign-in in the secure store as
  above.
- **By IP address or host name** — the radios you have entered, one card
  each: your name for it, or what the radio calls itself (its name and
  model, learned when you connect), with the address and *last used* on
  the one you connected to last. Tap a card to connect. **+ Add a radio**
  opens the keypad: enter the radio's IP address (SmartSDR's radio list
  and your router's device list both show it), then *Connect*; the radio
  joins the list. **ABC** switches to the device's keyboard for a host name
  instead: a name your home network's or VPN's DNS knows, a dynamic DNS
  name, or a Tailscale MagicDNS name (with the Tailscale app on, e.g. a
  friend's radio shared on your tailnet). A name is looked up at each
  connect, so it keeps following the radio. **✎** beside a card gives it a
  name of your own (the top row shows it while connected, in place of
  the radio's own name; useful when two addresses lead to one radio, such
  as your home network and Tailscale), changes its address (on the keypad, *OK*),
  makes its *Station buttons* (below) or removes
  it (*Remove*, then *Remove it?*). The list is kept on this device only.
  A hardware keyboard types digits and letters on the keypad too. (Several
  radios asked by Mike Walker VA3MW.)
  The device must reach the radio on the same network or over a VPN. Do
  not forward the radio's ports to the internet: its connection has no
  password, so anyone who found it could control the radio and transmit,
  and the spectrum and audio (UDP) seldom get through a mobile network to
  the phone anyway. SmartLink or a VPN is the way from outside. (Host
  names asked by Sebastian Schu DG5CST.)

**My radios, a simple start page** (since build 253 / Android and Linux
beta 144; made by Ian Gilchrist VK1HF). Setup › App › **Start page** ›
*My radios* shows only your own radios, one big card each, and a tap
anywhere on a card connects: your SmartLink favourites (☆ in the full list),
the radios you saved by address, and a radio found on this network (the
demo radio and a radio already on a card are not shown twice). A card
shows the name large (yours, or the radio's own), the model and address
small, and its state (*Available*, *In use by …*, *On this network*,
*Tap to connect*); the radio used last is outlined. On a tablet the cards
stand side by side. **⋯** (or *Other radios and settings*) has the full
list, *Connect by IP address*, **Edit my radios**, the demo radio, the
SmartLink accounts, the connection check, the log and the manual; *‹ My
radios* brings the page back. **Edit my radios** puts the favourites in
order (drag **≡**), gives any of your radios a name of its own (tap the
name; kept on this device), opens its *Station buttons* (**✎**, since build
276), removes one (**✕**) and has *Connect straight
away* (the same as *At start* › *Last radio* below). The name you give
shows in the top row while connected. *Full list* (the default) keeps
this page as it was.

**Station buttons: switch a remote station on** (since build 276; asked by
Ian Gilchrist VK1HF). A remote station often needs something first: its
server has to let your device in, or the radio's power has to be switched
on. If your station does that when a web address is opened, a relay with a
web page, a home automation system or a script of your own, you can give
the radio buttons for it. They stand under the radio's card on the start
page, in both the full list and *My radios*.

![Station buttons](manual/station-buttons.jpg)

- **Make one:** **✎** beside the radio › **+ Add a button**. Give it a name
  (*Radio on*) and the **web address** it opens. **Ask first** makes the app
  ask before it sends, good for *Radio off*. A radio can have eight.
- **Press it:** the address is opened with a plain web request (GET). The
  line under the buttons tells how it went: *Radio on: OK, 21:14*, or why
  not: no answer in 10 seconds, refused, no such page. If your station
  answers with one short line of plain text, that line is shown.
- **Make on and off two buttons**, each with its own address, rather than
  one address that changes the state every time: if the station closes the
  connection without an answer, the request can go twice.
- **Start station, all in one press:** add one more button and choose
  **Presses other buttons**. Tap the others in the order you want, set the
  **pause between them** (3 s) and leave **Then wait for the radio** on. A
  press then sends *Access on*, waits 3 s, sends *Radio on* and waits until
  the radio can be reached: *Radio on: the radio is here*. After 5 minutes
  it gives up and says so. **Stop** ends it at any time.
- While it waits you can use another app. On Android, a computer and a Mac
  a notification tells when the radio is there; an iPhone or iPad stops an
  app in the background, so there it is best left open.
- A SmartLink radio is seen on its account's list, so that account has to be
  the one in use.
- **The address is kept safe.** It can hold a key, so it is in the device's
  secure store (Keychain, Keystore, Credential Manager, Secret Service) and
  never in a log, a report, an app setup or a layout file. The list shows
  only the address's host name. Use **https**; plain http is sent only
  inside your own network or VPN. The app never follows the station to
  another host, and nothing is sent unless you press a button.

**Straight to your radio at a start** (since build 215 / Android beta 120;
asked by Tyler Akerman K0OTC). Setup › App › **At start** › *Last radio*
makes the app connect, when it is started, to the radio you used last,
the way you used it: a radio found on this network, a saved address or
name, or a SmartLink radio on its account. While it looks, this page says
*Waiting for* and the radio's name, with **Cancel** beside it; the list
can be used meanwhile, and a tap on any card connects to that one
instead. A radio that does not show up in 8 seconds leaves the radio list
as it is, as with *Radio list* (the default). The way is never changed
for you: a radio last used on your own network is not taken over
SmartLink when you are somewhere else. (The other way round, a SmartLink
radio that is on the network you are on, is connected by its own address:
see *SmartLink at home* below.) It happens only at a start of the
app, not after your own Disconnect; the demo radio is never the one
remembered; and a radio with another station on it still asks first.

**SmartLink at home** (since build 282). SmartLink is for radios somewhere
else: from the radio's own network its data would have to go out of your
router and back in, and then the display stays empty or your voice does not
reach the radio (Manoj Ramawarrier VU2CPL's report). When the radio of your
SmartLink account is on the network you are on, its row says *On your own
network*, and a tap connects by the radio's own address. The app knows the
address from any earlier connection to that radio, over SmartLink too. If
it does not know it yet, the row says *On your own network: connect by its
IP address, below* (on the start page *On your own network: use its IP
address*): enter the address under *By IP address or host name*. If the radio does
not answer at its address, the next tap goes over SmartLink. Away from home
nothing changes.

**Another station on the radio.** A radio with multiFLEX off takes one
station at a time. When another (SmartSDR, AetherSDR on a PC) is on it,
the app asks *Another station is on the radio* and names it: **Disconnect
it and connect** ends that station's session and connects this one,
**Cancel** stops. Over SmartLink the radio may refuse this app instead;
the page then says why, and the same question follows. To share the radio
between stations, turn multiFLEX on in SmartSDR's Radio Setup. (Reported
by Juho Kontio, whose app crashed when the radio refused it.)

**All station slots in use.** With multiFLEX on, the radio still takes
only as many stations as its licence allows (two on most). When all are
taken, the page says *All the radio's station slots are in use* and asks
which station to disconnect, the same way: **Disconnect it and connect**,
or **Cancel**. Two devices of yours both show as *OksaSDR*: give each its
own name under **Radio Setup › Radio › This station's name**. Each device
is its own station to the radio, also one set up from another's backup.

**Check the connection.** When a radio does not connect, **Why? Check the
connection** (or *Check the connection* any time) goes through the way to
the radio last tried, step by step, and says which step fails and what to
do: this device's network; a host name looked up; where the radio is from
here (this network, another private network that needs a route or a VPN
on, a Tailscale address, the internet with its port forwards); the radio's
own port (TCP 4992): answered, refused, or no answer (wrong network, the
VPN off, a firewall; on an iPhone or iPad also the Local Network
permission); and on an answer what the radio says: its firmware, the
stations on it and whether multiFLEX is on. For a SmartLink radio: signed
in, the radio listed and its status, its station slots. Nothing on the
radio is changed: the check reads and closes without connecting a station.
Each step also goes into the log.

The top row shows the app version, **Manual** and **Log** (see
[Reporting a problem](#12-asking-for-help-and-reporting-a-problem)). **Privacy policy** is at the
end of the list, and in **⋯** on the simple start page: what the app stores
and what it sends.

When you connect, the radio's microphone input is switched to *PC* so the
device's microphone can be used for transmit.

## 2. The main screen

![Main screen on an iPad](manual/overview.jpg)

From top to bottom. Throughout the app a button that is **on** (a chosen
mode, a DSP that runs, the shown tab) is **lit blue**; the others are dark.


| Area | What it is |
|---|---|
| Top row | The radio's name: yours from the Connect page's **✎**, otherwise the radio's own (Radio Setup › *Radio name*); a tap on it shows the address the radio was reached at, and another tap the name again (remembered; since build 253 / Android and Linux beta 144, Larry Averbeck W9FLA's request). Then [network quality](#network-quality), app version, **Controls** (open or hide the controls), **Setup** ([Radio Setup](#9-radio-setup)), **Manual**, **Log**, **Disconnect** (it asks *Disconnect from the radio?* first, since build 249; on a phone, and in a window under about 1000 points wide such as most iPads in portrait or a foldable's inner screen, Setup, Manual, Log and Disconnect are behind **⋯**; on a phone the controls open from the button beside PTT) |
| Frequency row | Frequency, mode, and the [info panel](#3-frequency-mode-and-the-info-panel) |
| Band buttons | 160 m … 6 m, the radio's transverter (XVTR) bands, WWV, GEN |
| Slice row | The two [meters](#4-meters-and-slices) at the ends, the slices in between |
| Panadapter and waterfall | The [spectrum display](#5-panadapter-and-waterfall) |
| Step buttons | Tune by −1 kHz … +1 kHz, or by the radio's STEP ×1, ×10, ×100 (with an FM step: the step, 100 kHz, 1 MHz, 10 MHz) |
| PTT / KEY | [Transmit](#7-transmitting-ptt-key-and-tune), with **Macros** beside it (the mode's memories or macros) |

On an iPad or tablet the controls can stay pinned at the side (as above) or
open as a panel over the page. On a phone they open the same way from the **Controls**
button beside PTT (three bars in landscape); the panel carries its own PTT
in the same place. Upright, **▲** beside **Close** gives the panel the whole
screen (FTx then lists about twice as many decodes) and **▼** takes it back
to half; the choice holds while the app runs. A tablet's panel from the
bottom (upright on a screen lower than an iPad's, such as the iPhone Duo's
inner screen) has the same **Close** and **▲**. A swipe inside the open panel
never tunes; the part of the display still in view tunes as usual. The
panel's **Close** and PTT stand where the page's bottom row does, just
above the device's navigation bar or home indicator, and with the on-screen
keyboard up both end right above the keyboard (since build 214 / Android
beta 119: the status bar and the navigation bar had been counted as a
keyboard, which lifted them by a status bar's height). A foldable that is
opened or closed keeps the panel open on the tab it had.

| iPhone, portrait | iPhone, landscape |
|---|---|
| ![iPhone portrait](manual/phone-portrait.jpg) | ![iPhone landscape](manual/phone-landscape.jpg) |

On a phone (and in a narrow tablet window), **⋯** at the top right holds
Radio Setup, Manual, Log and Disconnect:

![The phone's ⋯ menu](manual/phone-menu.jpg)

The layout follows the device: rotation, Split View, Stage Manager and
folding switch it live. A window at least 600 points wide and 500 high
gets the tablet layout, so a foldable's inner screen (the iPhone Duo's,
the OnePlus Open's) looks the same in both orientations: where the row is short of room, the frequency and the
info panel beside it shrink a little, and only in a narrow window does the
panel go under the frequency. Upright, where the controls fit beside the
display (a 13" iPad, a Mac window; since build 211) they stay at the right
as in landscape, pinned or as the panel from the right; on a narrower
screen (an 11" iPad, a mini) they pin under the display, on a screen about
1050 points tall, and open as the panel from the bottom on a lower one. On a very low screen in landscape (a phone's outer
screen, the smaller iPhones) the band buttons give way to the display;
there the **Band** button on the waterfall opens the bands, with *Whole
band* (the band zoom) and *Close* at the top. **B/S** (bands / steps) beside it hides the
band buttons and the step buttons on any device, so the waterfall gets
their height; Band then opens the bands the same way, and B/S brings the
rows back (also *View › Bands and steps*; remembered). While they are
hidden, B/S has an amber frame and reads **B/S ▲**. In landscape the
waterfall's buttons (− / +, Band, B/S ▲, + Slice and + Pan) then move into
the row under it, which the step buttons left empty, and the whole
waterfall shows (thanks Evgeny R0ACS); B/S ▲ there brings the rows back.

On a tablet, a Mac and Linux these buttons have their own place in
Classic (since build 211, the user's design): **−**, **+**, **Band** and
**B/S** sit in the PTT row beside **Macros**, and **+ Slice** and **+ Pan**
on PTT's other side (the other way round with *Setup › App › Zoom buttons ›
Right*), as high as PTT, so nothing lies over the waterfall. The row keeps
its proportions on every screen: each small button takes about a twelfth
of it and PTT the rest, so on a wide Linux or Mac window PTT grows with
the window, not the small buttons. While FT8 / FT4 runs and hides PTT and
Macros, what is hidden gives its room away (since build 214 / Android
beta 119): the row is only as high as a button, the pinned controls run
beside it to the bottom of the window, and a panel opened at the side
runs to the bottom too, with the six buttons gathered left of it (a little
smaller where the room is short, as on an opened foldable held upright).
An own layout has them as two blocks of its own (since build 228 / Android
beta 128, see [Own layouts](#own-layouts)), and on a phone they stay on the
waterfall.

![An iPad with FT8 running and the Controls panel at the side: the panel runs to the bottom, the row's buttons sit left of it](manual/ft8-tablet.jpg)

![Landscape with B/S hiding the band and step rows: the waterfall's buttons in the row under it](manual/phone-landscape-bs.jpg)

![The bands from the Band button in a low landscape window](manual/bandchooser.jpg)

**Panels.** Every panel the app opens (AGC, volume, filters and DSP, the
meter, the bands, a notch, network, stations, a voice keyer slot) has its
name and **Close** at the top right; a tap outside closes it too. Where the
window is lower than the panel, the rows under the title scroll and a bar at
the right shows there is more; the title and Close stay in place. The
controls tabs, Radio Setup, the connect page and the log show the same bar
whenever they scroll.

**Hints.** A few seconds after the first connect (after the setup offer,
if that shows), four short cards show the gestures nothing on screen
shows: the hold for a notch, the dBm scale and divider drags, the slice
and SPLIT holds, the frequency tap and the memory holds. **Next** steps
through them, **Skip** closes them; they show once. **Setup › App →
Hints → Show again** brings them back.

**What does this button do?** Every button and setting tells it itself: see
[What does this do](#what-does-this-do).

**Felt taps.** On an iPhone or an Android phone, PTT's press and release,
the step buttons and − / + are felt as a light tap, as the phone's own
controls give, and a slider's drag as ticks (each step on a short scale,
else each tenth and the ends). **Setup › App → Felt taps** turns them
off in this app; when on, they follow the phone's own setting (iPhone:
*Settings › Sounds & Haptics › System Haptics*; Android: touch feedback
under the vibration settings). iPads and Macs have none.

**Screen reader.** With VoiceOver (iPhone, iPad, Mac) or TalkBack
(Android) every control says what it is and its value: the frequency in
kHz, the mode, the step, the antennas, filter width, AGC, volume, the
lock, the meters with their reading, each slice, PTT, the sliders and
fields. A double tap acts as a tap (hold PTT with a double tap and hold);
a swipe up or down on a slider moves it one step, sent at once.
A list, a panel, a dialog or the Controls panel keeps the screen
reader inside it while it is open (since build 228 / Android beta 128;
thanks Justin Mann AI5OS): what lies under it is left out until it
closes, so a swipe goes through its own choices only, and the band
list, for example, reads its bands and not the page. Tuning with the
screen reader is still to come.

**Contrast.** The colours meet WCAG AA (since build 230 / Android beta
129; thanks Justin Mann AI5OS): with the dark theme's blue-lit buttons a
button that is on also has a light edge, so on and off differ by more
than the colour; a mode the band plan does not use keeps its button and
only its label is dim; red values on the panels, the network badge's
colours, the peak mark on light meters and the OA time on a red PTT read
at 4.5 : 1 or better.

### Own layouts

On an iPad, a Mac, an Android tablet or a foldable's inner screen (any
window with the tablet layout) you can arrange the main screen yourself:
move its parts, size them, hide what you do not use, and keep several
layouts (thanks Larry Averbeck W9FLA, after the desktop AetherSDR's
Workspace Canvas). A phone keeps its own screen.

![An own layout: the PTT narrower, the step buttons beside it, the display taller](manual/layout-own.jpg)

**Controls → View → Layout** lists **Classic** (the screen described
above, always there and never changed) and your own layouts; tap one to
use it; the top row then names it after the radio's name
(*Home · Layout 1*; since build 251 / Android and Linux beta 143, Larry Averbeck's
request), and Classic shows the radio's alone. **New** makes a layout from Classic's arrangement and opens it in
the editor. **Edit** edits the layout in use; with Classic in use it reads
**Edit a copy** and makes a new layout to edit. In a window narrow enough
to put Setup and the rest behind **⋯**, **⋯ → Edit layout** does the same.

**Radio face** beside Classic (since build 256, Ian Gilchrist VK1HF's
idea: "an old school style radio, knobs and dials, no waterfall") is a
ready-made layout: analog S and transmit meters, the frequency in large
digits, mode and step, a large VFO knob, the bands, the step buttons,
TUNE / ATU / MEM and PTT, upright and on its side, with no spectrum or
waterfall. The first tap adds it to your layouts (then listed with
them, to edit, rename or export as any other); Classic is one tap back.
Its analog meters are its own: a meter style chosen while it is in use
stays with it, and Classic keeps yours.

**Maestro** beside it (since build 258) is a ready-made layout with
the controls of a FlexRadio Maestro's front panel beside the display (on
its side: the display left, the controls right; upright: under the
display), each where the Maestro has it and doing what it does. As on
the Maestro's screen, the two meters sit at the display's top corners
with the frequency between them, two bars each; a tap on a meter chooses
what it shows, as on any screen (the choice is the app's, Classic shows
the same).

![The Maestro layout: the meters at the display's corners, the Maestro's knobs and keys beside it](manual/layout-maestro.jpg)

- **Slice knobs**: two concentric knobs for slice A and two for B (the
  letter over each pair). The audio knob: inside **AF** (the volume),
  the outer ring **AGC-T** (**SQL**, the squelch, in FM); a tap on its
  centre **Solo** (the other slice muted, a second tap hears both), a
  press and hold mutes. The filter knob: inside the **Low** edge, the
  ring the **High** edge; a press and hold turns it to **Shift** and
  **Width**; a tap is **BW select**, the mode's next filter width. A
  finger on the ring turns the ring, inside it the inner knob; the value
  shows on the knob while it turns.
- **With a mouse** (since build 277; on iPad, Mac (Apple silicon),
  Windows, Linux, or an Android tablet or iPhone with a mouse) the wheel
  turns the knob under the pointer, one step a notch: over the ring the
  ring, inside it the inner knob. It works on every knob of the app, the
  VFO knobs and the KX3's too, in both looks. *Mouse wheel* in Setup ›
  App turns the direction round.
- **Transmit keys**: **MOX** (on until tapped again), **TUNE**, **ATU**
  (green when tuned; a press and hold **Bypass**), **F1**-**F3** and the
  transmit knob: inside **Mic** level (**Speed** in CW), the ring
  **Power**; a tap opens the TX tab. A press and hold on any F key
  shows **F4**-**F6**. Each F key does what you choose for it in
  **Radio Setup › MIDI/Keys › Maestro keys**: any button or switch of the MIDI
  functions (slice mute, NB, NR, band up, a macro ...); its name shows on
  the key.
- **A / B keys**: **RX A** / **RX B** opens or closes the slice (a press
  and hold **RIT**), **TX A** / **TX B** puts the transmitter on it (a
  press and hold **XIT**; **TX B** with no slice B makes one above A
  and splits), the light between them shows RIT (green) or XIT (red).
  **A·B** copies A's frequency to B (and makes B when there is none);
  a press and hold **A<>B** swaps the two.
- **Step / Lock keys** between the two VFO knobs: **A** / **B** under
  *Step* takes that slice's next tuning step (a press and hold the step
  before), its size under the key; under *Lock* locks the slice (red).
- **VFO knob B** tunes slice B whichever slice is active; a tap on it
  sets an RIT or XIT offset back to zero, or makes B the slice the
  screen works on. The large knob is slice A's in the same way (since
  build 276; before, it tuned the slice in use).
- **One or two panadapters** (since build 276), as on the Maestro: the
  arrow **▲** at the display's lower edge opens a second one under the
  first, **▼** closes it, and never more than two show. With two open,
  **RX A** and **RX B** move their slice by repeated taps: the upper
  panadapter, the lower one, off (the only slice goes from one to the
  other, as the radio always keeps one). Each slice keeps its own knobs,
  step, lock, RX and TX, whichever panadapter it is on. Moving a slice
  waits for the end of a transmission.

The meters, the step buttons, PTT and the rest are the blocks Classic
has. Every Maestro control is also a block of its own under **+ Add**
in any layout (*Slice knobs*, *Transmit keys*, *A / B keys*, *Step /
Lock keys*, *VFO knob B*).

**KX3** (since build 275, Ian Gilchrist VK1HF's idea) is a ready-made layout with the
front panel of an Elecraft KX3: one display, and the keys and knobs in their
places. There are two (since build 278): **KX3** has the waterfall above the
panel, and **KX3, no waterfall** is the radio alone. Since build 281 that one
keeps the radio's own proportions, about twice as wide as high: it lies along
the bottom, and on a larger screen or window everything on it grows together.
The room above it is empty and yours: **Controls › Pin Controls** puts the
controls there, **View › Edit › + Add** any other block, and
**View › Background picture** a picture of your own, with a slider that dims
it. A layout you have edited yourself stays as you have it; **Edit**, **Reset**
and **Done** bring the new one. The name in white is what a tap does, the one in
yellow what a press and hold does, as on the radio; a key lights when its
tap's function is on, and its yellow name when the hold's is. The keys work on
the slice in use.

![The KX3 layout on an iPad](manual/layout-kx3.jpg)

![KX3, no waterfall, with the Real 3D skin](manual/look-real-kx3plain.jpg)

The **display** shows the signal (while you transmit SWR and power), the
filter's shape and edges, the frequency of A and under it that of B, or the
time in UTC while there is no B. Its small signs light when something is on:
the antenna, ATU, RIT, XIT, SPLIT, CMP, VOX, the AGC, PRE, ATT, NB, NR, APF,
NTCH and LOCK. A tap on the frequency lets you enter one, a tap on the mode
opens the modes.

| Key | Tap | Press and hold |
|---|---|---|
| **BAND +** / **BAND −** | the next band up or down | **RCL** / **STORE**: the *Mem* tab |
| **FREQ ENT** | enter a frequency | |
| **MSG** | the macros (in a data mode the *Digi* tab) | **REC**: where they are written or recorded (*CW*, *Digi* or *TX* tab) |
| **ATU TUNE** | an ATU tune (green when tuned) | **ANT**: the next antenna, ANT1 / ANT2 |
| **XMIT** | transmit until tapped again; ends TUNE | **TUNE** |
| **MODE** | SSB, CW, AM, FM in turn | **ALT**: USB / LSB, DIGU / DIGL, AM / SAM, FM / NFM |
| **A/B** | A and B swapped | **REV**: only slice B heard while held |
| **DATA** | DIGU, then RTTY | **TEXT**: decoded text on or off (CW, RTTY), else the *Digi* tab |
| **A▸B** | A's frequency to B (made when there is none); a second tap A's mode and filter too | **SPLIT**: B transmits, or A again |
| **RIT** / **XIT** | on or off | **PF1** / **PF2**: a function of your own |
| **PRE** / **ATTN** | RF gain a step up in turn / a step down | **NR** / **NB**, set with the knob |
| **APF** | the audio peak filter (CW) | **NTCH**: the automatic notch, set with the knob |
| **SPOT** | tunes onto the signal (CW, RTTY) | **CWT**: how far off a CW signal is, on the upper half of the S meter |
| **CMP** | the speech processor, set with the knob | **PITCH**: the CW pitch, set with the knob |
| **DLY** | the delay of VOX or break-in, set with the knob | **VOX**, in CW break-in |
| **RATE** | the next tuning step | **KHZ**: 1 kHz, again back; held three seconds it locks the tuning, and a tap on RATE unlocks it |
| **DISP** | the supply voltage in B's place, again back | **MENU**: Radio Setup |

*Set with the knob* is as on the radio: the knob above the key sets the value,
and the display shows it. Any key ends it, and so do eight seconds without a
turn. With **DISP** on, the small **B** knob goes through the clock, the supply
voltage, the PA's temperature and the signal.

The knobs are two in one, as the Maestro's below:

- **AF** is the volume and its outer ring **RF - SQL** the AGC-T (the squelch
  in FM). A tap turns the monitor on or off, and a press and hold is **MON**:
  the knob sets how loud it is.
- **PBT I** and **PBT II**, the outer ring: in CW and data the filter's shift
  and width, in voice its low and high edge; a tap takes the other pair. A
  press and hold is **NORM**: the mode's normal filter, and once more the one
  you had. (In the *Simple* look a tap is NORM and a hold the other pair.)
- **KEYER / MIC** is the CW speed, or the microphone level in voice, and its
  outer ring the power. A tap opens the *TX* tab, and a press and hold is
  **PWR**: the knob sets the power, and the display shows it.
- The large knob tunes the slice in use. The small **B** knob tunes slice B,
  or with a tap (the light **OFS**) moves the RIT / XIT offset, and with both
  off tunes A in 1 kHz steps. A press and hold is **CLR**: the offset to zero.

The light **TX** is on while you transmit, and **Δf** when you transmit on
another frequency than you listen to. What **PF1** and **PF2** do is chosen in
**Radio Setup › MIDI/Keys › KX3 keys**. The KX3's *SCAN* is not there, as the
app has no scan. Its blocks are under **+ Add** in any layout (*KX3 display*,
*KX3 band keys*, *KX3 transmit keys*, *KX3 mode keys*, *KX3 knobs*, *KX3 B
knob*); without the display the keys open the tabs instead of using the knobs.
As every own layout it is for an iPad, a Mac (Apple silicon), an Android
tablet, Windows and Linux.

A **press and hold** on a layout's button opens its menu (since build
251, asked by Larry Averbeck W9FLA): **Rename…**, **Duplicate** (a copy
named *Layout 1 (2)*), **Export…** (the layout, upright and on its side,
as a file to keep or share: the share sheet on an iPhone, iPad or
Android; on Windows and Linux it is saved in your Downloads folder and the
app says its name) and **Delete…** (asked first; it cannot be undone). **Import…**
beside **Edit** and **New** takes such a file back in, from this device
or another, under a name of its own (*Contest (2)* when *Contest* is
there); a line under the buttons says what was done.

A block you have placed can still give way for a while: *PTT* and *Macros* are
not shown while the transmit slice is in DIGU or DIGL and nothing there keys by
PTT (RADE does), nor while FT8 or FT4 decodes. **Edit** shows them all the
time. They come back to their places in USB or LSB, or when you turn RADE on.

The screen is made of blocks: *Frequency*, *Mode*, *Step size*, *Antennas
and AGC* (the antennas, filter width and AGC), *SPLIT and DSP*, *Slice and
icons* (the slice letter and TX, volume, lock, record, play), *TUNE, ATU,
MEM* (the three together), *Bands*, *Meter 1*, *Slices*, *Meter 2*, *Display*, *Steps*,
*Controls*, *Macros*, *PTT*, the Maestro's *Slice knobs*, *Transmit
keys*, *A / B keys*, *Step / Lock keys* and *VFO knob B*, and the waterfall's buttons *Zoom − +*, *Band
button*, *B/S* and *+ Slice* and *+ Pan* (thanks Larry Averbeck W9FLA for the
meters and slices apart). *VFO knob* (since build 234) is not on Classic:
**+ Add › VFO knob** puts it on the screen (a layout made before gets it
under + Add too); turned as in Big buttons, a step a click, as large as
its block. *Profiles* (since build 245, asked by Larry Averbeck W9FLA) is
not on Classic either: **+ Add › Profiles** puts a button on the screen
that names the Global profile loaded (smaller type for a long name). A
tap opens **Global profile**: the profile list (a choice loads it at
once, as on the Prof tab), **Save as…**, **Save**, **Delete** and
**Close**, the Prof tab's Global profile part on its own, for an operator
who changes the radio's whole setup by profile. *Live translation* (since
1.1 (285)) is not on Classic as a block: there its text comes over the foot of
the waterfall, and **+ Add › Live translation** gives it a place of its own
instead ([Live translation](#live-translation)). Nothing else lies over the waterfall: its buttons are
the last four blocks, each moved or left out on its own (a pinch zooms
too, so − + may go), which a new layout places where Classic has them, on PTT's
row, so a new layout starts exactly as Classic looks. **B/S** acts as on
Classic: it hides the *Bands* and *Steps* blocks and gives their room to
the blocks beside them (the display grows); the next press puts them back
where they were. *Slices* shows the slices in one line where its width
allows, else in as many rows as its height holds, else in one line you
scroll sideways; it never draws outside its block. On a screen of
another shape than the layout was made on (a tablet's layout on a
foldable's nearly square inner screen) every block keeps its content
inside: *TUNE, ATU, MEM* gets smaller to its block's width, and the
waterfall's buttons and *Macros* make their words smaller before cutting
them (since build 256; Larry Averbeck W9FLA's layout on the OnePlus Open
had MEM over the antenna line). A meter's face grows
with its block (a large S meter needs only a large block) and follows the
meter style set in View, as on Classic; a tap chooses what it shows.
Layouts made with build 197 had the meters and the slices in one block:
the first time such a layout shows, it is split into the three at the
places they had. Layouts made before build 228 had − + Band and + Slice /
+ Pan on the display's corners (and no B/S), and the whole info line in one block: the first time such a layout shows, they
become blocks on PTT's row, in the room Classic gives them there
(where the row has no free room, PTT gives it; the display keeps its size).

![Editing a layout: the Steps block selected, with its handles and the arrange bar](manual/layout-edit.jpg)

In the editor:

- **Drag a block** by any part to move it. Its edges snap to the window's
  edges and to the other blocks' edges and centres (a thin line shows
  which). The frame is orange while it moves and red where it would cover
  another block; it never drops there, but stays at the last free place.
- **Grid** in the top row (since build 251 / Android and Linux beta 143, asked by Larry Averbeck
  W9FLA) lays a light grid over the screen, 40-point squares with every
  fourth line stronger; while it shows (*Grid ✓*), a moved or sized
  block's edges go to the nearest grid line (the window's edges count as
  lines) instead of to the other blocks, so what you place lines up. The
  choice is remembered on the device.
- **Tap a block** to select it: handles show at its corners and edges;
  drag one to size it. A block stops at the size its content still fits
  (the frequency's digits, the buttons, the meters, the display's least
  height), at the window's edge and at another block.
- The band and step buttons arrange themselves to the block's shape: a
  row, a few rows or a column (the steps keep their − / + pairs).
- **×** on a block hides it; **+ Add** in the top row brings a hidden
  block back.
- The **arrange bar** beside the selected block moves it (**← ↑ ↓ →**)
  and sizes it (**W− W+ H− H+**) by 8 points a press, repeating while
  held: exact steps, and handy with a mouse or a trackpad.
- **Undo** takes back the last change (up to 50), **Reset** puts
  Classic's arrangement back (in *KX3*, *Maestro* and *Radio face* the
  layout's own, as it was made), **Delete** deletes the layout (the screen
  goes back to Classic), and a tap on the name at the left (*Layout:
  Layout 1*) renames it. **Done** ends editing.

While you edit, the blocks show a picture of their content and nothing in
them acts: an accidental touch never tunes or transmits, and Space on a
keyboard is not PTT until **Done**.

**Hide controls** in the top row works in a layout as in Classic: the
*Controls* block goes and the blocks beside it take its room (with the
controls at the right, the rows beside them widen; with them under the
display, the display grows and the steps move down under it). **Controls**
then opens them as a panel, and its **Pin Controls** brings the block back
with the others as they were. A block you changed in the editor meanwhile
keeps your size; if the controls' place is taken, the editor opens with
them selected so you can place them. Each orientation keeps its own.

Each layout keeps landscape and portrait apart: turn the device and edit
the other. Layouts are remembered, and **App setups** (Prof tab) save them
with the app's other settings. The blocks keep their share of the window,
so a layout follows a smaller window (Split View, Stage Manager); a block
that comes out under its least size shows its content as best it can
(the buttons in more rows, say).

**With a screen reader** (VoiceOver, TalkBack) each block in the editor
reads as *Steps block* with its place and size (*left 0, top 792, 964 by
55*); a double tap selects it, and the arrange bar's buttons read *Move
Steps left*, *Steps wider* and so on. Each press says where the block is
now, or why it did not move: *at the edge*, *its content would not fit*,
*another block is there*.

### Light theme

**Setup › App › Theme** (the View tab's **Theme, text size, band plan…**
opens it; in Controls › View until build 200): *Dark* (the default, as the app has always
looked), *Light*, a light page for daylight and tired eyes (asked by
Larry Averbeck W9FLA), or *Auto*: Light while the device's own appearance
is light and Dark while it is dark (iOS and iPadOS Dark Mode, the Mac's,
Android's dark theme), switching when the device switches, by hand or on
its schedule (since build 200). It switches at once and is remembered, also in App
setups. In Light the frequency, the info panel, the meters (a light face
with a dark scale and needle), the slice buttons, the buttons, the controls,
the dialogs, Radio Setup, the Connect page and Big buttons are light, and
their text reads at 4.5:1 or more; the display (spectrum, waterfall, 3D and
what is drawn on them) stays dark, as a radio's screen, since the
waterfall's colours are made on black. On an iPhone, iPad or Android
phone the status bar's clock and battery turn dark on the light page, and
light on the dark page, also with the device in its light appearance
(since build 200; before, Dark left them to the device, so they could be
dark on the dark page). In Light the [layout editor](#own-layouts)'s block
names sit on a light band.

![Light theme](manual/theme-light.jpg)

### Radio skin: Simple or Real 3D

**Setup › App › Radio skin** (since build 276; called *Look* until build 280),
and since build 282 also **Controls › View › Radio skin**, above *Layout*:
*Simple* (the default, the app as it has always looked) or *Real 3D*, the
same controls drawn as a radio's front panel. Buttons are raised keys that go down under your finger and
light up when on, sliders run in a groove, text fields and the meters are
windows sunk into the panel, the knobs have a machined grip that turns,
and the Controls, Setup and dialogs are painted plates, since build 282 also
the menus and the start page. Everything stays
where it is and works the same way. It switches at once, is remembered,
and goes with your App setups; Dark, Light and Auto work in both.

![The Real 3D skin on an iPad](manual/look-real.jpg)

The three [ready-made layouts](#own-layouts) get a face of their own in it:

- **Maestro**: black keys with a lit rim, round RX, TX, Step and Lock keys
  with what a press and hold does on a tag under them, and the frequency in
  segments, one line for each slice while A and B are both open.
- **KX3** and **KX3, no waterfall**: the black panel with its grey and black
  keys, white and yellow printing and one amber display with dark segments.
- **Radio face**: warm lit meters and frequency.

On the two-in-one knobs the inner knob is drawn smaller than on the radio,
so that the outer ring is wide enough for a finger. A mouse's wheel turns
the part under the pointer (since build 277).

![The Maestro layout with the Real 3D skin](manual/look-real-maestro.jpg)

![The KX3 layout with the Real 3D skin](manual/look-real-kx3.jpg)

The pictures it needs are loaded only while *Real 3D* is on. *Simple* is the
lighter of the two: *Real 3D* gives the graphics chip about half as much work
again and takes some 70 MB more memory, so on an older phone or tablet
*Simple* is the better choice.

### Big buttons

**View › Big buttons** (or **⋯** → *Big buttons* on a phone) covers the
main screen with a few large controls, for the car (the device mounted,
used as the law allows), gloves or a glance (asked by Michael Walker):

- **Exit** at the top left, as large as the slice buttons: hold it a
  moment (half the usual press and hold) to leave; a tap only says so
  (*hold to exit*, in amber). The button and menu item that opened Big
  buttons leave it too: they read **Exit Big buttons** while it is on
  (since build 212 / Android beta 118; thanks Kent Winrich).
- **The slices** beside it as on the main screen: the transmit slice's
  button shows its letter and the set power (*TX 100 W*; on an Aurora its
  watts, AMP with an amplifier in Operate), the others their letter. A tap makes a
  slice the active one, a tap on the red tag opens the power slider, a hold
  the menu (*Make TX slice*, *Close slice*). With three or more slices the
  slice buttons have a row of their own.
- **The mode** at the top right and **the frequency** large at the left,
  the **tuning lock** at its right (on its side in the top row beside the
  slices, since build 254, so PTT has the middle's width; since build 239; the user's idea): a
  tap locks the frequency (the lock closes, in amber) and another opens
  it; it flashes when a tune is refused, and a notice says the lock is
  on (build 248). A tap on the mode opens the mode
  list and a tap on the frequency frequency entry, as on the main
  screen.
- **Log** beside the mode (asked by Michael Walker) logs a contact in big
  type: the call in a large field (its name and QTH under it once
  looked up), the two reports with big **−** / **+** (59 or 599 by mode,
  the strength digit stepped; an FTx report in dB), then **Log CALL**
  (**Log CALL again** when the contact is in the log already). The
  time is when the call was typed, My park from the Log tab goes with it,
  and the call is the Log tab's too; **🎤** beside the call spells it by
  voice, as on the Log tab. **Cancel** goes back; PTT stays at
  the bottom. With a keyboard, Return logs and Esc cancels.
- **Two meters** as bars with their readings large (S and the supply
  voltage, Power and SWR while transmitting). A tap on one chooses what it
  shows, in receive and in transmit, apart from the main screen's meters;
  its **Peak hold** draws the main meters' amber mark on the bar (since
  build 237; thanks Tommy Pierson).
- **ATU** (or **Tune**), **Calls** and **Mute** between − and + (on its
  side beside −; since build 254; asked by Ian Gilchrist VK1HF for a
  motorbike): **ATU** (since build 255) starts the radio's ATU as the main
  screen's ATU does, green with ✓ while the frequency is tuned; a radio
  without an ATU has **Tune** there, which sends the tune carrier as the
  main screen's TUNE (*Tune ●* while it sends, a tap stops it). **Calls**
  is the calls pad's call box (the call
  being worked; a tap opens the pad; shown with Setup › App › Calls pad
  on and in a voice mode or CW), **Mute** mutes receive (*Muted*). PTT keeps its
  size.
- **−** and **+** tune one step a tap (held, they repeat). Or a **VFO
  knob** in their place (since build 234; asked by Peter Portanova W2JV):
  **View › Tune with: VFO knob** (under the Big buttons button; **− and
  +** brings them back). Turn it with one finger around its middle: 20
  clicks a turn, each click one step of the tuning step below, clockwise
  up, with a tick on a phone that has one; the dimple turns with your
  finger. A screen reader's swipe up / down tunes a step. **Step** is one
  bar of two halves (asked by Michael Walker): the left half (▼) takes the
  next smaller step, the right half (▲) the next larger one, the step
  shown across the middle; at the smallest or largest step its half is
  dimmed.
- **With the knob** (since build 236; Peter W2JV, in the car: "tuning in
  the blind"): the two meters, then the **spectrum over the waterfall**
  with the slice's passband in the middle, as the main display centres
  it, the VFO a line at its edge (the band moves under it as you turn;
  near the edge of the radio's view the view follows; since build 239,
  in 236 and 237 the VFO line was in the middle and an upper sideband's
  passband beside it), then the knob with **▲** over **▼** at its left for
  the step (the step itself in the knob's middle) and **ATU**, **Calls**
  (in a voice mode or CW with the calls pad on) and **Mute** at its right (since
  build 256; before, the knob view had none of them), and **Log** beside
  PTT. The knob, ▲ ▼, Log and PTT are the same size on every phone; on a
  larger screen they grow up to 1.5 times as far as its height holds them
  (since build 256: a fold's inner screen, a split window or a small
  window keeps every button on the screen; in a window lower than a
  phone's page the two meters give way and the knob grows smaller); the
  rest of the room goes to the spectrum and the waterfall. In the 3D mode it shows the 3D surface over its waterfall,
  as the main display does, which rests meanwhile (since build 237; in
  236 its top was empty in 3D), and the slice's filter shows on it as on
  the main display (since build 237). On a phone on its
  side ▼ Step ▲ and Log are in the top row, the knob at the right, the
  spectrum between the frequency and PTT, ATU, Calls and Mute at PTT's
  left (on the lowest screens, such as a fold's cover screen, the two
  meters give way). On a tablet on its side the spectrum and waterfall
  run across the whole width and the knob sits in the bottom right
  corner, ATU and Mute in a column at its left, Log, Step and PTT left of
  them.
- **PTT** across the bottom works as the main screen's (hold to talk in the
  voice modes, KEY in CW, the transmit lock; TUNE shows on it while tuning).

On its side the top row and the meters run across the whole width, − and
+ at the sides of the frequency and PTT (the knob at the right of them);
on a low phone **Step** sits in the top row. A keyboard's Space and a Bluetooth PTT button key there too,
and the arrows tune. With a MIDI controller's knob ([Radio Setup ›
MIDI](#9-radio-setup)) the tuning needs no look at the screen.

![Big buttons](manual/big-buttons.jpg)

![Big buttons with the VFO knob](manual/big-buttons-knob.jpg)

![Big buttons' log](manual/big-buttons-log.jpg)

### Network quality

The dot in the top row (with the app's CPU and memory next to it) rates the connection as the desktop AetherSDR does —
**Excellent / Very Good** (green), **Good** (blue), **Fair** (amber),
**Poor** (red) — with the round-trip time. On an iPhone and in a narrow
tablet window the dot, the time, the CPU and the memory (the number alone)
show. Tap it for the details:

![Network details](manual/network.jpg)

- **Link timing** — round trip to the radio, audio jitter, and the gap
  between audio packets (current and longest).
- **Packet integrity** — packets lost in the last 10 s and in the session,
  per stream (audio, spectrum, waterfall, meters). Packets that merely
  arrive out of order are not counted as lost.
- **Traffic** — receive and send rates and totals.
- **Performance** — the app's CPU as a share of all cores (also shown in the
  top row), the same added up over all its threads with one core = 100 %
  (102 % is about one core's worth spread over several threads, not one
  core full), on Android the **busiest threads** (UI, render, audio…; one
  near 100 % is a core at its limit), the app's memory (**RAM** in the top
  row: on iPhone, iPad and Mac the footprint the system's memory limit
  counts, on Android the memory the app holds), and the screen frames drawn
  per second. iOS and Android give apps no GPU load; frames drawn falling well
  below the display's rate means the graphics are not keeping up.

## 3. Frequency, mode and the info panel

**Frequency.** Tap the frequency for direct entry with a keypad (or type on
a hardware keyboard), then *Tune*. *14.074* and *14074* both tune
14.074 MHz; on a transverter band, *439.000* (or *439*) tunes 439 MHz.

**The filter in the middle.** A frequency you choose puts the filter in the
middle of the waterfall: a typed one, a band button, a memory (Mem tab), a
spot's call on the display and a station in the FreeDV list. The view
centres on the passband, not on the carrier: in USB about 1.4 kHz above
it, in LSB below, in CW, AM and FM about it, in DIGU / DIGL on the audio
band's middle. For a band, a memory and a spot the app waits until the
radio has set the slice's frequency, mode and filter, so the view moves
once, a moment after the tap. Tuning by hand moves the view only near an
edge, as before: a drag, a tap on the waterfall, the steps, the keys and
the knob. A drag on the display right after a choice keeps the view where
you put it.

![Frequency entry](manual/frequency.jpg)

**Mode.** Tap the mode (e.g. *USB ▼*) and choose another.

![Mode list](manual/mode.jpg)

**STEP** (under the mode, e.g. *STEP 100 Hz*) is the tuning step: tap it to
choose from the radio's list. Tap-tune and the arrow keys use it; an Apple
Pencil's drag from the passband tunes exactly, off the step's grid.

![Tuning step list](manual/step.jpg)

**Band conditions** (since build 261, an idea of Vesa Laulumaa OH6HPS,
with his rules): Radio Setup › App › **Band conditions** puts on each band
button how its band is doing near you. **Stations**: how many stations the
receivers within the **Radius** of your locator (10 to 500 km in steps of
10, 100 km at first, as conditions differ a few tens of kilometres away; a
small radius suits crowded areas such as Japan, and is as exact as your
locator: a six-character one or the radio's GPS, as a four-character one's
centre may be some 70 km off; the locator in Radio Setup › Logging ›
Station) heard on the band in
the last 15 minutes, from PSK Reporter's live feed. The count shows over the
band's name. After five minutes of the feed, a band with no stations dims
by half (no reports is not the same as a closed band: few may be listening
there) and one with a few stations a little. Under the radius the row says
how many receivers near you reported in those 15 minutes: with none, no band
dims at all. **MUF**: the maximum usable frequency (MUF(3000)) over your
locator, read off KC2G's MUF map (prop.kc2g.com) every 15 minutes, shows as
"MUF 7" under the highest band it still carries; a band above it dims, one
just above it (up to 15 %, longer hops and scatter) by half. A band counts by
its FT8 frequency, so 15 m is open from a MUF of 21.074. A map over 90
minutes old (or none read) dims nothing. **Both**: stations and the MUF
together; a band with stations heard is never dimmed by the MUF (summer's
sporadic E on 6 m shows in the receivers while the MUF would close it), and
a band dims fully only with no stations heard and the MUF below it. With
**Both** each band also says in a word what to expect, in place of the MUF
number, with a thin line in its colour at the button's foot (since the
Christmas build; thanks Vesa Laulumaa OH6HPS): *good* (green), *fair*
(yellow), *poor* (orange), *closed* (grey) or *aurora* (violet). 20 m and up go by the MUF over you (up to the band
good, up to 1.15x fair, up to 1.3x poor); 160 to 60 m by the local K index
(the Kiruna magnetometer near it, else Kp; the same K the space-weather
line goes by, see FTx › More › Space weather):
K 0-2 good, 3 fair, 4 poor, 5 and more *aurora*, and daylight at your
station takes them down (160 m two steps, 80 and 60 m one: the D layer);
40 and 30 m take the worse of the two; 6 m says *aurora* at K 5 and more.
Stations heard on a band make it at least *fair*. **Off**
keeps the buttons as they were. **Reading them together:** the station
counts and the MUF come from two independent sources (the receivers near
you, the ionosondes' map), and on a normal day they tell the same thing: the
edge between busy and empty bands lies right at the MUF. One December
morning, for example, with the MUF at 6.1 / 8.4 MHz, 160 m had 70 stations,
80 m 78, 60 m 13 and 40 m 102, while 30 m and 20 m had 3 each. When they
differ, the MUF carrying a band where hardly anyone near you hears a
station, the cause is almost always auroral absorption; the K index on the
space-weather line (FTx › More › Space weather) and the word *aurora* in
**Both** show it. Data from PSK Reporter by Philip Gladstone;
live spots from mqtt.pskreporter.info by Tom Fanning M0LTE. MUF map by
Andrew Rodland KC2G (prop.kc2g.com), from GIRO and INGV ionosonde data.

**Band buttons.** Each band returns to the frequency and mode you last used
there. The radio keeps these in its *band stack*, which is part of the
radio's global profile, so a different profile can bring a band back
elsewhere. The view then centres on the filter there. **WWV** holds the time-signal frequencies and **GEN** general
coverage, each with its own band-stack memory. Transverters set up in the
radio (in SmartSDR or the AetherSDR desktop: Radio Setup → XVTR) get a
button of their own after 6 m, named as in the radio (for example 2m): the
radio tunes the RF frequency, uses the transverter port and does the IF
itself. On a phone the band row scrolls sideways.

**Step buttons.** ±1 Hz … ±1 kHz, landing on round frequencies: +10 Hz from
14.100 002 goes to 14.100 010, not 14.100 012. *View › STEP ×1 ×10 ×100*
makes them the radio's STEP (as set with STEP at the top) and ten and a
hundred of it: with a 500 Hz STEP, ±500 Hz, ±5 kHz and ±50 kHz. With a step of 5 kHz or
more (STEP, e.g. an FM channel step of 12.5 kHz on 70 cm) they become ±STEP, ±100 kHz,
±1 MHz and ±10 MHz, all on the step's grid. Hold a step button to keep
stepping: after 0.4 s it repeats about eight times a second (also over
SmartLink, where every step counts from the last one, not from a frequency
the radio has not confirmed yet). The band button of the band you are on is lit.

### The info panel

![Info panel](manual/infopanel.jpg)

The active slice at a glance, after the slice flag of SmartSDR. Every item
is a touch target with its choices behind it:

| Item | Shows | Tap |
|---|---|---|
| **A** (blue) | Slice letter | — |
| **TX** (red) | This slice transmits | — |
| **ANT1** (blue) | Receive antenna (**KIWI:** and a name while a [KiwiSDR](#listening-through-a-kiwisdr) is the slice's antenna, a radio's name while [another FLEX of yours](#listening-through-another-flex-of-yours) is); your own name for the port, if you gave it one (Radio Setup › RX › **Antenna names**) | Choose the RX antenna |
| **ANT1** (red) | Transmit antenna, or your own name for it | Choose the TX antenna |
| **2.7K** | Receive filter width | Filters and DSP |
| **AGC-M** | AGC mode: F, M, S (fast, medium, slow) or OFF; **AGC-A** while AGC-T is set automatically, by the radio's own Auto AGC-T or by Follow (in the AGC panel, below) as it follows the noise (thanks Tommy W6TPR) | AGC mode, AGC threshold and RF gain |
| Speaker | Audio on (blue) / muted (red), with this slice's volume beside it (0–100; a new slice starts at 50) | Every slice's volume (AF gain), Mute and pan (left–right, read as C, L n or R n; it snaps to centre near the middle, and double-tap centres), and the [sleep timer](#sleep-timer). **Press and hold** mutes and unmutes at once (since build 255, asked by Ian Gilchrist VK1HF); so does a click of the mouse's right button (from build 272, asked by Pentti Pärnänen OH6PP) |
| Lock | Tuning lock open / locked | Lock or unlock tuning. A tune the lock refuses (a band button, Band, a step, the VFO, a drag) makes it flash, and a notice in the middle of the display says *Slice A's tuning lock is on*, also over an open Controls panel (build 248) |
| Dot | Record: hollow, red and blinking while recording | Record this slice's receive audio in the radio (tap again to stop). With *Keep a copy here* on (on at first; since build 267, asked by Ranjith Unnikrishnan), the receive audio this device plays is kept on it too. A press and hold opens **Recordings**: *Keep a copy here* Off / On, and each kept recording (frequency and mode, date, length): ▶ plays it on this device, **Send** shares it as a WAV file (WhatsApp, mail), ✕ deletes it. A copy stops at 20 min (the radio records on); with Audio › Sound from: The radio nothing reaches the device, so nothing is kept |
| Triangle | Play: dim until something is recorded, filled while playing | Play the recording back; with PTT held during playback it goes on the air (the radio's quick record, as SmartSDR's REC / PLAY) **Press and hold** for **TX Playback** (since build 258, as AetherSDR's PLAY menu): the radio transmits the recording on this slice, keyed for it and unkeyed when it ends, this device's microphone silent meanwhile; a tap on the triangle, the entry again or PTT stops it |
| **SPLIT** | Split on (amber) or off (grey); shown while the radio can transmit and has a slice free for it (always with split by XIT) | Start or end [split](#6-split); hold to pick the offset |
| **QSK** | In CW modes: break-in on (bright) or off | — |
| **NB NR ANF BC** | The DSP flags, bright when on: NB, NR, ANF (APF in CW) and BC always, the rarer ones (NRL, ANFL, ANFT …) only while on, on every device | Filters and DSP (all of them) |
| **TUNE** | Yellow-orange when it can transmit (since build 251 / Android and Linux beta 143; dark red as PTT from build 241, which users took for PTT; grey before); bright red with ● while it sends the tune carrier; grey in transmit-lock standby (*TUNE · SB*) and where it cannot transmit | Send the carrier at the tune power; tap again to stop (in standby hold a second to unlock) |
| **ATU** | **ATU ✓** on green once the radio's tuner has tuned for the frequency (green since build 236) | Start the tuner's cycle (it transmits briefly at the tune power) |
| **MEM** | Lit while the tuner's memories are on | Turn the tuner's memories on or off (shown only where the radio has them) |

![Recordings: a press and hold on the record dot](manual/rx-recordings.jpg)

The speaker opens every slice's volume, mute and pan:

![Volume, mute and pan of every slice](manual/volume.jpg)

#### Sleep timer

**Sleep** at the bottom of the panel disconnects from the radio after
**15**, **30**, **60** or **90** minutes, for listening while you fall
asleep: when the time is up the app ends the session as **Disconnect**
does, so nothing plays or runs all night. The radio itself stays on.
While it runs, the minutes left show beside the volume on the info panel
(**50 z30**) and in the panel (*Sleep 30 min*); **Off** stops it, and
another choice starts it again from that many minutes (asked by Ian
Gilchrist VK1HF; since build 245 / Android beta 137).

The panel is the same on every device, only scaled (since build 228 /
Android beta 128; the user's rule, as one operator may use a phone, a
tablet and a Mac): its first row has the antennas, filter width and AGC,
then SPLIT and the DSP flags, and record and play while that row has room
for them; its second row the slice letter and TX, the speaker and lock
(record and play here when the first row is full: CW's APF and QSK, more
DSP kinds on, or the calls pad's call box at a phone's row end), an
amplifier's and tuner's **Pa** and **Tnr** marks, then VOX, TUNE, ATU and MEM
(thanks Tommy Pierson W6TPR, who asked for the tuner on the main page for
band hopping with a multiband antenna; record and play move by the room
since build 255, the user's idea, so the marks fit on a 343 pt phone).
**VOX** (since build 259, asked by Christoph Steinert DM5HF) turns the
radio's VOX on and off in one tap, lit while on; it shows in the voice
modes only. A hold on it opens **VOX** under it: VOX on / off with its
level, and the delay, as on the TX tab. On a tablet and a Mac the two rows stand beside
the frequency, mode and STEP. On a phone upright the frequency, the mode
and STEP are one row, as tall as the digits, and the two rows follow under
it; on its side they stand beside the frequency, one over the other. The
groups are never mixed into one line. Every small word and icon is a
finger-sized target (about 32 pt on a phone), taller and wider than it
looks; the big digits need no margin of their own.

**Filters and DSP** — the mode's eight filter widths (the active one lit;
choosing one closes the window) and the noise filters in three groups by
where they run (since build 256, asked by Ian Gilchrist VK1HF):
**Radio** — NR, NB, ANF, APF (CW) and **WNB**, the panadapter's wideband
noise blanker; **Radio, SmartSDR+** — NRL, ANFL, ANFT, and on the 8000
series and the Aurora NRS, RNN, NRF: the radio's SmartSDR+ licence turns
these on, so on a radio that reports it off they show dimmed and the
heading says *not licensed on this radio* (measured on a FLEX-6600M
without it: the radio refused ANFT and left NRL and ANFL off); **This
device** — **BC**, the app's own beat cancel, and its own noise reduction
(below). **Hold a filter** for one line on what it does. DSP toggles leave
the window open, so several can be set together; *Close* at the top right
(or a tap outside) closes it.
Each DSP that is on and has a level (NR, NB, ANF, APF, NRL, ANFL, NRS, NRF,
WNB) gets a slider under the toggles, sent to the radio when released.
NRS goes up to 50 on firmware 4.3.16 and later (the radio's own limit),
up to 100 on older firmware.

**Auto** (USB and LSB, beside *Close*; since build 253 / Android and Linux
beta 144, the desktop AetherSDR's Adaptive RX filter) fits the receive
filter to the station you listen to: it measures how wide the station's
signal is, several times a second, and sets the filter as wide as that and
no wider, smoothly, within your bounds. When no fit is sure (the station
stops, a weak or crowded spot) it goes back to the width you chose, so
choose your usual width first. While it fits, the info panel's width reads
**A** and the width (*A3.5K*). Picking a width by hand turns Auto off; so
does tapping Auto again, which also puts your width back. It moves the
radio's filter only (no signal processing on this device), so it costs
nothing worth measuring; while you transmit it holds. **Hold Auto** for its
settings: *Lowest low cut* (0, 50, 100, 200 Hz), *Highest high cut* (3, 3.5,
4, 6 kHz), *Fits signals* (*Weak*, *Normal*, *Strong*: how sure the fit must
be), *Response* (*Fast*, *Normal*, *Slow*) and *Splatter* (*Tight*,
*Normal*, *Wide*: how much of the station's edge it leaves in). Auto and
the settings are kept for the next session.

![Filters and DSP](manual/filter.jpg)

**BC — beat cancel**, as on Kenwood rigs: finds steady carriers in the
receive audio — someone tuning up on your frequency — and notches them out
within about 0.15 s, leaving voice alone; it adds no delay to the audio. Up
to four carriers at a time. Voice modes only: in CW and data modes (and
whenever another audible slice is in one) it is off and its button shows
dimmed, since it would remove the signal itself; back in a voice mode it
returns as you left it.

**NR2, NR4, RN2, NNR, DFNR — this device's own noise reduction**, worked out in
the phone, tablet or computer on the received audio, as in the desktop
AetherSDR's AetherDSP (the radio's NR, NRL, NRS, RNN, NRF work in the radio
itself; since build 253 / Android and Linux beta 144, asked by Peter
Portanova W2JV). One at a time: choosing one turns the other off.

- **NR2**: spectral noise reduction (WDSP's).
- **NR4**: libspecbleach's; its slider is how many dB it takes off the noise,
  0–40 (10 by default).
- **RN2**: RNNoise, a neural network trained on speech; its slider is how much
  of the original audio stays under the cleaned one, 0 % (all the noise
  away, the default) to 50 %, for a receiver that still sounds alive.
- **NNR**: WDSP's neural noise reduction; its slider is the strength, 0–100.
- **DFNR**: DeepFilterNet3, a neural network for speech; its slider is the
  most it may take off the noise, 0–100 dB (100 by default; 20–30 dB keeps
  weak signals natural).

Voice modes only: in CW and data modes they are not offered (FT8, RTTY and
the CW decoder need the raw audio), and while another audible slice is in
one they show dimmed and stay off; back in voice the one you chose returns.
The choice is kept over restarts. The one on shows as a flag in the info
panel (e.g. NR4), and Radio Setup › MIDI/Keys has a button for each.

**What they cost: processor, memory, battery.** These run on this device's
own processor all the time one is on, so they use processor time, memory
and battery; while all are off they cost nothing. Measured in December 2026
(build 252 / beta 144), receiving SSB, each held on for full minutes:

| | OnePlus Open (Android 17) | iPad Pro 12.9" 4th gen | Linux PC (virtual machine) |
|---|---|---|---|
| All off | 16 % | 52 % (whole app) | 5 % |
| NR2 | 26 % | no difference | 10 % |
| NR4 | 26 % | no difference | 13 % |
| RN2 | 65 % | no difference | 33 % |
| DFNR | 69 % | no difference | 97 % |
| NNR | 84 % | 64 % (whole app) | 98 % |

The figures are shares of one processor core: on Android and Linux the
audio thread that runs the noise reduction, on the iPad the whole app
(iOS reports no thread). Memory: DFNR adds 40–80 MB (its model), NNR about
50 MB, the others little.

- **NR2 and NR4** are light everywhere.
- **RN2, DFNR and NNR** are neural networks: on the phone they took half
  to two thirds of a core more than with all off, which shows in the
  battery, while on the iPad Pro only NNR showed at all.
- **A lighter or older device** (a smaller or older phone or tablet, an
  older processor, a Linux PC without much to spare) has less headroom
  and may strain more: the sound can break up, the display slow down or
  the device warm up and drain its battery faster. Then choose NR2 or NR4,
  or the radio's own NR, NRL, NRS, RNN or NRF, which cost this device
  nothing.

Performance figures for your own device are in the log (Log): a
*performance* line once a minute while connected.

**AGC** — off / slow / med / fast, the AGC threshold (AGC-T) and the
panadapter's RF gain (preamp or attenuator, in the radio's steps). When
the app changes the mode (the mode list, a band button, an FTx band
button, RADE), AGC follows it: **fast** for CW and data (DIGU, DIGL,
RTTY, FreeDV), **slow** for voice. Pick another AGC and the app keeps it
for that kind of mode from then on. A mode change made by another program
on the radio leaves the AGC alone.

**Auto AGC-T.** **Auto** under the AGC-T slider sets the threshold for you:

- On a radio with SmartSDR 4.3.16 and FlexRadio's Early Access licence
  (auto_agc_t), Auto turns the radio's own Auto AGC-T on (lit) and off;
  the radio then keeps adjusting AGC-T itself, and moving the slider sets
  it by hand again.
- On every other radio the app measures it: tune to a clear spot (no
  signal in the passband; Auto says so if there is one) and tap **Auto**.
  For about 13 s the app steps AGC-T from 100 down and listens to the
  receive audio (the noise level changes meanwhile); where the noise
  starts to drop is the right point, and AGC-T is set there, as FlexRadio's own
  advice does by ear. **Stop** ends it and puts AGC-T back. The value is
  kept for the band and the mode group (voice, CW, data: a CW or RTTY
  filter lets less noise through than a voice one, so the point moves) and
  set again whenever the slice comes back to that band and mode group, e.g.
  20 m CW after 20 m USB. Moving the slider by hand lets that value go.
  AGC speed stays as it is (fast for CW and data, slow for voice). For FT8,
  measure in DIGU just beside the FT8 frequencies, where it is quiet: the
  value is kept for that band's data modes.
- **FM** has no AGC on the radio (SmartSDR hides it there): Auto and
  Follow are dimmed in FM, NFM and DFM, and the note says so.

**Follow** (under Auto, on radios without the radio's own Auto) keeps
AGC-T on the noise as it rises and falls, as Thetis's Auto AGC does: at
dusk on 80 m, at sunrise on 40 m, or when you change antenna. It works
from Auto's measurement: with Follow on, a measurement also keeps the
noise floor at the slice, how many dB the noise rose per AGC-T step (the
AGC's gain a step, about 1 dB on a FLEX) and the filter width. Every
second the app reads the noise floor beside the slice again (the
display's noise estimate over about 5 kHz either side of the passband,
which leaves signals out: an AM carrier, FT8's tones and a CW signal
alike), and when it has moved enough for a change of 3 dB or more for
10 s, AGC-T moves by that much over the measured gain: lower noise, a
higher AGC-T. While it follows, the info panel reads **AGC-A** (the
screen reader adds *AGC-T automatic*); while it waits, the AGC mode's
letter shows, as after a one-off Auto measurement, which leaves AGC-T
fixed where it set it. The note under it says what it follows, or why it
waits:

- *Follows once Auto has measured this band and mode*: measure with Auto
  first (each band and mode group: voice, CW, data).
- *The filter is not the width Auto measured with*: a CW filter of 250 Hz
  after a measurement at 500 Hz (or an AM filter after SSB) lets a
  different amount of noise through; press Auto again with it.
- *AGC is off*: AGC-T is a fixed gain then and is left alone.
- *Held while transmitting*: never while you transmit (also a TUNE or an
  FT8 period) and 2 s after.
- With the radio's own Auto on, the radio follows by itself (the info
  panel reads AGC-A then too).

Moving the slider by hand lets the band and mode's measured value go, so
nothing follows there until Auto measures again. Follow stays on or off
as you left it.

**Noise line** (under Follow) shows the noise floor that Auto and Follow
work from on the display: a dashed yellow line with its dBm at the right
edge, in 2D and 3D. It is the same switch as **View › Noise floor line**
([5](#5-panadapter-and-waterfall)), off until you turn it on.

**TX filter** (TX tab): **Low** goes from 0 to 3000 Hz and **High** from 300
to 5000 Hz (since build 275, Wolfgang DJ3CW; before, Low ended at 1000 Hz and
High began at 1000 Hz), so a narrow band in the middle of the audio, such as
1250-1750 Hz, can be sent too. High stays above Low by itself.

**Sliders with − and +.** AGC-T, RF gain, each slice's volume and pan, the
squelch level, the DSP levels, RF and tune power, the microphone and
monitor levels, the TX filter, the eSSB levels, CW
speed and pitch, and Radio Setup's levels have **−** and **+** at the ends
of their slider: drag near the value, then tap − or + for one step at a
time (hold to keep stepping). The display's own sliders (levels you set by
eye) and the equaliser's bands have none.

**A slider moves only when you drag it.** Drag along it, starting
anywhere on it: the value moves from where it was by the distance your
finger travels. A tap on a slider changes nothing, and a finger that
scrolls the page across one leaves it as it was (it used to take the value
under the finger: the waterfall speed or the FFT rate could drop to their
slowest that way, thanks Rich Yost N2RY). The equaliser's bands run up and
down along the page, so they move only from their handle: a drag that starts
elsewhere on a band scrolls the page. With a mouse (a Mac) the same: drag,
a click does nothing.
The AGC, volume, filter and meter panels stay open while you set them
(see [Panels](#2-the-main-screen)).

![AGC, AGC-T and RF gain](manual/agc.jpg)

**Antennas** — the antenna ports the radio offers for receive or transmit.

![Antenna list](manual/antenna.jpg)

### Listening through a KiwiSDR

A KiwiSDR is a receiver on the internet, run by a ham somewhere else in
the world. OksaSDR can use one as a slice's receive antenna, as
AetherSDR's virtual RX antenna does: you hear the band as it sounds at
that receiver, while your Flex still transmits (asked by Dean Landis II
N7VBN and Henrik Fredskild OZ1BFM; since build 245 / Android beta 137).

1. **Find a receiver**: Radio Setup › RX › **Find receivers…** opens the
   public list (kiwisdr.com) in your browser. Note the receiver's address,
   e.g. *kiwi.example.org:8073*.
2. **Save it**: under **KiwiSDR receivers** give it a short **Name** and
   its **Address:port**, then **Add** (without a port the app uses 8073).
   **Remove** takes one out of the list.
3. **Listen**: tap the slice's RX antenna on the info panel and choose
   **KIWI:** and the name. The slice's own Flex audio goes quiet and the
   receiver plays; the RX antenna shows **KIWI:** and the name. Choose
   ANT1 (or another of the radio's antennas) to go back to the Flex.

![Radio Setup › RX: KiwiSDR receivers](manual/setup-kiwi.jpg)

While a KiwiSDR is the slice's antenna:

- It follows the slice: frequency, mode and filter, also as you tune.
- The speaker's volume, Mute and pan for the slice set the KiwiSDR's
  audio.
- The S meter reads the KiwiSDR, and the waterfall shows its rows when it
  sends them (a receiver's narrowest span can be wider than yours). The
  spectrum trace above stays the Flex's.
- It is silent while the radio transmits or tunes, and plays again as
  soon as the radio is back in receive.
- FT8, FT4, RTTY and PSK still decode the Flex (through DAX), so PSK
  Reporter reports what your own antenna hears.
- Receive only: the radio is told nothing about the KiwiSDR.
- After a lost connection to the radio the slice listens through it again
  by itself (since build 277).
- Beside **Find receivers…** the state shows: *Connecting…*, *Listening
  through* the name, or why a receiver refused.

Many KiwiSDRs have a few listener slots and a time limit per listener,
and some allow only their own web page, not other programs: the app then
says so and the slice goes back to the Flex. The receiver's operator sees
your internet address and the callsign set in Radio Setup › Radio.

### Listening through another FLEX of yours

If you have two FlexRadios, transmit on one and listen on the other: the
station that hears better can be the receive antenna of the one that is
heard better (asked by Ian Gilchrist VK1HF; since build 277).

1. **Add the radio**: Radio Setup › RX › **Other FLEX radios** ›
   **Add a radio…** and choose it. The list has the radios you have saved on
   the start page, those on this network, and those of your SmartLink
   account while you are signed in.
2. **Listen**: tap the slice's RX antenna on the info panel and choose
   **FLEX:** and the radio's name. The info panel then shows the name in
   the RX antenna's place. Choose ANT1 (or another of this radio's
   antennas) to go back.

![Radio Setup › RX: Other FLEX radios](manual/setup-otherflex.jpg)

While another FLEX is the slice's antenna:

- It follows the slice: frequency, mode and filter, also as you tune.
- The sound, the S meter, the spectrum and the waterfall come from it. The
  speaker's volume, Mute and pan for the slice set its audio.
- It is silent while this radio transmits or tunes, and plays again as soon
  as this radio is back in receive.
- While OksaSDR is in the background the sound goes on, and the other radio
  sends next to no spectrum and waterfall, as this one.
- It cannot transmit: OksaSDR asks it only for receive audio and the
  display, and takes the transmit off its slice. PTT, Tune, the power and
  everything else on the page are always this radio's.
- It takes one station, one panadapter and one slice there. A radio that
  has none free says so, and the slice goes back to its own antenna.
- FT8, FT4, RTTY and PSK still decode this radio (through DAX), so PSK
  Reporter reports what this radio's antenna hears.
- After a lost connection the slice listens through it again by itself.
  After your own Disconnect it starts on its own antenna.

### Live translation

Writes what a station says in another language as English text over the
waterfall, while it speaks: 36 languages, into English only (since 1.1
(285)). It is off until you turn it on.

It works on the device itself. The speech and translation models were kept
small so that a phone can run them without the internet, and nothing you hear
is sent anywhere. It is text and not a voice on purpose: you go on hearing the
station itself, and read beside it.

| Phone upright | Phone on its side |
|---|---|
| ![Live translation on a phone](manual/translate-phone.jpg) | ![Live translation on a phone on its side](manual/translate-phone-side.jpg) |

![Live translation on an iPad](manual/translate-tablet.jpg)

*The pictures: the app's demo radio, with Spanish speech made by a computer
played into it.*

**Turn it on**

1. **Get the language**: Controls › Audio › **Live translation** ›
   **Choose a language…** opens Radio Setup › Audio. Under **Languages**
   press **Download** beside the language the station speaks. The first one is
   46 to 74 MB. Some languages share a part (Spanish, Italian and Portuguese,
   for example): the next one of them is 13 to 24 MB. The size is beside each
   name. Nothing is downloaded before you press, and after it the translation
   works without the internet. Keep OksaSDR in view until the download is
   ready: a phone stops it when you go to another app.
2. **Turn it on**: Controls › Audio › Live translation shows **Off** and the
   languages on this device; tap the one the station speaks. It stays on, also
   the next time you open the app, until you tap **Off** or the **×** in the
   text box.
3. **Tune the station well**, as for your own ears: the right sideband and the
   voice at its natural pitch. The text follows the slice you have in use.

![Controls › Audio: Live translation](manual/translate-controls.jpg)

**What you see**

- **Grey** words are what has been heard so far; they change while the station
  still speaks. **White** is the finished sentence. The first words come 2 to
  3 seconds after a sentence begins, and the finished line about 4 seconds
  after it ends. A speaker who never pauses, such as a newsreader, is
  cut into pieces of up to 20 seconds, and the grey words may stand still
  meanwhile.
- The language is at the right end of the box. A press and hold on the box
  opens its settings. A tap on it does nothing, so a tune by tap beside it
  works as ever.
- The box is over the foot of the waterfall, never over the frequency scale.
  In a low waterfall it has fewer lines. Big buttons does not show it. In an
  [own layout](#own-layouts) it can be a block of its own: **+ Add › Live
  translation**.
- The lines go away when you tune to another station (500 Hz or more), change
  the mode or the slice, or after 2 minutes.

**How well it reads**

| The station | What you get |
|---|---|
| Strong and clear | Most of what is said, with a wrong word here and there |
| Medium, some noise or fading | The subject and about half of the sentences |
| Weak, or under other stations | Nothing: what is too unsure is left out, and the box says *Speech, but too unclear to write* |

In our tests Arabic, Korean, Italian, Japanese and Spanish stood noise best,
and Dutch, Ukrainian, French and German least.

It is a machine's reading, so check what matters by ear. Names, callsigns and
spelled letters are its weakest point: never log a call from it. Choose the
right language: a wrong one can write sentences that nobody said. It reads all
the speech this device plays from the radio, so with two slices heard at once
mute the one you do not want translated. When the slice listens through a
[KiwiSDR](#listening-through-a-kiwisdr) or [another
FLEX](#listening-through-another-flex-of-yours), it reads that one.

**When it works.** In the voice modes (USB, LSB, AM, SAM, DSB, FM, NFM and
DFM) with the sound on this device (Controls › Audio › Sound from), for
receiving only: it waits while you transmit. It rests while the app is in the
background or the text is not in view, so the sound can go on without it. It
takes about 100 to 160 MB of memory while it is on, and on the one phone
measured it took 5 to 10 % more battery than listening without it. Off,
nothing of it runs.

**Its settings**: Radio Setup › Audio › **Live translation**

- **Show the original words too**: what was heard, in the station's own
  language, above each English line. Good for learning, and for seeing where a
  mistake came from.
- **Show words while they are spoken**: *Off* shows only the finished
  sentences and saves some battery.
- **Lines**: at most 2, 3 or 5.
- **Text colours**: **English**, **Spoken now** and **Original**, each in the
  colour you choose.
- **Languages**: **Download**, **Cancel** while it loads, **Remove** to free
  the room. One language takes 57 to 97 MB on the device.

![Radio Setup › Audio: Live translation](manual/setup-translation.jpg)

| You see | What it means |
|---|---|
| *Starting…*, *Listening…* | It is getting ready; it waits for speech |
| *Speech, but too unclear to write* | It hears speech but is too unsure of the words |
| *Paused while transmitting* | It goes on when you let go of PTT |
| *The sound is on the radio, not on this device* | Controls › Audio › Sound from › **This device** |
| *Device too slow: some speech left out* | The device cannot keep up. Turn **Show words while they are spoken** off |
| *No answer from the server*, *The download was cut off* | Check the network and press **Download** again: a file that came whole is not fetched twice |
| *The downloaded file is damaged* | Press **Download** again |
| *There is not enough free space on this device* | Free some room: a download needs 150 to 220 MB for a moment |

The languages: Afrikaans, Arabic, Bulgarian, Chinese, Croatian, Czech, Danish,
Dutch, Estonian, French, German, Greek, Hebrew, Hindi, Hungarian, Indonesian,
Italian, Japanese, Korean, Latvian, Lithuanian, Norwegian, Persian, Polish,
Portuguese, Romanian, Russian, Serbian, Slovak, Slovenian, Spanish, Swedish,
Thai, Turkish, Ukrainian and Vietnamese. Others, Finnish among them, are not
there. On an iPhone, iPad and Mac the system may remove a downloaded language
when the storage is nearly full; download it again then.

### Two radios at once

Two FlexRadios of yours can be open in OksaSDR at the same time, each with
its own slices, controls and sound (asked by Ian Gilchrist VK1HF; since
build 278). One of the two transmits at a time.

**To open the second radio**: connect to the first one as usual, then Setup ›
Radio › **Second radio** › **Open a second radio…** and choose it. The list
has the radios saved on the start page, those on this network, and those of
your SmartLink account while you are signed in.

**To close it**: Setup › Radio › **Second radio** › **Close** and the radio's
name. *Disconnect* on the second radio's page closes it too; on the first
radio's page it ends both. If the link to the first radio is lost, the second
one stays on the screen while the app connects to the first again.

![Two radios on a large screen](manual/two-radios.jpg)

What you see:

- **The slice row** has the slices of both radios, each with its radio's name:
  *A Home 7.100 LSB*, *A Cabin 14.200 USB*.
- **A tap on a slice chooses its radio too.** The controls, Setup, the meters
  and the frequency are then that radio's; its name is at the top of the page
  and of Controls and Setup. On a phone the page turns to the other radio.
- **On a tablet, a computer or an open foldable** both radios' displays are on
  the page, each with its radio's name in the corner. The Maestro, KX3 and
  Radio face layouts, Big buttons and phones show the chosen radio's display.

Transmitting:

- **The red mark on a slice button shows which radio transmits.** PTT, KEY,
  the paddles, the Space key and a PTT button always key that radio, whichever
  page you look at.
- **To transmit with the other radio**, hold its slice button and choose
  *Make TX slice*. The first radio has it back when the second one is closed.
- **CQ and FT8 / FT4 answers, RTTY, PSK, SSTV and JS8, the macros, TUNE, ATU
  and the SWR sweep** belong to the page you are on. On the radio without
  transmit they send nothing and say which radio has it.
- While one radio transmits, the other one is silent, so its sound does not go
  out through your microphone.

Good to know:

- The log, the online logbooks, spots, alerts, controllers and network
  amplifiers are the app's, one of each: contacts from both radios go into the
  same log.
- The settings of the app (layouts, colours, meters) are the same for both
  radios. What the radio keeps itself, such as the filters, the RF power and
  the antennas, is each radio's own.
- Two radios take about twice the network traffic of one, and more memory and
  battery.

### Links that tune

Another app, a web page or a shortcut can send OksaSDR to a frequency with
a link (since build 275; asked by Ian Gilchrist VK1HF and Tyler Akerman
K0OTC). It works on iPhone, iPad, Mac (Apple silicon), Android, Windows
and Linux:

`oksasdr://tune?freq=14.044&mode=CW&call=VK3PF&ref=VKFF-6017`

| Part | What it is |
|---|---|
| **freq** | the frequency in MHz with a decimal point. The only part that is needed |
| **mode** | CW, SSB, USB, LSB, AM, FM, FT8, FT4, RTTY, PSK31, DIGU and so on. SSB takes the band's sideband. Without it the mode stays |
| **call** | the station, for the *Log* tab's Call. Your own call changes nothing there |
| **ref** | its POTA or WWFF park, for the log |
| **slice** | the slice to move, by its letter: `slice=B` (since build 276; asked by Tyler Akerman K0OTC). Without it the slice in use moves |

- **The link never transmits.** It does what a tap on a spot does with
  Setup › Spots › *A tap on a spot* on **Tune**, whatever you have chosen
  there: the slice in use moves, and nothing is called or answered.
- **With `slice=B`** slice B becomes the slice in use, as with a tap on its
  button, and moves. If it is not open, nothing moves and the app says so.
- **No radio connected:** OksaSDR connects to the radio you used last and
  tunes after that (since build 277): the start page says *Will tune to
  14.044 MHz CW, VK3PF after the connection.* If no radio has been used yet,
  or that one does not answer, it says *Choose the radio.* and waits 15
  minutes for you to connect to one; **Last used:** tries that radio again.
  To be asked every time, choose *The radio I choose* in Setup › Alert ›
  **Tune connects to**. **✕** forgets the link.
- **While you transmit** the link waits until the transmission has ended.
- **A locked slice** stays where it is, and the app says so.
- An FT8 or FT4 link opens the band's FT8 or FT4 frequency and the *FTx*
  tab, as such a spot does.

In Apple's Shortcuts app the action is *Open URLs*. On Windows and on Linux
(the AppImage) OksaSDR takes these links to itself when it starts, and a
link goes to the copy that already runs.

### Turning the antenna: a rotator

OksaSDR turns your antenna to the station you want to work (since build
279; asked by Sergio Landoni LU7YS, Mohammed Alkhayarin A71AT and Dave
Marcus KM7BVA). It never turns the antenna by itself: it asks, and you
press.

**Set it up** in Setup › **Amp** › **Rotator** › **+ Add a rotator**, up to
four of them. **Reached through** is how the app talks to it:

| Reached through | What it is |
|---|---|
| **Web controller** | a controller with its own web page and the rotor interface of LU7YS: the address of that page |
| **PstRotator** | PstRotator or PstRotatorAz on a PC, with *Setup › UDP Control* on in it: the PC's address |
| **Hamlib** | Hamlib's `rotctld` on a computer or a Raspberry Pi: its address |
| **Green Heron** | Green Heron's Everyware server: its address. It takes headings but has no stop |

Write the **Address**, and a **Name** such as *Tower 1*. The line below tells
whether the rotator answers and where the antenna points. The device must be
in the same network, or reached through your VPN. The bearings need your own
place: your callsign gives it roughly, your locator (Setup › **Logging** ›
**Station**) exactly.

**On the display** a small compass with the heading then stands beside *RF
GAIN*. A tap on it opens the **rotator's panel**: a compass where you tap the
direction, a field for the heading in degrees, buttons for the station you
last tuned to (short and long path), **Rotate to 278°** and **STOP**. With
more than one rotator their names are at the top.

**Favourite headings** (since build 280, asked by Sergio Landoni LU7YS): choose
a direction and tap **★** (with nothing chosen it takes the heading the antenna
points to now), write a name such as *Japan* and **Save**. Each rotator keeps up
to eight of its own. A tap on a favourite only chooses it; **Rotate to** turns.
Press and hold one to rename or **Remove** it.

**The permitted sector** (since build 280): where the controller tells its limits,
as the web controllers of LU7YS do, the part of the compass the antenna may not
turn to is shaded. A heading chosen there says *Outside the sector your controller
permits*; the controller decides whether it turns.

**A tap on a spot** tunes to it as before, and the app asks **Rotate to
CALL?** with the short path, the long path and **✕**. Leave it, and it goes
away in half a minute; nothing turns. It does not ask when the antenna
already points there. A press and hold on a spot shows its details with the
same buttons.

**While the antenna turns**, a red **STOP** is on the display, in *Big
buttons* too.

**As a meter:** any meter can show **Heading**, 0 to 360 degrees (tap the
meter, group *Rotator*). **In a layout of your own:** **+ Add › Rotator** puts
the compass on the page; made large, it has the whole panel in it.

> Stop the antenna at the controller itself if something is in its way: a
> network can fail at the wrong moment. The rotator's own limits stay in its
> controller.

![The rotator's panel](manual/rotator.jpg)

## 4. Meters and slices

![Slice row](manual/slicerow.jpg)

**Meters.** Two meters, at the ends of the slice row. Tap a meter to choose
its style and what it shows — separately for receive and for transmit (e.g.
S, then SWR on the air). In the list, receive's choices are in a box
of their own with a blue **RX** tag and transmit's in one with a red
**TX** tag. Choices are remembered. While receiving, a meter names in
small red letters what it shows on the air: on a bar in place of its
marker, on an analog face at its lower right (since build 245, asked by
Larry Averbeck W9FLA). Since build 249 the names are Larry's: the
quantity's letter and where it is read, **e** the radio (the exciter),
**t** the tuner, **a** the amplifier: **Pe** / **Pt** / **Pa** power,
**Se** / **St** / **Sa** SWR, **Te** / **Ta** temperature, **Ve** / **Va**
volts, **Ra** the amplifier's reflected power, **Fe** / **Fa** fan,
**Ia** the amplifier's current, and **Alc**, **Mic**, **Comp**. Each
meter has one of these styles:

- **Analog** — an arc and a needle; it stays analog while transmitting too.
- **All scales** (since build 276, on an iPad, a Mac, Linux, Windows or a
  large Android tablet; asked by Leon Singh 9Z4BM) — one face with S, PO, SWR,
  ALC and COMP as arcs one under another, as on the front panel of many
  radios, and with an amplifier set up its current **Id**. The needle reads
  what you chose for the meter: its arc is lit and its reading is in figures
  at the bottom. On the air a small yellow mark on each of the other arcs
  shows its own reading, so power, SWR, ALC and compression are seen at one
  look. Another choice, such as Mic or Temp, gets an arc of its own at the
  bottom. A low meter shows as many arcs as it has room for, and one too
  low for them shows *Analog*.

  ![All scales, receiving](manual/meter-all.jpg)
- **Bar** — one bar.
- **Two bars** — two bars, one over the other, each with its own receive
  and transmit choice: tap the upper or the lower bar to choose what that
  bar shows. Two bars at the left give three readings on the air, e.g. SWR
  and Mic at the left and Power at the right (four with two bars at both
  ends).
- **2 analog** (an iPad, a Mac, a computer or a large tablet) — the same two readings as two analog meters
  side by side, the first at the outer edge: tap either one to choose what
  it shows. With 2 analog at both ends, transmit shows four needles, e.g.
  SWR and Mic at the left, ALC and Power at the right. Where the window
  leaves too little room for two faces, they show as two bars until there
  is room again.
- **3 analog**, **4 analog**, **3 bars**, **4 bars** (since build 256; on an
  iPad, a Mac, Linux, Windows or a large Android tablet; the user's wish: power and
  tuner readings on the air at once) — three or four meters at the end,
  each with its own receive and transmit choice (tap one to choose): faces
  side by side, or bars in columns of two. They show only where the row's
  end has the room for them at the size two have: in a narrower window
  fewer show (two, as 2 analog or 2 bars), never smaller, and the list
  says *2 of 3 here*. A face counts the width it really takes at the
  row's height, so on a 1920-pixel-wide window 4 analog fits at both ends
  beside one slice (since build 257; three before, with half the row
  empty); on an iPad on its side two stay. An own
  layout's Meter 1 and Meter 2 blocks take the same styles, as many as
  the block holds.

Each bar has the analog meter's scale under it — S1…S9 then +20/+40/+60 in
red on the S meter, five values with the alarm range in red on the others —
and the reading's name and value above it. Since build 282 the alarm range is
the same bright red as an amplifier's OPERATE sign, in the dark and in the
light theme, and a thin mark stands at the reading, so it is seen on the red
too; the S meter keeps its dim red, as a strong signal is no danger. A low bar (iPhone landscape)
keeps the ticks and leaves out the numbers. Bar meters take the width the
slice buttons leave free: in landscape they reach up to the slice buttons,
and with one or two slices open they use the second slice column's room.
An analog meter takes that room too (since build 234; thanks Ian Gilchrist
VK1HF): the slice row is as high as the meters with one slice, and stays
so; a second slice goes under the first in lower buttons, so the meters
keep their size, and from the third slice on the meters get narrower but
keep the row's height (a narrow face swings its needle less, so it still
fills the height). On a narrow face the scale's numbers that would touch
are left out, their ticks kept, and the reading shows without its unit.

![Meters while transmitting](manual/tx-meters.jpg)

![Meter list](manual/meter.jpg)

![The amplifier's readings on the meters while transmitting](manual/meter-amp.jpg)

Receive offers S, Mic, Temp (the radio's own PA temperature; the amplifier's is Amp Temp), supply voltage and Fan; transmit adds
Power, SWR, ALC and Compression, which the radio reads only while
transmitting, and leaves S out (it has nothing to read on the air).
**Fan** is the radio's main fan speed in RPM, offered where the radio
reports it (since build 221, on Android and Linux since beta 123;
thanks John N1JM). Its scale goes to 2000 RPM and grows when the fan runs
faster: to 4000, then to the radio's own top for the reading (8192 RPM on
a FLEX-6600M, whose fan idles near 800).
**Power** has the radio's scale: 0-120 W red from 100 W, 0-600 W red from
500 W on an Aurora or a radio over 100 W, a QRP radio's own power times
1.2. With a Power Genius XL in OPERATE it shows the amplifier's output on
0-2000 W, red from 1500 W (in STANDBY the radio's own again).
With an amplifier set up ([Radio Setup › Amp](#9-radio-setup)), every
meter, in receive and in transmit, also offers its readings under
**Amplifier**, and the radio's own readings then stand under **Exciter**
(the e of the meters' Pe, Se…; since build 251 / Android and Linux beta 143, Larry Averbeck
W9FLA's request; with the radio alone there is no heading): *Power* (0-1600 W), *Refl* (0-200 W, red from 2:1 at the
present power), *SWR* (red from 2:1, – below 1 W), *Temp* (0-100 °C, red
from 70: the RF2K-S goes to standby at 72 °C), *Volts* (40-60 V) and
*Current* (0-60 A; 0-70 A for a KPA1500; its *Temp* 0-120 °C, red from
100: it faults at 112 °C), and for a KPA1500 *Fan* (its fans' speed now,
0 off to 5, *Fan 3 (min 2)* with the minimum set). A KPA500's on its own
scales: Power 0-600 W red from 550, Refl 0-100 W, Volts 40-70 V, Current
0-25 A. The meter names them *Amp Power*, *Amp Temp*… where
there is room and *Amp* where not (the value's unit and the scale tell
which). Forget the amplifier, and a meter showing one of them goes back
to its usual reading. A Power Genius XL the radio reports gives these
readings too when no RF2K-S or KPA1500 is set up: Power on 0-2000 W red from 1500,
Current on 0-70 A. A Tuner Genius XL adds **Tuner**: *Power* (the power
through it, 0-2000 W) and *SWR* (red from 2.5, – below 5 W), so the four
meters can follow the amplifier and the tuner without the Amp tab open. A
KAT500 (with no Tuner Genius XL) adds **Tuner** *SWR*, the last it
measured, while the radio transmits. An RF2K-S or KPA1500 with neither
adds **Tuner** *SWR* for its own ATU: the amplifier's SWR (it reports no
other, so the same as *Amp SWR*), with the ATU's state on its name (since
build 233 / Android beta 130).
An amplifier reading's name is filled with the amplifier's state, in the
colours amplifiers' own lamps use: **red** Operate, **green** Standby,
**orange** a fault (*Amp !* on a small phone); a Power Genius XL in
FlexRadio's own scheme instead (since build 255, as its front panel and
SmartSDR; thanks Larry Averbeck W9FLA): **yellow** Standby, **green**
Operate, **red** while the radio transmits. The colour alone tells the
state (since the Christmas build; thanks Larry Averbeck W9FLA): Radio Setup ›
App › **Amp and tuner state on meters: Colour + word** puts OPER / STBY in
the name where the meter has room (*Amp Power OPER*), as before; a fault
always says so, and a tuner's BYPASS or TUNING too. A screen reader says the
state either way. A tap on that name (the rest of the meter still chooses what it shows)
opens the amplifier's modes: its model and mode (*KPA1500: OPERATE*) with
**Amp tab ›** beside them, after a fault the fault with **Reset fault**
(orange) beside it, and **Standby** / **Operate** (the present one in its
colour; the other asks first, the question in the title and **No** /
**Yes** in the buttons' place); with Control off (Radio Setup › Amp)
*Read only* in their place (since build 230 / Android beta 129; Amp tab
and Reset fault share the title's and the fault's rows since build 233 /
beta 130, one row fewer). It follows the amplifier the meters read: an RF2K-S, KPA1500,
KPA500 or Power Genius XL (a PGXL's alert is its fault; it has no **Reset
fault** here). Build 230 / beta 129 coloured an RF2K-S's alone (thanks
Sergio LU7YS); every one since build 233 / Android beta 130.
In receive, **Tuner SWR** keeps the SWR the tuner last read in transmit on
this band: a thin mark on its scale and the number with its age
(*1.35 · 12 min*; *1.35* on a narrow meter), or *not read yet* (*none*)
until the tuner has read one on this band since the app started, a
reminder to check it before a long over; a band change clears it (since
the Christmas build, asked by Larry Averbeck W9FLA).
A **Tuner** reading's name is filled with the tuner's state the same way:
**red** in line (a Tuner Genius XL's Operate, a KAT500's Auto or Manual)
and while it tunes, **green** Standby, **blue** Bypass, **orange** a fault,
the word where the meter has room (*Tuner SWR BYP*); a Tuner Genius XL in
FlexRadio's scheme since build 255 (**green** in line, **red** while it
tunes, **yellow** Standby, **blue** Bypass). Without an Amp or Tuner meter in view the same
states show as small **Pa** and **Tnr** marks before TUNE in the info
panel's second row, each while its device is there, in the same colours; a
tap opens its modes as on a meter's name (since build 255, asked by Larry
Averbeck W9FLA). A tap on it opens
the tuner's modes: a Tuner Genius XL's **Standby** / **Bypass** /
**Operate**, a KAT500's **Auto** / **Manual** / **Bypass** (after its
fault **Reset fault** beside the fault), a KPA1500's ATU **In line** /
**Bypass** (*Tuner IN*, *Tuner BYP*), each asked first, with Control on
(Radio Setup › Amp), and **Amp tab ›**; an RF2K-S's tuner (Auto, Manual,
Bypass, tuning) is shown read only, as its interface cannot set it (since
build 233 / Android beta 130).
While [RADE](#8-controls) runs, receive also offers **SNR** (thanks Scott
L Stanford), the RADE decoder's own on 0-20 dB, *–* until it is synced;
a meter showing it goes back to its usual reading when RADE is off and
to SNR the next time RADE is on. **Mic** is on the left meter and its lower bar
(on a tablet the side panel covers the right one). With this device's microphone it shows the
level of the audio as it is sent (after the processing in Controls → eSSB):
while you transmit, and in receive too while Controls → TX or eSSB is open,
so the level can be set before going on the air; with a microphone on the radio
it is the radio's own meter.

**Peak hold.** Each meter keeps its highest reading — an amber needle on
the analog meter, an amber marker across the bar — then lets it fall back,
so a voice peak or a burst of noise can be read. *Peak hold* in the meter's
list sets it for all meters, as the desktop S meter's decay: *Off*,
*Fast* (0.2 s, then 20 dB/s), *Medium* (0.5 s, then 10 dB/s; the
default) or *Slow* (1 s, then 5 dB/s); other scales fall in the same time
for their span.

**Slices.** Each slice is a button between the meters ("A 14.100 USB"; on a
phone without the mode, which is beside the frequency). Its frequency is in
whole kilohertz, with the hundreds of hertz after it when there are any:
*7.179*, *7.1795* (since build 276, asked by Stefan DF6VI; before it 7.0155
read 7.016). The
transmit slice carries a red **TX** tag with the set power in it (thanks
Evgeny R0ACS): *TX 100 W* on a 100 W radio, and on an Aurora, whose power
is set as a share of its 500 W PA, the watts that share gives (*TX 465 W*
at 93 %; since build 255, asked by Ian Gilchrist VK1HF; the TX power
popup shows both, *RF power 93 % (465 W)*), and *AMP* after it while an amplifier is in
Operate, as the radio's power is then its drive. Where the slice button is narrow
(three or four slices on a phone) the tag shows *100 W* alone, and narrower
still *TX* over the power in small type. A tap on the tag
opens the RF power slider under it, the TX tab's; the power out is on the
Power meter. The second slice goes under the first, the third and fourth
beside them (since build 234): from the second slice on the buttons are
lower, two in the height of the meters (down to 20 points on a phone on its
side), so the row never grows when a slice opens.

- Tap a slice to make it the active one (tuning, info panel and controls
  follow it).
- Press and hold for **Make TX slice** and **Close slice**. A slice closed
  alone on its panadapter takes the panadapter with it, so the radio's
  panadapters stay free for your other devices (the last one stays).
- **Follow another slice** (press and hold, **Follow B at −500.000 kHz**,
  since build 233 / Android beta 130; asked by Alexander DL5VZ for
  QO-100, as on the Maestro): the slice keeps the offset it has now from
  B and moves with it as B is tuned, so a transmit slice on the
  upconverter's frequency stays matched to the receive slice on the
  downconverter's. **Stop following slice B** ends it, as closing either
  slice or disconnecting does. The slice button then takes two lines on every
  device: the letter and frequency on top, *←B* and the TX tag under them.
  With **Keep TX on the TX slice** (Setup › FTx) the TX tag carries a lock,
  on the same second line. A tap on the tag of the active slice opens the
  power slider; on another slice's two-line button the first tap selects it.
- **+ Slice** and **+ Pan** (bottom right of the waterfall; in the PTT row
  on a tablet, a Mac and Linux) add a slice or a
  panadapter: **+ Slice** another receiver on the band this panadapter shows,
  **+ Pan** a panadapter of its own with its own slice, for another band.
- **Slices on several bands.** The radio hears a slice only on the band its
  panadapter is on: elsewhere it gives noise, or another slice's audio. So a
  slice you take to another band than the other slices on its panadapter
  (**Band**, a typed frequency, a spot, a memory, the FTx tab's bands) gets a
  panadapter of its own first, keeping its letter, mode and transmit; the
  other slices stay where they were. A slice left on another band than its
  panadapter anyway (tuned there by a drag or the knob, or no panadapter
  free) has an orange outline on its slice button; the FTx tab says so while it
  decodes. Tune it back, or give that band a panadapter (**+ Pan**). Only
  the panadapter on the screen streams at full width; the others are sent
  narrow while hidden (their slices go on receiving and decoding), so
  several bands fit a slow link, such as a mobile network to a remote
  station.
- Closing the transmit slice hands transmit to the slice that stays, so PTT
  keeps working.

## 5. Panadapter and waterfall

![Panadapter and waterfall](manual/spectrum.jpg)

- **Tap** to tune to the touched point (on the tuning step). In CW a tap
  lands on the CW signal nearest the touch, within about a finger's width,
  so you hear it at your pitch even when the tap misses it a little; where
  there is none it tunes to the touched point, to the hertz.
- **Drag inside the filter passband** to tune; the slice follows the finger
  in tuning steps (STEP), so it stops on a round frequency.
- **Drag a passband edge** (a finger's width around either edge line) to
  set the filter in 10 Hz steps, for any width; the filter list's eight
  widths stay as they were. (Since build 285; before it the drag moved the
  view or tuned instead.) Where the filter is narrow on the screen, take the
  small grip beside the edge (‹ or ›): it moves the edge slower than the
  finger and shows the width meanwhile.
  Holding the finger at either edge keeps tuning, faster nearer the edge.
- **Drag anywhere else** to move the view; the frequency stays.
- **Pinch**, or **− / +** (bottom left; in the PTT row on a tablet, a Mac
  and Linux), to zoom around the slice.
- **Band** (beside − / +) zooms out to the whole band you are on; tap it
  again to return to the slice. Off every band (the view dragged or tuned
  outside one), it goes back to the slice's band, or else the nearest one.
  With the band buttons hidden (B/S, or a very low landscape screen) it opens
  the bands instead.
- **B/S** (bands / steps) hides the band buttons and the step buttons, or brings them back; while they are hidden it has an amber frame and reads *B/S ▲*, and in landscape these buttons move into the empty row under the waterfall.
- The **frequency scale** runs along the top of the waterfall.
- The **dBm scale** at the left: drag it up or down to move the trace (the
  reference level; this turns the spectrum's *Auto* off, View gives it
  back). In 3D, as on the desktop, the 3D levels stay automatic:
  the floor (the 3D zero) follows the noise and the scale runs from it to
  the top. Dragging sets **3D floor**, how far under the noise the zero
  sits (0–24 dB, default 6): drag up and the noise rises, down and it
  sinks. The same setting is a slider in View.
- The **divider** between the spectrum and the waterfall (a short bar on
  the line, right of centre): drag it up or down to give the spectrum or
  the waterfall more room, as on the desktop. The new split applies when
  you lift your finger (a line shows where it goes; the waterfall starts
  over at its new size) and is remembered. Double-tap it for the
  automatic split.
- **RF GAIN +8 dB** (top right) shows the RF gain; tap it for AGC, AGC-T and
  RF gain. A gain step shows on the
  waterfall and trace, as on the desktop.
- The **slice** is a white dashed line at its frequency in data, CW and
  RTTY modes, with the frequency beside it at the foot of the spectrum; in
  voice modes (USB, LSB, AM, FM) the line is left out, as the passband's
  edge marks the carrier there, and the frequency stays beside it. The
  **filter passband** is the shaded band between two solid yellow edges,
  on the correct side for USB/LSB (in LSB the carrier is at its right edge,
  in USB at its left) and centred for CW/AM. Other slices are marked with their letter;
  tap one to select it.
- Your own transmission shows in the waterfall when *Radio Setup ›
  Transmit › Show my transmission in the waterfall* is on (the radio's own
  setting, the same as SmartSDR's Show TX in waterfall). Off, the waterfall
  waits while you transmit and goes on after.
- In CW, decoded text runs along the top of the waterfall.
- **Spots** — callsigns along the top of the spectrum at their frequency:
  the spots the radio holds, from this app's DX cluster connection, its
  POTA and WWFF park spots and any other program on the radio. Tap one to
  tune to it (the mode follows the spot, as on the desktop, and the view
  centres on the filter); with Setup › Spots › *A tap on a spot* on
  *Answer* (the default) an FT8 or FT4 spot's tap also calls the station,
  and a CW, RTTY or PSK spot's tap answers it; on *Tune* the tap only
  tunes (*Setup › Spots* below). A spot shows in the text
  and background colours its program gave it, so a logging program's
  colours for a new country, a new band or a worked station show here too
  (since build 274; by TnxQSO; a park you have not hunted is filled in the
  spot's colour instead). With Setup › Spots › *Spot colours* on *By my
  log*, a DXCC you need, also one new on this band only in the spot's
  mode, is filled in a colour of its own, before both of these, and the
  others from the cluster, RBN and PSK Reporter are light grey. Close ones stack in up to four rows; zoom in to see more. In View, *Spots* shows or hides them,
  *DX cluster* connects the app to a cluster of your choice and *Park
  spots* brings in the POTA and WWFF activators.
- **Notches (TNF)** — **press and hold** on the display where a notch
  should go, or tap *+ TNF* in Controls → DSP for one in the middle of the
  passband: the notch panel opens for the new notch, drawn on the display
  but not yet on the radio, with its width (50–500 Hz, 100 Hz to start),
  depth, *Permanent* and a 10 Hz nudge either way. **Add** puts it on the
  radio (it lights up once you have chosen a setting, since build 236);
  *Close* or a tap outside the panel leaves none, so an accidental hold no
  longer adds a notch. A notch shows as a band through spectrum and
  waterfall (yellow, or green when permanent) with a handle on top
  outlined in black: filled while TNF is on, hollow while it is off. Tap
  it for the same settings and *Remove*; *TNF on/off* there is the radio's
  switch for all notches — they only work while it is on. Drag a notch
  along the spectrum (not the waterfall) to move it. The panel opens
  beside the notch, on the side with room, so the notch and the signals
  next to it stay in sight while you set it; where neither side has room
  (a phone upright, a foldable's screens) above or below the display, and
  in the 3D view never over the notch's handle on the strip under the 3D
  picture. Drag it by its title to put it elsewhere, and it opens there for
  the rest of the session (thanks Larry Averbeck W9FLA).

![Notch settings](manual/tnf.jpg)

**RTTY.** With the slice in **RTTY** (the mode button, or a tap on an RTTY
spot), the app decodes it itself: the text runs along the top of the
waterfall in the same two lines as decoded CW. Before the first letter the
line says what it listens for. The signal's mark tone (the upper of its two
traces, 170 Hz apart) must sit on the dial frequency (the white line; the
radio's RTTY filter is around it): **tap the signal** on the display, on
either trace or between them, and the slice goes onto its mark. A tap on
an RTTY spot does the same (spots give the mark or the signal's centre;
while the station is listening, the app looks again for a few seconds). A
tap on the line opens the **RTTY** panel: the text so far (newest at the
bottom, *Clear*), **Decode on / off**, the **Shift** (*Auto* takes the
radio's, 170 Hz for amateur RTTY, 425 or 850 for others), the speed
(**45.45** baud for amateur RTTY, 50, 75), **Reverse** for a signal with
mark and space swapped, the **Mark** tone (*Mark auto* takes the radio's,
normally 2125 Hz), whether it has **locked on** (with the SNR),
**Autotune** (the slice onto the mark of the signal in the passband, after
tuning by the knob or the steps) and **Squelch** (on by default: the
letters band noise makes between transmissions are held back; off, a weak
signal can be read letter by letter). Sending RTTY is on the same tab:
the text field and the macros, described with the RTTY tab above.

**View** (in Controls) switches between the 2D waterfall and the **3D**
stacked trace and sets the levels. They work as on the desktop AetherSDR:

- **Noise floor line** — *On* draws the noise floor the app reads (the
  one Auto AGC-T and Follow use) as a dashed yellow line across the
  spectrum, *noise -127 dBm* at its right edge; in 3D it lies at the
  surface's front row. Off by default; the AGC panel's **Noise line** is
  the same switch.

- **Slice centred** — *On* keeps the active slice in the middle of the
  panadapter however you tune it (the knob, − / +, the mouse wheel, a typed
  frequency, a band button, a spot, a logging program over CAT), as the
  desktop's Center Lock (since build 251 / Android and Linux beta 143, asked by Joe N9VX). *Off*,
  the display moves only when the slice nears its edge, and a typed
  frequency centres the slice's passband. A MIDI button can switch it
  (*Slice centred* in Setup › MIDI/Keys).

- **Spectrum** — *Auto* keeps the noise floor a quarter of the way up and
  follows it calmly: it rises only once a change has lasted over a second
  (a lightning crash does not lift it), falls quickly, and re-locks after a
  retune or zoom. **Range** is the height of the scale, in Auto too; with
  Auto off, **Reference** is the top. The trace is lightly averaged.
- **Trace colour** (since build 236; asked by Larry Averbeck W9FLA) — the
  2D trace's colour, its fill under it too: blue (the desktop's, the
  default), cyan, green, yellow, orange, white or magenta, a tap on a
  round colour button (the chosen one ringed). Hidden in 3D, where no trace is
  drawn; Big buttons' spectrum with the knob takes it too.
- **Background picture** (since build 275; Larry Averbeck W9FLA and Leon
  Singh 9Z4BM) — a picture of your own behind the 2D spectrum, on every
  panadapter: a world map, your station. **Choose…** opens the photo picker
  (iPhone, iPad, Android) or a file dialog (Windows, Linux); **Change…**
  takes another and **Remove** none. The picture fills the spectrum's part,
  cut at its edges where the shapes differ. **Picture dimmed** (0-90 %, 60 %
  at first) darkens it so that the trace and the texts stay readable: a dark
  picture needs little, a bright photo more. The app keeps a copy of its own,
  so the original may be moved or deleted; an exported App setup does not
  carry it. Hidden in 3D, where the 3D view covers that part.

  ![A picture of your own behind the spectrum](manual/background-picture.jpg)
- **FFT smooth** and **De-comb** (the desktop's, for the 2D trace only, so
  hidden in 3D; both *Off* by default) — **FFT smooth** evens the trace
  across frequency: each point becomes the average of its neighbours up
  to 1-16 pixels either side, taken in power so the noise floor stays
  where it is. **De-comb** is for a zoomed-in SSB voice, which the trace
  draws as a comb of the speaker's pitch harmonics 100-250 Hz apart: it
  draws the voice as one smooth outline over their peaks instead, for
  combs up to the width set (10-600 Hz; about 150-300 Hz for voices) and
  leaves the noise beside it as it was. A steep signal edge rounds over
  about half the width. Both shape only the drawing: the levels, the noise
  floor, tuning to a peak and the waterfall use the trace as it comes.
- **Waterfall** — *Auto* puts black at the noise floor; **Black level**
  moves it (50 = at the noise, higher shows more of it). **Colour gain**
  sets how many dB the colours span, so the same signal looks the same on
  any band and a strong carrier does not darken the rest. During and just
  after a transmission the levels hold.
- **FFT average**, **FFT frames/s** and **Waterfall speed** are the
  radio's own panadapter settings (as in SmartSDR): averaging smooths the
  trace on the radio, frames/s sets how often the trace updates, and the
  waterfall speed how fast lines scroll. Each is sent when the slider is
  released and kept by the radio. Every slider on the View tab has − and
  + at its ends (since build 245, asked by Larry Averbeck W9FLA), as on
  the TX, RX, CW and eSSB tabs: drag near the value, then a tap on − or +
  moves it one step. Since build 241 / Android beta 135
  frames/s is also how often the app draws: the waterfall's lines, the 3D
  surface's glide and the meters are drawn in the trace's frames and no
  longer in frames of their own (a phone drew 46 to 60 frames a second at
  the default 25), so a lower setting is a lighter app.
- **3D** — the surface takes a row with each waterfall line and glides
  between them. **3D smoothing**: *Off* draws the rows as live as the 2D
  trace, *Light* (default) blends a little with the previous row so the
  narrow dips (say, gaps in your own voice's spectrum) stay visible,
  *Desktop* smooths as the desktop does (no flicker from single spikes,
  a calm surface). Ridges
  are soft lines, the near rows widen over the side gaps where the radio's
  wider waterfall data reaches, and the slices' passbands and carriers are
  shaded into the surface in perspective. Its height is the spectrum's
  Range; **3D floor** sets how far under the noise its zero sits and
  **3D gain** how far down the colours reach. On an iPad, a Mac, a
  computer or an Android tablet the surface has the desktop's 768
  frequency columns, on a phone 512 to spare its graphics; where the 768
  run too slowly it goes to 512 first and stays in 3D (with several
  panadapters in view each has 512). In portrait the 3D keeps
  landscape's shape and the waterfall gets the rest of the height. It keeps
  its history while you are in 2D. If the app stopped while the 3D view was
  on, or the 3D view runs too slowly on the device, the app starts or goes
  on with the 2D waterfall and says so; turn 3D on again in View. Slow
  frames while the app is away from the front, or just after a profile
  load, do not count (thanks Mohammed A71AT).

**Panadapters.** On a phone the display shows one panadapter at a time:
the one of the active slice. Selecting a slice on another panadapter (its
button in the slice row) switches the display to it.

![Two panadapters' views on an iPad](manual/pans-several.jpg)

**Several panadapters at once** (since build 257, on an iPad, a Mac, a
Linux or Windows computer and a large Android tablet). Each open
panadapter gets a view of its own where the display has the room: two
over each other or side by side, three or four in a 2 × 2 grid. The view
in focus is the full one: zoom, **Band** and the bottom row
act on it. The others show their own spectrum and waterfall,
frequency scale, band plan, slices and RF GAIN. Since build 285 **3D** in
View puts every one of them in 3D (until 282 only the one alone in view
could be). Where the device cannot keep up, one view at a time goes back to
2D, only as many as needed and the one in focus last, and the app says so;
that is kept until you tap **3D** in View again. A tap on another view puts
it in focus (the slice last active there; a tap on a slice's flag, that
slice) and tunes nothing. **Controls › View › Pans** (with two or more
panadapters open) chooses **One** (only the view in focus, as on a phone),
**Over each other** or **Side by side**. A view is never made smaller than
about 150 pixels high and 320 wide: where two do not fit your way, the
other way is used, and where neither fits the display shows one view, as
before. A smaller screen, such as a foldable's inner screen, shows two at
most. In an own layout the views are blocks of their own: **Display 2**,
**Display 3** and **Display 4** under **+ Add**.

With more than one open, **Close N other pans** on the display closes the
others. If the transmit slice was on one of them, transmit moves to a
slice that stays (since build 257; before, no slice was left
transmitting until you chose one). A panadapter closes by itself when you
close the last slice on it (**Close slice**), so one you cannot see does
not hold one of the radio's panadapters.

## 6. Split

Tap **SPLIT** on the info panel. As on SmartSDR and AetherSDR, a second slice
is created on the same panadapter for transmit:

- 1 kHz above in CW and the data modes (DIGU, DIGL, RTTY: on 14.074 the
  transmit slice stays in the FT8 segment), 5 kHz above in voice, same mode;
- it is muted (you listen on the original slice) and takes transmit;
- it becomes the active slice, so you can tune the transmit frequency at
  once (drag its passband, or the step buttons).

Tap **SPLIT** again — or close either slice — to end split: the transmit
slice closes and transmit returns to the receive slice.

**Press and hold SPLIT** to choose the offset: **+1 kHz**, **+5 kHz** or
**+10 kHz** above the receive frequency, or **Other…** to type it (*1.34*
for "up 1.34", *-0.5* below; thanks Sebastian Schumann DG5CST). While
split is on, the same menu offers **Off**.

![Split offset list](manual/split.jpg)

**Split by XIT** (Controls → TX → Split *XIT*): no second slice, for a
radio whose slices other programs hold (as a Maestro user splits). **SPLIT**
then turns on the XIT of the slice you are on: it transmits 1 kHz up in CW
and the data modes, 5 kHz in voice, and keeps receiving where it is. Hold SPLIT for **+1**,
**+2** or **+5 kHz**, or **Other…** to type it (XIT reaches ±9.999 kHz).
The **XIT** row on the DSP tab shows the offset and moves it (a tap on
the value types it); SPLIT again (or XIT off there) ends it.
*Second slice* is the way above.

## 7. Transmitting: PTT, KEY and TUNE

- **PTT** — hold to transmit from the device's microphone; release to stop.
  The radio stays on the air 0.2 seconds more, so that your last word gets
  out whole (since build 278, thanks Ian Gilchrist VK1HF). Is its end still
  cut, as it can be on a phone far from the radio: **On the air after PTT is
  let go** on the TX tab, from 0 to 1 second (since build 285).
  PTT is for voice: with the TX slice in DIGU or DIGL it says so and does
  not key (the radio refuses voice there); switch to USB / LSB, or use the
  FTx tab for FT8 / FT4 and the FreeDV tab for RADE. When the radio refuses transmit, its own reason
  is shown.
  The microphone is open the whole time the app is connected and in front
  (the next point; before Android beta 123 only while transmitting, for
  the Mic meter, for VOX and for a Bluetooth headset on Android and Linux).
  The speaker goes
  quiet from the press until the release, so the band noise still playing
  as the radio keys does not reach a phone's microphone and go out at the
  start of the transmission (with **MON** on, the speaker comes back a
  moment after the radio keys, for the monitor). **Tap on / off** (Controls
  → TX → PTT) makes it a switch: tap to transmit, tap again to stop (TX ■
  while it is on). As a safety it stops by itself after 3 minutes, or after
  the radio's own **Transmit timeout** when you have set one (Setup ›
  Transmit, 10 to 600 seconds, 0 = off); the line under the choice tells
  which. With a limit of a minute or more a note comes half a minute before
  the end. The radio's timeout ends every transmission, not only this one,
  and is the same for every program that uses the radio. Space on a keyboard
  works the same way.
- **The microphone, open the whole time (since build 221 on an iPhone,
  iPad and Mac, since Android beta 123 on Android and Linux)** — once you
  have allowed the microphone, the app keeps it open the
  whole time it is connected, with this device's microphone as the radio's
  input, and in front. The Mic meter then moves in receive too, with the
  TX tab closed, so the level, the gate and the compressor can be set
  without transmitting, as with the other Flex programs. The radio
  transmits only at PTT (or by its VOX). iOS shows its orange microphone
  mark for as long. Since build 241 / Android beta 135 the microphone's
  audio goes to your radio only while the radio transmits, and the whole
  time with the radio's VOX on (VOX listens to it; some 50 MB an hour over
  mobile data); in receive it is measured on the device for a Mic meter
  that is shown and otherwise not even processed, which takes a good part
  of the app's load in receive away (until then it went to the radio all
  the time). The first of it leaves some 50 ms after the press, with what
  you say from the press on. In the background the
  microphone is closed (with VOX on it stays open, as before). The app does
  not ask for the microphone at the first connect because of this: it asks
  at the first PTT or when the TX tab is first opened, as before, and a
  microphone you refused stays shut. On Android it is the Bluetooth
  headset's microphone with *Auto* and a headset connected, else the
  device's own; Android shows its microphone indicator for as long, and the
  microphone is not held during a phone call. Opening the TX or eSSB tab no
  longer opens a microphone in the middle of listening, which some devices
  took badly.
- **PTT's place on a phone** (since build 215 / Android beta 120; asked by
  Antonio Ferrulli IZ7LDG, for a big phone held in the left hand) — Setup ›
  App › **PTT**: *Left*, *Wide*, *Right* or *Hidden* (hides the big red PTT
  button, below). *Right* is where PTT has always
  been. *Left* mirrors the bottom row: PTT at the left, then Macros and
  Controls, and the Controls panel's own row the same way, so PTT stays
  under the same thumb while the panel is open; with the phone on its
  side they start the step row instead of ending it. *Wide* gives PTT the
  whole width of the page upright, with Controls and Macros in a row of
  their own above it (the waterfall gives up that row's height); on its
  side (since build 216 / Android beta 121), where the page has one row
  for everything, PTT stands in the
  middle of that row with the other buttons at its two sides, and takes
  the room the row has, a third of it at least (the step buttons give
  way a little).
  Split CW paddles keep their sides whatever is chosen: dit left, dah
  right. The choice shows on a phone's page only; a tablet's page places
  PTT in its layouts.

  *Hidden* (since build 275, asked by Torsten Ernst) puts the button
  away, for listening and for those who key another way; the waterfall
  takes its room. A foot switch, a CW key, VOX, Space on a keyboard, a
  *PTT key* you have taught the app, MIDI, TUNE and the macros key the
  radio as before.
  While the radio transmits, a red **TX ■** stands at the end of the
  Controls button's row (on its side at the end of the page's row): a tap
  on it ends the transmission. The CW paddles, a choice of their own,
  stay on the page.

  ![PTT at the left, wide, at the right and hidden; under them the row of Wide with the phone on its side](manual/ptt-place.jpg)
- **Transmit lock** — Controls → TX → Lock *Transmit lock* (off by
  default), for a finger that touches PTT or the paddles by mistake. With
  it on, nothing transmits in standby: PTT says **SB** (*hold to unlock*),
  TUNE and CQ say *· SB*, and a tap there, the paddles, a CW memory, a
  voice macro or a tapped FT8 decode only show how to unlock. Hold PTT, KEY
  (or Space), TUNE or CQ for a second to unlock it: PTT turns red with **OA**
  and the time left, five minutes after the last transmission, and the
  next press transmits. **Standby** beside the line in the TX tab locks it
  again at once.
- **KEY** — in CW modes the same button is a straight key, or **paddles**
  (Setup › Phone/CW → Key: *Paddles*; the CW tab's **Keying…** opens it):
  dit and dah side by side in its
  place, each its own touch, so holding both gives iambic squeeze. On a
  phone they sit at the two edges, one for each thumb: dit at the left,
  Controls between, dah at the right (in landscape the step buttons are
  between). The app
  times the elements itself, sends them to the radio and plays the
  sidetone in step. **Iambic** **A** or **B** (B adds one more element
  after a squeeze) and **Swap paddles** (dah on the left) are the radio's
  settings, in [Radio Setup](#9-radio-setup) → Phone/CW under *CW keyer*.
  **Paddles on a keyboard** (Setup › Phone/CW, this device's part) picks which two keys of a hardware
  keyboard are the paddles, the left one dit and the right one dah:
  left and right **Ctrl** (the default; what USB paddle adapters such as
  Vail and VBand send), left and right **Alt ⌥** (Option; for keyboards with no right
  Ctrl, such as Apple's Magic Keyboard), **[ ]** (on English layouts,
  where [ and ] are keys of their own; on Finnish or German layouts they
  need AltGr or Option, so pick Ctrl or Alt there), or **Off**.

  ![CW paddles in PTT's place](manual/cw-paddles.jpg)

  For a straight key, the sidetone
  plays on this device as you key (at the radio's CW pitch and the CW
  tab's Sidetone level, when its Sidetone is on), without the round trip
  to the radio.
- **TUNE** (on the info panel's second row, since build 228 / Android beta
  128) sends a carrier at the tune power; while it is on, the button is red
  (*TUNE ●*), the big button reads TUNE, and pressing either stops the
  carrier. **ATU** beside it starts the radio's tuner (**ATU ✓** on green once tuned)
  and **MEM** turns its memories on and off. The radio keeps its ATU
  memories per antenna port and frequency, so with several antennas behind
  one port (a switch) leave MEM off and press ATU after a band change.
  A radio without an ATU of its own (a FLEX-6300 without the ATU board,
  an external tuner in its place) shows TUNE only, as SmartSDR greys ATU
  and MEM there: the radio says so itself (since build 239; MEM restarted
  such a radio, thanks Seb Gravit VA2UAS).
- **Macros** — the button beside Controls in a phone's PTT row (beside
  PTT on a tablet, before the controls button at the end of a phone's
  landscape row) opens the macros of the mode you are in over the
  display, so reaching them takes no scrolling past the tabs' sliders: in
  CW the memories M1-M12, with the call being worked (`{HIS}`) and the
  calls heard; in RTTY and PSK the Digi tab's macros; in the voice modes
  the voice keyer F1-F12 (the slot sending is lit; an empty one says to
  press and hold it to record). A tap sends, **Stop** stops; **press and
  hold** edits right there (since build 204: the CW memory's or Digi
  macro's editor, or the voice slot's Record, Listen, Rename and Clear,
  the same as on the CW, Digi and TX tabs; before, a hold in the panel
  sent the macro as a tap did, thanks Rob Metallo VA3MET). PTT, the paddles and the display stay
  in use while it is open; ✕ or the button again closes it, and so does
  opening the controls. It is the same set F1-F12 send on a keyboard, and
  it never takes the keyboard. With the CW decoder on (or RTTY / PSK
  received) its latest two lines show at the top of the panel, since the
  panel covers the strip at the top of the waterfall.

  **The CW speed** (since build 237, thanks Tyler K0OTC): in CW the
  panel's title row has the speed with **−** and **+**, a WPM a tap (held,
  they repeat), so a memory never goes out at a speed you did not see; on
  a phone the title shortens to *CW*. It is the same speed as Controls ›
  CW › Speed.

  **Repeat** (voice keyer and CW memories; thanks Robin Bishop; since
  build 258 also the RTTY, PSK31 and PSK63 macros, thanks Ian Gilchrist
  VK1HF): with the
  switch on, the slot you tap next is sent again after each send, the gap
  set with − / + (2-60 s, 5 s at first, remembered; for a CW memory or a
  text macro timed
  from the moment the radio stops transmitting, after its break-in delay,
  since build 227, thanks Ian Gilchrist VK1HF), until PTT, KEY or the
  paddles, **Stop**, any key on a keyboard, typed CW text or another slot
  (which then repeats instead). While it repeats the panel's title says
  which and when (*F2 again in 4 s*), the slot has an amber frame, and the
  **Macros** button reads *↻ F2* in amber, also with the panel closed, so
  a repeat never runs unseen. The switch is off at every start and goes
  off when the radio disconnects; a mode change ends the repeat.

  ![The Macros panel in CW](manual/macros.jpg)

The button is always on top. On a phone an open controls panel carries its
own copy at the bottom, beside **Close** (which closes the panel) and **▲**
(full screen), and so does a tablet's panel from the bottom; on a
tablet on its side the panel stops above the page's PTT, so nothing ever covers it
(while FT8 / FT4 hides PTT it runs to the bottom),
and PTT works while the panel is open (since build 212 / Android beta 118: until
then a press on it only closed the panel; every other tap outside the panel
still closes it and does nothing more). In an own layout this holds where the
panel does not lie over the PTT block.
When transmit is not possible (no TX slice, a refusal), the reason shows
above PTT and under the controls; with the radio's own microphone input in
use the same line says so, as PTT then keys the radio and sends nothing
from this device. While you transmit, the meters show their transmit
choices (Power and SWR, for example: tap a meter to choose).

Safety: transmit goes through AetherSDR's TX controller. The transmitter
unkeys on release, on disconnect, when the app leaves the screen (but the
amplifier's tune carrier, [Amp](#8-controls) › Tune, for 20 s at most),
when the layout changes and when the microphone input leaves the device. If the radio
refuses to transmit, its reason pops up (for example *No transmit slice is
assigned* or *The selected TX antenna cannot transmit on this frequency*).

## 8. Controls

### What does this do

Since build 279 every button, setting and sign tells what it does, in a
sentence or two, without the manual.

- **With a mouse** (Mac (Apple silicon), Windows and Linux, and an iPad or an
  Android tablet with a mouse): let the pointer rest on it for a moment. A
  small box tells what it does, and goes away when the pointer moves on or you
  press. **Setup › App → Explain what the mouse rests on** turns the boxes off.
- **With a finger** (iPhone, iPad, Android, and a touch screen on Windows and
  Linux): tap **?** in the top row of the main view (since build 281; on the
  narrowest phones **⋯ → What does this do?**), on the start page, in Controls (the
  last of the tab buttons) or at the top of Setup. While it is on, a tap
  tells what a button does and does not press it: a tap on TUNE or PTT does not
  transmit. What only opens another view still works (since build 281): the tabs of
  Controls and Setup, the **⋯** menu, **Controls**, **Setup** and **Close**, so you can
  ask about anything in the app. A drag scrolls the page as usual. **Done** in the bar at the top
  or a second tap on **?** gives the buttons back (on a keyboard also Esc), and
  so does the start of a transmission.

The explanations are in the app, so they are there without a network too. What
they do not tell, [the support page](https://oksasdr.oksa.fi/support) or this
manual does.

![What does this do](manual/what-does-this-do.jpg)

### The panel

**Controls** (top row) opens the controls; on an iPad, *Pin Controls* keeps
them in the page (at the right in landscape and upright on a 13" iPad or a
Mac window, under the display upright on a narrower iPad),
with toggle buttons to show several sections at once; *Hide controls* puts
them back into the panel. On a tablet in landscape **×** beside *Pin
Controls* closes the panel (upright, *Close* is at its foot; a tap outside
it closes it too; thanks Larry Averbeck W9FLA). Where the window has no
room to pin them (a foldable's inner screen, Split View), the **×** sits
at the end of the first row of buttons and the panel is a little wider,
so no row is spent on it. A transmission goes on when the controls open
over the page (since build 285, an idea of Michel Rougié F5GNM), for setting
*Mic level* while you talk: a PTT to end it is at the panel's foot or beside
it. The buttons are all one size, in rows of seven
(7 + 6; one row on a wide panel, 5 + 5 + 3 in an iPad's pinned side
column): **DSP**, **Audio**, **TX**, **eSSB** (this device's microphone
processing), **CW**, **View**, **Spots** (since build 204), **Prof**
(profiles), **Mem** (memory), **Log**, **FTx** (FT8 / FT4), **FreeDV**
(RADE digital voice and FreeDV Reporter) and **Digi** (RTTY, PSK31,
PSK63, Olivia and SSTV).

**Detach**, beside *Pin Controls* (since build 275, Larry Averbeck W9FLA's
idea), lifts the controls off the edge: they become a panel over the
display. Drag it by its top bar to any place and size it from its lower
right corner. The display, the band buttons and PTT around it keep working
while it is open, which they do not beside the panel. Its place and size
are kept, one for each orientation, and it is there again the next time
the app starts. **×** or *Hide controls* closes it and *Controls* opens it
again where it was; **Dock** puts the controls back into the panel. In
Classic it never covers the PTT row. It is there wherever *Pin Controls*
is: on an iPad, a Mac (Apple silicon), an Android tablet, Windows and
Linux; a phone, a foldable's inner screen and a narrow window have no room
for it and keep the panel.

On Windows and Linux the panel's **Window** button puts the controls into a
window of their own, beside the main one or on another screen; its place and
size are kept too, and the keyboard (Space for PTT, the arrows, the F-keys)
works in it as in the main window. **Dock** in that window puts them back.
On a Mac (Apple silicon) OksaSDR is the iPad app, which has one window: the
panel floats over the display there.

![The controls detached: a panel over the display](manual/controls-detached.jpg)

With an amplifier set up ([Radio Setup › Amp](#9-radio-setup)),
or a 4O3A Power Genius XL or Tuner Genius XL connected to the radio, an
**Amp** tab joins them.

![A 13" iPad upright with the controls pinned beside the display](manual/ipad-portrait.jpg)

| DSP | Audio | TX | eSSB |
|---|---|---|---|
| ![DSP](manual/tab-dsp.jpg) | ![Audio](manual/tab-audio.jpg) | ![TX](manual/tab-tx.jpg) | ![eSSB](manual/tab-essb.jpg) |

- **DSP** — RIT and XIT (on/off; − and + step 10 Hz and run while held,
  faster the longer: 10, then 50, then 100 Hz; tap the value to type it in
  kHz, e.g. *1.34* or *-0.5* (a whole number of 10 or more is Hz), or pick
  −1 / +1 / +2 / +3 / +5 kHz, and *Reset* sets 0; a value set turns it on;
  thanks Sebastian Schumann DG5CST; not in FM), squelch (where the radio has it: not in CW, the digital modes, RTTY or DFM, whose data an audio squelch would cut; − / + and the level beside the slider), and **TNF** (the radio's notch filters on/off, kept when off; *+ TNF*
  opens a new notch in the middle of the passband to set and *Add*; see
  [Panadapter and waterfall](#5-panadapter-and-waterfall)).
- **Audio** — **Live translation** first (since 1.1 (285)): *Off* and the
  languages on this device; the one you tap is written as English text over
  the waterfall while the station speaks. **Choose a language…** opens its
  settings and the languages to download; all of it in [Live
  translation](#live-translation). **Receive audio**: *Auto* uses Opus (compressed, made for
  the internet) over SmartLink, through a VPN or when the radio is on
  another network than this device (a router's VPN to a remote station
  among them), and uncompressed audio only on the radio's own network; *Opus* or *Uncompressed* fix
  it. It shows what the current connection uses; a change applies from the
  next connection. **Audio buffer**: *Low latency* (100 ms), *Normal*
  (200 ms, the default) or *Smooth* (400 ms) — a longer buffer evens out an
  unsteady Wi-Fi or mobile link for a little more delay. **Sound from**:
  *This device* (the default) or *The radio*, which plays receive audio on
  the radio's own speaker, headphones and line out instead, e.g. with a
  headset on the radio; switched at once, without reconnecting, and
  remembered. **Microphone**, just under it, says where you talk:
  *This device* or *The radio* (a headset or microphone on the radio); it
  follows Sound from when you switch that, so a headset on the radio is one
  choice, and it can also be chosen on its own (here or on the TX tab). The
  radio's mic input is shared by every station on the radio, so it changes
  only when you choose. At the connect the app sets it to PC for this
  device's microphone; since build 226 the input the radio had (MIC, for
  example) goes back at your **Disconnect** and when the app closes, also
  after the phone ended the app in the background, so the radio's own
  microphone works again after the app; one you chose meanwhile stays
  (thanks Tommy Pierson W6TPR). With *The radio* the app's PTT (the button, Space
  or a Bluetooth PTT button) keys the radio and the radio's own microphone
  is heard, as with the radio's PTT or VOX; the line by PTT says so (thanks
  Christoph Steinert DM5HF). FT8 / FT4, RADE and the text modes send this
  device's audio and need *This device*; a voice macro takes it for its
  own time and gives the radio's back after it. **Audio output**
  (with the sound on this device):
  *Auto* (the default) plays through a Bluetooth headset, with its
  microphone, when one is connected, else through the device's speaker
  and microphone; *Speaker* keeps receive audio and the microphone on the
  device even with Bluetooth on (e.g. a car or a watch that takes the
  sound); *Bluetooth media* plays through a Bluetooth device's music link,
  which sounds better than a headset's call link, and the device's own
  microphone transmits (without a Bluetooth device, the speaker plays). On
  Android it opens the headset's music device itself since beta 123 (before,
  on some phones, the choice stayed on the phone's speaker or was silent);
  while the headset is off, or its *Media audio* is off in Android's
  Bluetooth settings, the phone's speaker plays, and the headset takes over
  again by itself when it is back. A headset's call link (*Auto* with a
  Bluetooth headset) shares the device's 2.4 GHz radio with its Wi-Fi and
  can starve it on some Android tablets and phones: the radio's packets go
  missing and the link is lost within seconds. Use 5 GHz Wi-Fi there (on
  2.4 GHz, *Bluetooth media*). Since build 255, when the link is lost
  twice in a row within a minute of connecting with the call link up, the
  app turns **Audio output** to *Bluetooth media* itself and says so
  (thanks Larry Averbeck W9FLA). The
  choice applies at once and is remembered. Since build 258 (asked by Ian
  Gilchrist VK1HF) each choice shows what it uses in its button (a
  speaker and the device's microphone, headphones and the device's
  microphone, and for *Auto* a headset with its microphone while one is
  connected), and a line under them says where receive plays and what
  transmits now, e.g. *Receive ▸ AirPods Pro · Transmit ◂ AirPods Pro
  microphone*, *Receive ▸ this phone's speaker (AirPods Pro not used)* with
  *Speaker*, or *Transmit ◂ the radio's microphone* with **Microphone** ›
  *The radio*. A tap on the line, or a hold on any of the three, opens
  *Where the sound goes*: the path of receive and of transmit and the
  choices explained. On Linux and Windows the three choices are not shown
  (the computer's speaker and microphone are chosen in Radio Setup ›
  Audio): the line names those devices. Low latency is for a
  wired or very steady link only; on ordinary Wi-Fi it stutters. If Normal
  stutters, try Smooth. Every 10 s with stutter the log gets an
  "audio underrun" line (count, buffer, longest packet gap, buffer mode),
  and once a minute a "performance" line (CPU, frames drawn, memory). When the app
  stops answering for a second or more, a "GUI thread stalled" line says
  for how long and what was going on (transmit, the last touch, the last
  frame); if Android closed the app during it, the next start logs it as
  "previous run". Below, the radio's
  8-band receive and transmit equalizer
  (volume is on the info panel's speaker).
- **TX** — what acts in the radio carries the Chain… view's amber: the tab
  says **IN THE RADIO** at its Tune power row, and each slider that sets
  the radio has a small amber triangle in its bottom right corner (Tune and
  RF power, PROC, VOX, Delay, DEXP, MON, the TX filter, and Mic level with
  the radio's microphone); this device's own controls have none (since
  build 260, asked by Ian Gilchrist VK1HF). In FM modes first **FM repeater**: **Offset** *Simplex*, *−*
  (transmit below) or *+* (above), the **Shift** (0.6, 1.6, 5.0 or 7.6 MHz,
  or type any) and **Tone**: *CTCSS* on transmit with its tone. The radio
  transmits on the shifted frequency and sends the tone; receive stays on
  the frequency shown. Then the ATU's state and the tune power (TUNE, ATU
  and MEM themselves are on the info panel since build 228), **ATU
  pre-tune** (below), RF power, **Digital max** (the
  highest RF power in the digital modes: below), speech processor (PROC
  NOR/DX/DX+), **VOX** (on/off, level and delay) in voice modes with either
  microphone, and **DEXP** (the downward expander, on/off and level) with the
  radio's own microphone input only, as it does nothing with this device's
  microphone, the AM **carrier** level in
  AM/SAM/DSB, monitor (MON) with **Chain…** at its row's end (the TX audio
  chain, below), **Microphone** (*This device* / *The radio*,
  the same choice as under Audio, above Mic level), **Mic level** (this
  device's gain, or the radio's mic level with its own microphone), **DAX**
  (on: the radio sends the audio of a digital-mode program on a computer
  instead of the microphone; left on after FT8, the microphone goes
  nowhere), **PTT**
  (*Hold to talk* or *Tap on / off*), **PTT key…** (names the learned key and opens Setup › Transmit, see
  [the PTT key](#11-keyboard-and-apple-pencil)), **Split** (*Second slice* or
  *XIT*, [6](#6-split)), **TX slice** (*Stays*, the default as in
  SmartSDR: the transmitter stays on its slice until you move it; or
  *Follows selection*: selecting a slice by its button, its marker on the
  waterfall or a MIDI *Select slice* moves the transmitter there too, and
  turning it on moves it to the slice selected now; it never moves while
  transmitting, away from a second-slice split or while one slice follows
  another; since build 259, asked by Juan Carlos EA5WA) and the
  transmit filter (low and high cut). On a FLEX-8000 or Aurora, **APD** *Off* / *On*: adaptive
  pre-distortion, where the radio measures its own transmission and
  pre-distorts it so the amplifier's IMD falls; the line under it says
  whether it is correcting (*active*) or learns from the next transmission
  (*ready*). Its sampler ports are in Radio Setup › Transmit. **Mic level** with this device's
  microphone is the app's own gain, −20 to +30 dB: the radio has no gain
  stage for its PC input, so its mic level does nothing to this
  microphone. Choose Mic for the left meter and set it so speech peaks
  near −10 dB: while the TX tab is open the microphone is open and the
  meter moves in receive too (nothing is transmitted before PTT; with VOX
  on, VOX holds the microphone instead; since build 221 / Android beta
  123 the microphone is open the whole time, so the meter moves with the
  tab closed too). Phone microphones often need +10
  to +20 dB; a limiter at
  −1 dBFS keeps the loudest peaks from clipping. With a microphone on the
  radio it is the radio's mic level (0–100), as SmartSDR's MIC.
  **VOX with this device's microphone**: VOX is the radio's own, keying on
  what reaches its mic input. With this device's microphone, while **VOX**
  is on the app keeps the microphone open and sends it to the radio, which
  keys when you speak above the **VOX** level and goes back to receive after
  the **Delay** (as SmartSDR with a computer's headset). Use a headset or
  earphones with a microphone: the speaker's receive audio would key it
  too; the line under **Delay** says so while VOX holds the microphone. In
  standby (**SB**, the transmit lock) the microphone stays closed, so VOX
  cannot key until transmit is unlocked. The voice button's listening and the
  voice keyer's recording send nothing to the radio, so they do not key it;
  in CW the microphone closes. iOS shows its microphone indicator while it
  is open. (Christoph DM5HF asked for it.)
  - **Voice keyer** (voice modes) — twelve voice macros F1–F12. Tap one to
    transmit it, tap again to stop; press and hold to record (from this
    device's microphone; recording does not transmit), rename or clear (a
    named slot shows its name in up to two lines, such as *CQ 80*, with
    F1–F12 small in its corner; since build 255). On a
    radio that reports SmartSDR+'s voice keyer these are the radio's own
    DVK slots (up to 10 s, shared with other programs); otherwise (no
    SmartSDR+, or a radio that does not say) the app keeps them on this
    device (up to 30 s) and plays them into the transmit audio as if
    spoken. While one records, **Record** reads **Stop** with the seconds
    left, and receive is silent so the speaker stays out of the recording. They ride on this device's microphone audio: when the
    microphone gives none (a call has it, or the system has stopped it), the
    macro ends after three seconds, PTT is let go and a notice says so,
    rather than leaving the radio keyed with nothing to send.
    In RADE the app's own recordings go out as RADE like your voice;
    the radio's DVK slots do not play there (the radio sends them as analog
    audio; thanks Christoph Steinert DM5HF). Either way **Listen** plays a recording to you without
    transmitting, so you can check it before naming it. Features that need
    SmartSDR+ appear only when the radio reports the subscription.
    With **Microphone** › *The radio* (a headset on the radio, VOX) the
    voice macros still go out (since build 204; Christoph Steinert DM5HF,
    POTA with a Heil headset): the radio's voice keyer as it is, and the
    app's own recordings with the radio's mic input switched to this
    device's for the macro and back to the radio's right after it, however
    it ends (its end, Stop, the controls opened). With **Repeat** this
    happens for each send, so your headset and VOX answer in the gaps
    (*CQ POTA* again and again, the answer by voice). Not while the radio
    transmits by its own PTT or VOX.

  **Digital max** (thanks Sloan Davis, whose Aurora gave 140 W on FT8 with
  the power left at his SSB setting): − and + set the highest RF power for
  the digital modes in steps of 5, in the RF power's own unit (W, or % on an
  Aurora); *Off* by default. When the TX slice goes to DIGU, DIGL or RTTY
  (FT8 / FT4, PSK, RTTY and RADE, which runs in DIGU / DIGL) with the power
  above it, the power comes down to it (*RF power 100 → 40 W for the
  digital mode.*), and goes back to what it was when the slice leaves those
  modes (*RF power back to 100 W.*), unless you changed it meanwhile. A
  power raised above the limit in a digital mode comes back down. The
  power also comes back after the app was closed or the connection was lost
  in a digital mode (since build 274; found by Ed K5YZW): the app remembers
  the earlier power for that radio, and the next time the slice leaves the
  digital modes it is set again, unless the power was changed meanwhile.
  The limit is this app's: another program transmitting on the radio does
  not see it.
- **ATU pre-tune** (on the TX tab under the tune power, with a radio that
  has an ATU; since build 236, upstream's *Pre-tune ATU Bands*; the user's
  idea): fills the tuner's memories for whole bands, so later it has the
  match at once when you change band or move on it. Choose the bands (the
  one you are on is chosen; each button shows its points, from the band
  plan in IARU R1 segments: 9 kHz on 160-60 m, 25 kHz on 40 and 30 m, 51
  kHz on 20 and 17 m, 75 kHz on 15-10 m, 101 kHz on 6 m) and how:
  **Ask at each point** (the default: at each point the slice waits on
  the frequency; look that it is clear, then **Tune**) or **Automatic**
  (all points one after the other). **Start** tunes the transmit slice to
  each point and starts the ATU's cycle, which transmits briefly at the
  tune power (the TX tab's, per band on the radio), and waits for its
  result (30 s at most). The line shows the band, the point and its
  frequency and the last point's result; **Skip** passes a point, **Stop**
  (and PTT) ends the run, and the frequency goes back to where it was;
  the end says how many matched. MEM must be on (the run says so
  otherwise), transmit unlocked, and with Automatic over 20 W the
  line warns. About 15 s a point: 20 m's 7 points about two minutes.
- **SWR sweep** (beside ATU pre-tune; since the Christmas build, thanks
  Pentti Pärnänen OH6PP): the SWR across the band the transmit slice is
  on, drawn in a dark strip at the waterfall's foot, over its oldest rows
  (on a phone above the zoom and + Slice buttons, and
  over the spectrum where the panadapter is too low for the strip, as a
  phone on its side), while the display zooms to the band. **Sweep** steps a
  1 W TUNE carrier over 15 points of the band plan's part of the band,
  first the antenna alone (the ATU bypassed and its memories off for this
  pass, as the radio would otherwise bring its match back at once; the
  yellow curve), then, with MEM on, the ATU's cycle at each point, at the
  **Tune power** set above, not at 1 W (the green curve, the SWR each
  match ends on; where the antenna needs no
  match the ATU stays bypassed, and the point shows the antenna's own
  SWR). The antenna's best point is
  marked; the scale reaches up to SWR 5 (in the strip only the lines
  SWR 2 and its top are drawn). The line under the buttons says
  the result (*Antenna: 1.66 at 14.325, under 2.0 from 14.282 to 14.325;
  with the ATU: 1.00 at most*) and when; where the antenna's lowest point
  is the band's first or last step and the curve still falls toward it, it
  adds that the resonance is outside the band, with an estimate when the
  points allow one (*lowest at the band's top edge: the resonance is above
  the band, about 14.36 MHz*, since build 267; an idea of Vesa Laulumaa
  OH6HPS), and the display marks it beside the best point (*▶ ≈14.36*);
  the sweep itself transmits only inside the band; the tune power, the frequency,
  the ATU's memories and its state go back as they were. The strip goes
  while another band is in view, and comes back with the measured one.
  **Stop** (and PTT) ends it, **Clear** takes the curves off the display, **Save CSV**
  shares the points (MHz, the antenna's SWR, with the ATU, and how the
  ATU ended: *tuned*, *bypass* where the antenna needed no match, or
  *failed* where it found none and stayed bypassed (that point then has
  the antenna's own SWR); since build 267; on a Mac, Save CSV opens the
  save panel at once). A point the ATU cannot match
  shows no "tune failed" notice during the sweep. It refuses
  with an amplifier in Operate or the transmit lock on; check the band is
  clear. Each point goes to the log too, and each band's last sweep is
  kept. About 2 s a point for the antenna, a few more with the ATU.
- **eSSB** — this device's microphone processing (the heading starts with
  the Chain… view's blue **THIS DEVICE**, since build 261): AetherSDR's client-side
  transmit chain (the desktop's Aetherial TX chain), run on the phone or
  tablet before the audio is sent, in voice modes with this device's
  microphone: **Gate** (mutes the background between words below the
  threshold), **EQ** (low cut 100–300 Hz, bass and presence ±12 dB) and
  **Comp** (threshold, ratio 2:1–8:1 and makeup; while you transmit, how
  much it is taking off shows beside the ratio), and the desktop's other
  stages, each off until turned on: **De-ess** (softens the S sounds:
  threshold and the band, 4–7 kHz), **Tube** (warm saturation: drive,
  model A / B / C and the mix), **EVO** (the exciter: *Air* adds high
  harmonics, *Bass* the low end; *Even* / *Odd* harmonics), **Delay** (a
  quiet copy of your voice a moment behind it, for a fuller voice whose
  words stay clear: how far behind, 0–80 ms, its *Level*, *Effect* **2**
  one copy or **1** four, each quieter, and a *Filter* that softens only
  the copy; since build 279, made by Ian Gilchrist VK1HF) and **Reverb**
  (mix and decay). **Order** shows the order the microphone goes through
  them; **Change** moves each stage up or down (a stage that is off is
  passed by). Each stage sits in a box of its own with its settings, its
  button on the first row; while a stage is off its settings are dimmed
  but can still be set, ready for when it is turned on (since build 253 /
  Android and Linux beta 144, asked by Ian Gilchrist VK1HF). **Hold** a
  stage's button for what the stage does, a starting point for a voice
  and **Default** (all the stage's settings back to a new installation's
  values); hold a setting's name (*Bass*, *Ratio*, *Band* ...) for that
  setting alone. **Default** is greyed while the defaults are in use
  (since build 253 / Android and Linux beta 144, Ian's request). In short:
  *Gate* −40 dB, raised until the noise between words goes; *EQ* low cut
  100–150 Hz, Presence +2 to +4 dB; *Comp* −18 dB and 3:1, Makeup until
  the level matches with Comp off; *De-ess* −30 dB at 6k; *Tube* a few dB
  of Drive at most; *EVO* 3–6 dB of Air, Bass low on HF; *Delay* Effect 2,
  25 ms, Level 25 %; *Reverb* small or off on the air. The radio's own audio
  settings stay where they are: its 8-band transmit EQ in Audio, PROC and
  the TX filter in TX. When two of a kind would run in a row (since build
  251 / Android and Linux beta 143, asked by Ian Gilchrist VK1HF), the tab's heading says so in
  orange instead: *Double compression: the radio's PROC is on too* with
  **PROC off** and **Comp off**, and *Double EQ: the radio's TX
  EQ is on too* with **TX EQ off** and **EQ off** when this tab's EQ is on
  and the radio's 8-band transmit EQ (Audio, its TX side) is on and not flat
  (since build 259, Ian Gilchrist VK1HF). With more than one pair the heading
  names them both and shows the buttons of one pair at a time: the
  compressors first, then the EQs. The Gate and the radio's DEXP are no
  pair (since build 261, measured on the radio): DEXP acts on the radio's
  own microphone inputs only, never on this device's audio, which eSSB
  always uses. A button turns that side
  off; nothing changes by itself. The radio's monitor (MON) is taken before
  its transmit EQ: what MON plays has this tab's processing in it, not the
  radio's EQ; a second receiver hears the radio's EQ on the air.
  **Chain…** at the end of the *Order* row (and at the end of MON's row on
  the TX tab) opens the **TX audio chain** (since build 259, made by Ian
  Gilchrist VK1HF): the whole way from the microphone to the air in one
  view, this device's stages in their order on a blue rail and the radio's
  on an amber one, each a filled dot while on and a hollow one while off,
  with its settings; MON leaves the radio's rail where it is taken (before
  the TX EQ); two stages doing one job carry ×2 on both (Comp and PROC, EQ
  and the TX EQ, the two low cuts). With this device's microphone the
  radio's DEXP reads "not with this device's microphone" (since build 261).
  Since build 260 (Ian Gilchrist VK1HF's second version) a stage you can
  turn on and off is a tick box: a tap on its row turns it on or off (eSSB's
  stages, and the radio's VOX, DEXP with its own microphone, TX EQ and
  PROC); the fixed stages keep their dots. ☰ at an eSSB stage's right drags
  it up or down to another place in the order (the *Order* row's Change…
  does the same). In two columns a green dashed path runs from *To the
  radio* over to the radio's box. Otherwise nothing
  changes there. Side by side on a tablet and a phone on its side, one
  under the other on a phone upright. While the tab is open the microphone is open, so the
  Mic meter moves as you set the gate and compressor (nothing is sent
  before PTT). In CW the tab says it is not used. When the radio takes
  its transmit audio from its own input (a microphone on the radio), the
  tab says so and offers **Use this device's microphone** (since build 259,
  Joe N9VX). The chain needs this device's microphone, but the
  **Recordings** work with the radio's own microphone too (since build
  259, asked by Joe N9VX): **● Rec** sets the RF power to 0 W, keys the
  radio and starts its quick record on the TX slice while you speak; tap
  it again (or after 30 s) and the radio unkeys, the RF power comes back
  as it was, and the radio plays its recording back while the app saves
  it in the slot (the TX slice heard, the others quiet meanwhile). The
  button before Rec shows the power Rec keys at: **0 W** at first, a tap
  for the RF power set (e.g. **100 W**, into a dummy load; the power is
  then left as it is), a tap again for 0 W (since the Christmas build;
  thanks Joe N9VX). It replaces the radio's own one quick recording.
  **Saved recordings** (since the Christmas build; thanks Joe N9VX): a
  press and hold on A to D, then **Save to Saved recordings**, keeps that
  recording on this device under its name, apart from the four slots;
  **Saved N** at the end of the As recorded / Current settings row lists
  them with the date and length: ▶ plays one as recorded (■ stops it),
  **Send** shares it as a WAV file (16-bit, 24 kHz mono), ✕ deletes it. Rec refuses with an
  amplifier in Operate, transmit lock on, VOX on, the TX slice in a data
  or CW mode, or the radio's audio off on this device. A radio whose
  quick record holds its receiver while it transmits plays back silence;
  that take is not saved and the reason is said (measured on a FLEX-6000;
  Joe's FLEX-8400 records its transmission, after its EQ). Check the result with MON or a second receiver at low power
  first.

  **Recordings** (at the top of the tab, since build 258; asked by Joe
  Word): hear what the chain sends without transmitting, and compare
  microphones and settings side by side. **● Rec** records the chain's
  output, the audio on its way to the radio, into the slot with the red
  dot, up to 30 s (the button counts the seconds left; tap it again to
  stop). The four slots **A**–**D** show their length (or a name you gave
  them), *empty* when there is none; tap an empty slot to record into it
  next. Tap a recorded slot to play it on this device (receive is silent
  meanwhile; ▶ marks the one playing); tap another while one plays and it
  goes on from the same point, so A and B can be compared word for word;
  tap the playing one to stop. **As recorded** plays the recording as it
  was made; **Current settings** plays the same speech through the chain
  as it is set now, so a change can be heard on exactly the same words
  without recording again. **Hold** a slot to **Rename** it, **Use these
  settings** (the chain back as it was for that recording) or **Clear**
  it. The recordings stay on this device. Nothing is transmitted: PTT
  stops a playback. Recording and Current settings need this device's
  microphone as the radio's microphone (TX › Mic) and VOX off. What the
  radio does after it (its own EQ, PROC, the TX filter) is not in the
  recording.

| CW | View | Prof | Mem |
|---|---|---|---|
| ![CW](manual/tab-cw.jpg) | ![View](manual/tab-view.jpg) | ![Profiles](manual/tab-profiles.jpg) | ![Memory](manual/tab-memory.jpg) |

- **CW**
  - **Callsign** — the callsign `{CALL}` sends, the radio's own. Set or
    change it in [Radio Setup](#9-radio-setup) → Radio.
  - **Call** — the station you are working: the calls the decoder heard
    (after *DE*, or twice) as buttons; a tap picks one, ✕ clears it. It is
    the same call as the Log tab's Call field (typed or picked there shows
    here too), and memories send it for `{HIS}`.
  - **Memories M1–M12** — tap to send (through the radio's CWX keyer at the
    set speed), press and hold to edit, or F1–F12 on a keyboard. `{CALL}`
    becomes your callsign and `{HIS}` the call being worked (e.g.
    `{HIS} 5NN TU`). They are the app's own; the radio's stored CWX
    macros are left alone. Since build 255 (asked by Ian Gilchrist VK1HF)
    each button shows its text in up to two lines with M1-M12 small in its
    corner; an empty memory shows its number alone.
    **Contest serial numbers** (since build 242 / Android beta 136, asked
    by Sebastian Schumann DG5CST): `{NR}` sends the serial number,
    three digits at least (*5NN {NR}* sends *5NN 017*). The memory editor
    (press and hold a memory) has **Serial numbers** *Off* / *On* and
    **Next** with − / + and **Reset to 1**; the memory's button shows the
    number in place of `{NR}`. While *On*, each CW, RTTY or PSK contact you
    log gets the number as its sent serial (ADIF STX) and the next one goes
    up by one; *Off* (the default) sends nothing for `{NR}` and logs no
    serial. The RTTY and PSK macros share the same counter. What they send, and CW text below, plays as
    sidetone on this device too.
  - **CW text** — type and *Send*; with **Live** on, each letter goes as you
    type it (Return sends a space). *Stop*, or Esc, clears what is still
    queued. Since build 255 (asked by Ian Gilchrist VK1HF, as fldigi does)
    the letters change colour as the radio keys them: waiting in blue,
    keyed in red; after *Send* the text stays in the field until the radio
    is done, and what you type meanwhile goes on after it with the next
    *Send*. The two colours are your own in Setup › Phone/CW › **CW text
    colours** (*Waiting*, *Sent*, *Default* in the palette).
  - **Keying…** — names the key (*Keying: paddles…* or *straight key…*)
    and opens Setup › Phone/CW, where this device's **Key** (*Straight key*
    or *Paddles*) and **Paddles on a keyboard** are, above the radio's
    Iambic A / B and Swap paddles (see [KEY](#7-transmitting-ptt-key-and-tune);
    in the CW tab until build 200).
  - **Farnsworth** (since build 226; thanks Ian Gilchrist VK1HF and CQ QRS),
    under Speed: an overall speed below Speed. The letters go at Speed and
    the gaps between them are longer, made of spaces in the radio's CW text
    that the radio times itself (4 dots each), so they hold over SmartLink
    and mobile data too. For text sent with **Send** and the memories, not
    for **Live** typing; the slider's right end (Speed) is *Off*. Measured
    on a FLEX-6600M: letters at 18 WPM with Farnsworth 10 came out at about
    11 WPM overall for a short text, each gap within 21 ms of its timing.
  - Speed, pitch, **Sidetone** (*On* and its level 0–100: the radio's CW
    sidetone, on this device too, apart from the receive volume),
    **Break-in** (QSK), the **Decoder** and **Autotune**:
    pressed, it puts the strongest CW signal in the passband on your pitch
    (tune close to one first); with none there it says so. With Break-in off
    the key does not put the radio on air; the app says so when you key.
    With Break-in on, **Break-in delay** (0–1000 ms, under the buttons) is
    how long the radio stays on air after the last element: a longer delay
    keeps it on through the gaps between letters and words (semi break-in),
    0 is full QSK. The radio puts its own floor back on every speed change;
    the app sends your delay again right after, and keeps it on this device
    for the next session (since build 256, asked by Ian Gilchrist VK1HF).
    The decoder has **Sens**
    (0–100, default 70): higher shows only the letters decoded with
    confidence, so band noise stays out. It reads hand-sent and keyer CW
    from 8 to 45 WPM. Decoded text shows
    here and along the top of the waterfall, under its frequency scale (two lines, filled as writing
    is: the top line first, then the bottom one, broken between words); what you send shows there too, marked `[TX]`. The
    decoder keeps listening with the app in the background: `[away 20:55]`
    and `[back 21:12]` mark what came while you were away. A callsign the decoder hears after *DE*, or twice, is
    offered above the memories (*Call*) and on the Log tab (*Heard in CW*).
- **View** — what is used while operating (since build 202; the settings
  changed seldom moved to [Radio Setup](#9-radio-setup), one button each):
  **Big buttons** (see [Big buttons](#big-buttons)), **Layout** (tablets:
  Classic and your own layouts, Edit, New; see [Own layouts](#own-layouts)),
  **Bands and steps** (shown or hidden, and *1 Hz – 1 kHz* or *STEP ×1 ×10
  ×100*; **Mute in place of the smallest step** *On* makes the middle pair,
  −1 and +1 or ±STEP, one wide **Mute** button: since build 255, asked by
  Ian Gilchrist VK1HF, handy on a tablet), **Theme, text size, band plan…** (opens Setup › App: Theme,
  Text size, Zoom buttons, Band plan and its lock, Felt taps, Hints and on
  Android and Linux New versions), 2D waterfall or 3D, waterfall levels,
  spectrum range, trace colour, FFT smooth and De-comb, 3D floor,
  smoothing and gain. The spots
  have a tab of their own since build 204 (below).
- **Spots** (since build 204; on the View tab until then, the user: they
  took much of it) — which spots the display shows, and who hears you.

  ![The Spots tab](manual/tab-spots.jpg)

  - **Spots shown** — every spot is the radio's: whatever any program on
    it puts there (this device's cluster, RBN, PSK Reporter and park
    spots, SmartSDR's, your other devices'). Pick which the display shows
    by where they came from: **Cluster** (a DX cluster's), **RBN** (the
    Reverse Beacon Network's skimmers), **PSKR** (PSK Reporter's digital
    reports), **POTA**, **WWFF** and **Other**: the rest, such as WSJT-X's
    and FreeDV Reporter's stations that the desktop AetherSDR puts on the
    radio, and what N1MM+, Log4OM or DXLab's SpotCollector send there;
    none picked shows none. Each button shows under its name how many
    spots the radio has from it now (since build 204 on a second, smaller
    line, as *Cluster 182* did not fit an iPad's pinned panel). A chosen
    source this device does not read and that has none says so in amber,
    with where to turn it on.
  - **Spot filters** — which spots show: *All*, *CW*, *Phone* or *Digital*
    (by the spot's mode, else its comment, else an FT8 / FT4 frequency or
    the band plan), and *Any age* or only those from the last 5, 15 or 30
    minutes. **From**: *Anywhere*, your continent (*EU*) or your country
    (*OH*, by the radio's callsign): only spots given by a spotter there,
    since a station spotted near you is one you can hear; a spotter whose
    place is not known passes. It holds for the alerts too, and since build
    204 a cluster spot given from farther away does not go onto the radio
    at all, and RBN's skimmers are chosen by it (see Setup › Spots).
    When it lets none of the cluster's spots through, a line in amber says
    so under *Spots shown* (since build 275): *Cluster: 37 spots left out
    by From: OH.*
  - **Spot sources…** — opens Setup › Spots; it shows ✓ for each source
    this device reads now (Cluster while connected, RBN, PSKR, POTA,
    WWFF).
  - **Heard me** (since build 204) — who heard your own signal in the last
    half hour, by band: *20m FT8: 34 heard you · farthest VK3XX 15800 km ·
    best +5 dB (OH1XX) · 2 min ago*. From PSK Reporter's reports of your
    digital transmissions and RBN's skimmers' spots of your CQ (CW, RTTY,
    PSK). Turned on in Setup › Spots. Data from PSK Reporter by Philip
    Gladstone; live spots from mqtt.pskreporter.info by Tom Fanning M0LTE.
- **Prof** (profiles) — the radio's global, TX and mic profiles: load, save,
  delete, as in SmartSDR. **Save** with a name typed in *Save as…* saves
  under that name. With the field left empty it saves over the profile
  chosen in the list above, after asking *Save over “…”?* with its name,
  so a small change is saved again without typing the name (since build
  215 / Android beta 120; asked by Larry Averbeck W9FLA). A typed name
  that exists asks the same. **Auto-save** at the end of the *TX profile*
  title (since build 251 / Android and Linux beta 143, after Joe N9VX's Mic profiles) is the
  radio's own setting, as in SmartSDR: *On* (the radio's default), every
  change goes straight into the TX and Mic profiles in use, so to make a
  new profile from one, **Save as…** first and change it then; otherwise
  the change stays in the profile you started from too. *Off*, a profile
  changes only when you save it. Under them, **App setups** (thanks Larry
  Averbeck W9FLA) do the same for this app's own settings: type a name in
  *Save as…* and tap **Save** (an existing name asks before replacing it;
  with no name typed, **Save** goes over the setup chosen in the list,
  asking first);
  pick a setup in the list to switch to it at once. A setup holds the
  display, meters, panels, DSP, audio and the TX chain, macros and CW
  memories, the logbooks, the devices and the radio list, with their
  passwords and keys, and your [own layouts](#own-layouts); the voice
  keyer's recordings stay on the device.
  Settings a setup did not have go back to their defaults. What reads its
  setting only at start (the amplifier, the 4O3A devices, the DX cluster,
  the developer link) follows at the next start, and the line under the
  buttons says so. Not while transmitting or with FT8 / FT4 running.
  **Export** shares a setup as a file (Mail, Files, AirDrop, Drive): it
  asks first, as the file holds its passwords and keys as plain text, so
  keep it to your own devices. **Import** adds a setup from such a file,
  e.g. on your other iPhone, iPad or Android device; one with a name
  already used gets *(2)*. **Delete** removes the selected setup.

  ![App setups on the Prof tab](manual/app-setups.jpg)
- **Mem** (memory) — the radio's memory channels: tap to tune (the view centres on the memory's filter once the radio has set it), *Save* stores the
  current frequency under the name typed. **Press and hold** one to edit
  its name, frequency (MHz) and mode — *Current* takes the slice's
  frequency and mode — or to *Delete* it. In FM modes it also holds the
  repeater: *Simplex*, *−* or *+* with the shift (0.6, 1.6, 5.0, 7.6 MHz
  or typed) and the CTCSS tone; the list shows them (e.g. "−7.6 88.5"),
  and tapping the memory transmits on the shifted frequency with the tone.
  *Save* with an FM repeater set on the TX tab stores it too.

  ![Editing a memory](manual/memory-edit.jpg)

![Log tab](manual/tab-log.jpg)

- **Log** — quick QSO logging into a log on this device (an ADIF file,
  `oksasdr-log.adi`). Type the **callsign**, or tap the call of the spot
  you tuned to last (with a POTA or WWFF activator's park in **Their
  park**, from Setup › Spots › Park spots); **×** in the field clears it (thanks Christoph
  Steinert DM5HF). Or spell it by voice with **🎤** beside it (asked by
  Michael Walker): hold the button, spell the call with the ITU / NATO
  alphabet (*Victor Alpha Three Mike Whiskey*, *niner* for 9, *stroke
  portable* for /P), and let go; a quick tap listens until a second tap,
  15 s at most. The call goes into the field and a report said after it
  (*five nine*) into *Sent*; the line under the field says what was heard.
  Nothing is logged until you tap Log. It records through the microphone
  the app transmits with (the device's, or a Bluetooth headset's when that
  is the app's; an older headset with narrowband audio is heard less
  well), mutes the radio's audio here meanwhile, and does not work while
  transmitting. The app's own offline recogniser (Vosk) reads the
  recording, on an iPhone, iPad, Mac and Android alike, listening only for
  the alphabet's words, so nothing leaves the device and no network is
  needed (on an iPhone it replaced Apple's speech recognition in build
  178, which cut calls at a word it misheard). When a word it did not
  understand comes inside the call and more letters follow, the field is
  left as it was and the line says *Not sure of the call*: spell it again
  rather than log half a call. It understands, in English whatever the
  device's language:
  - **Letters**: the ITU / NATO alphabet (*Alfa* or *Alpha* … *Zulu*,
    *Juliet*, *Whisky*, *X-ray*), the older Allied one (*Able*, *Baker*,
    *Dog* … *Sugar*, *King* … *Zebra*), the ITU's of 1927 (*Amsterdam*,
    *Baltimore*, *Havana* …), the places hams spell with (*America*,
    *Boston*, *Canada*, *Japan*, *Kilowatt*, *London*, *Mexico*, *Norway*,
    *Radio*, *Texas*, *Tokyo* … *Zanzibar*), and the letters themselves
    (*V A 3 M W*, *double you*, *zed*), mixed as you like (thanks Michael
    Walker for *Sugar*).
  - **Digits**: *zero* … *nine*, *niner*, *fife*, *tree*, *fower*, *wun*;
    between spelled characters also *to* / *too*, *for*, *won* and *ate*
    as the recogniser may write them.
  - **Separators**: *slash*, *stroke* or *forward slash*; *portable* (/P),
    *mobile* (/M), *maritime mobile* (/MM).
  - **A report** after the call: *five nine*, *five nine nine*, *fifty
    nine*.
  - Words around the call (*log*, *the call is*, *okay*, *uh*) are left
    out. The recogniser listens for the words above but not for the
    letters' own names or the 1927 place names, which made it worse in
    noise. National alphabets (*Aarne*, *Anton* …) may follow:
    a spelling language to choose is on the roadmap.

  With the CW decoder on, **Heard in CW** offers the
  calls it heard (after *DE*, or twice; the newest first, up to three):
  a tap puts one in the field, handy when a park activator sends
  `CQ POTA DE` and the call. A card shows who it is: with a **QRZ.com** account
  (user and password at the bottom; *Save* keeps them and signs in, and the
  line below says how it went: green signed in, red when QRZ.com refuses the
  user name or password, amber when QRZ.com does not answer, the account
  saved all the same and lookups signing in again by themselves; their full
  records need QRZ.com's XML subscription) the name, QTH, grid, distance and bearing and whether the
  station uses LoTW, eQSL or paper cards; without one, the country,
  continent and CQ zone from the callsign's prefix. The same goes into
  every logged QSO, however the call got there: typed, a heard CW call, a
  spot, or an FT8 / FT4 QSO the app logs by itself (it waits a few seconds
  for QRZ.com, then logs it with what it has). It also says when the
  call was **worked before** and when it would be a **dupe** on this band
  and mode. A contact that is in the log already, since the app logged it by
  itself or you pressed Log, reads *✓ In the log: FT8 at 05:11 UTC* in green
  for the first hour, and the button then reads **Log CALL again** (since
  build 272). The reports start at 59 (599 in CW and data; empty in FT8,
  FT4 and JS8, whose reports are in dB) and follow the
  mode until you type one. The mode is the one the app works: FT8, FT4,
  JS8, PSK, RTTY, SSTV or FreeDV, not the radio's DIGU (since build 272).
  Frequency, band, mode, power, the UTC time the
  call was typed and your own callsign come from the radio; your grid
  comes from the radio's GPS, or from *My grid*. **Their park** and **My
  park** (POTA or WWFF with the reference) go into ADIF's SIG / MY_SIG
  fields; your own park stays for every contact while you activate (and
  Big buttons' Log uses it too). With My park on **POTA**, **Self-spot**
  beside the reference (asked by Christoph Steinert DM5HF) spots your own
  activation on pota.app, for hunters to find you: it shows what goes out
  (*OH6OKSA at US-1234, 14285.0 kHz SSB*: your callsign, the park, the
  transmit slice's frequency and mode, FT8 or FT4 while FTx runs) with an
  optional comment, and posts it on **Spot**. With two parks in the
  reference (*US-1234, US-5678*) it asks which, one spot each. The line
  under it gives POTA's answer (*Spotted on POTA*, or POTA's own reason
  when it refuses), at most one spot in 30 s; nothing is sent by itself.
  pota.app's spot interface is unofficial, so if POTA changes it the answer
  says so.
  *Sent* and *Rcvd* hold the reports, *Comment* a note for the contact
  and **Name** the operator's name: the looked-up first name until you
  type one (thanks Christoph Steinert DM5HF); it goes into ADIF's NAME.
  **Log CALL** (the button names the call) writes the contact; the newest
  ten are listed (time, call, band and mode, the reports, then the
  operator's name, or their park when there is no name; since build 206,
  thanks Christoph Steinert DM5HF), and a tap on one opens it to **edit** or **delete**
  (thanks Christoph): the call, date and time (UTC), frequency, mode,
  reports, name, comment and the parks, then *Save*, or *Delete* and
  *Delete it*. **All contacts…** beside *Log: N contacts* (since build
  242 / Android beta 136, thanks Christoph Steinert DM5HF) lists the whole
  log, newest first (the first 500; *Search call* narrows it to a call),
  and a tap on one opens the same dialog with all of the contact. Under
  the list (since build 256, thanks Eddie K3CU): **Share ADIF** (the
  whole log as a file), **New log…** (as on the Log tab) and **Delete
  all…**, which asks first with the count (*Delete all 12 contacts?*),
  offers Share ADIF before it and then empties this device's log (and
  the shared ADIF file, if one is chosen) with no undo in the app; the
  online logbooks keep their copies. The same list opens **without a
  radio** from the Connect page: **Logbook** on its second row, beside
  *Check the connection*, shows while the log has contacts (since build
  256, Eddie K3CU's request: open the log, share it and empty it after
  importing it into a main logger, as SmartSDR for iOS). With a
  logging program set (Setup › Logging: *Logging program (WSJT-X UDP)* or
  Logger32), the dialog's title row has **Send again**: it sends the
  contact to that program once more, as when it was logged (for a program
  that was closed then). An edit or a deletion of a contact
  changes this device's log and the shared ADIF file (if
  one is chosen, since build 200); the dialog closes at once and *Saving
  the change…* shows under the list until the file is written (a large
  log no longer holds the screen, since build 202); a contact that already went to Wavelog /
  Cloudlog, the QRZ.com logbook, Logger32 or the logging program is not
  changed there (the dialog names the ones set up), so change it there
  too. A new call drops the old call's looked-up name and
  QTH and takes the new call's country. **Spot** beside it (asked by Christoph
  Steinert DM5HF) sends the call to the DX cluster the app is logged in to
  (Setup › Spots, the Spots tab's **Spot sources…**), at the slice frequency. It asks first,
  as a spot is a public post under your call, and shows the exact line
  (*DX 14154.0 K1ABC SSB*); the remark is the mode, with their park first
  when one is set (*POTA US-1234 SSB*), and can be changed (30
  characters). The line under the buttons then says *Spotted on the
  cluster* when the spot comes back from it, the cluster's own answer if it
  refuses the spot, or that it was not seen back within 30 s (a filter on
  the cluster may hide your own spots). Without the cluster connected
  Spot is dimmed, and a tap says where to turn it on. Spot only stations
  you hear. **Share the log
  (ADIF)**, in Setup › Logging since build 202 (**Logbooks…** below opens
  it), opens the share sheet with the whole log as an `.adi` file: mail
  it, save it to Files or Drive, AirDrop it, or open it in your logbook
  program or TQSL for LoTW (on Windows and Linux the file is saved in
  Downloads); the log file's place is under it. Beside
  *Log: N contacts* a green line shows the run you are working (since
  build 206, asked by Christoph Steinert DM5HF after a POTA activation of
  126 QSOs in an hour and a half): *34 this session · 84 / h*, the
  contacts back to a pause of an hour and their rate per hour (over at
  least ten minutes); it is gone an hour after the last contact. After
  Log the keyboard goes, so Space is PTT again on an iPad or Mac keyboard;
  with **After logging** › *Back to the call* in Setup › Logging the
  cursor stays in the call field for the next call, Enter or the
  keyboard's Return key logging each (on an iPad keyboard and an Android
  phone since build 211: before it the field let go of the cursor there
  as without the choice), and Esc (or a tap outside the field) gives
  Space back to PTT. Under the recent contacts a line says where
  each QSO also goes (*Each QSO also to: QRZ.com Logbook, Wavelog /
  Cloudlog*), and **Logbooks…** opens **Setup › Logging**, where the rest of
  this section lives: the ADIF import, the station and the QRZ.com
  account, Wavelog / Cloudlog, the QRZ.com Logbook, the shared ADIF file,
  Logger32 and the logging program. They are set once, so they moved out
  of the Log tab (the user's request, build 184).
  **New log…** beside it (since build 225 / Android beta 125, asked by
  Christoph Steinert DM5HF: one log per POTA activation) starts a fresh
  log: it asks first, with a name offered from your own park (*My park*)
  and the day, e.g. *K-4521 2026-11-29*, which you can change. The Log tab
  then starts from 0 contacts and shows the name before the count
  (*Log K-4521 2026-11-29: 14 contacts*); the run count starts again too.
  The log so far is kept, not deleted: it is filed under **Setup ›
  Logging › Logs**, where each filed log can be shared as an ADIF file or
  opened again, and worked before (the Log tab's card and the FT8 / FT4
  colours) still counts its contacts, though not as dupes, since a new
  log is a new activation. The shared ADIF file and the logbooks are not
  changed by it; for a new shared file per activation see below.
  **Import contacts (ADIF)** adds the contacts of
  an ADIF file (from another logbook, or another device's OksaSDR log) to
  this log, so worked-before colours and New call count them too;
  those already in the log (same call, date, time, band and mode) are
  skipped. A logbook kept on a computer comes over first: export it as
  ADIF there and put the file where the device sees it (Drive, iCloud,
  mail, a USB cable to Downloads); in the picker, the menu or Browse
  leads to those places. On Android the button opens Android's own file
  picker, which offers Google Drive, OneDrive, Dropbox and the phone's
  storage alike (before build 202 a file from a cloud drive could not be
  chosen there; the same for **Choose…** below, an app setup's
  **Import** and a MIDI map's). A big logbook (tens of thousands of contacts, tested with
  120 000) imports in a few seconds while the display goes on, and the log
  is read in the background at start (worked-before colours follow when
  it is in); the line under the button says
  *Importing…* and then how many came in. The QRZ.com password is kept in this device's secure store.
  **Wavelog / Cloudlog**: with your logbook's address (as its API page
  shows it, e.g. `https://log.example.com/index.php`), a read & write
  **API key** (Wavelog: *API* › *Legacy API Keys (API v1)*, starting
  `wl…`; Cloudlog: *API Keys*) and the **station ID** (the number of your
  station location there), *Save* checks the key and says whether the
  logbook accepted it, and (since build 227) whether the station ID is one
  of the key's stations: the line names it (*station 3 (Home, OH6OKSA)*),
  or lists the key's stations when it is not one of them. Once the key is
  saved, **▾** inside the station ID field lists the logbook's own stations
  (number, name, call, grid, the logbook's active one said): a tap saves
  that one and checks it, so the number need not be looked up and typed
  (since build 230 / Android beta 129; thanks Ranjith VU2OY). From then on
  every QSO you log, by hand or from FT8 / FT4, also goes to the logbook. A QSO
  the logbook refuses shows the logbook's own reason with the setting to
  look at (*"station id does not belong to the API key owner." (check the
  Station ID)*; thanks Ranjith Unnikrishnan). QSOs that cannot be sent (offline, server
  away, a VPN name such as Tailscale's not found while the VPN is off)
  wait on the device; the line under the fields says how many wait. Since
  build 239 they go by themselves: every 5 minutes and a few seconds after
  the network changes (a VPN or Wi-Fi coming up), as well as with the next
  QSO or start, and **Send now** beside that line sends them at once (the
  same for the QRZ.com logbook and Logger32; thanks Ranjith VU2OY). Clear
  the address to stop.
  **Worked before from the logbook** (Wavelog 1.8 or newer; *On*) reads
  your Wavelog logbook back: every station location's QSOs, all of them
  the first time (about 20 000 QSOs take half a minute), then at each
  start only the new ones; **Read now** reads what is new at once. They
  count for worked before, dupes, New call / New DXCC and the FTx colours
  in every mode, but stay apart from this app's own log: they are not
  added to its ADIF file nor sent to the logbooks again, and a QSO that
  came from this app is counted once (the same call, band and mode within
  15 minutes, Wavelog's own rule). The line beside Read now says how many
  QSOs count and how many the last read brought. *Off*, a cleared
  address or another logbook's address forgets them. A read-only API key
  is enough for reading; sending needs read & write. Cloudlog cannot send
  its QSOs.
  **QRZ.com Logbook** (both ways; QRZ's Logbook API needs a QRZ
  subscription): paste the logbook's **API key** (QRZ.com › *Logbook* ›
  *Settings*) and *Save*; the app checks it, and from then on every QSO you
  log also goes to your QRZ.com logbook (queued while offline; one QRZ.com
  already has, sent by Wavelog for example, counts as sent). **Worked
  before from the logbook** (*On*) reads the logbook's QSOs back, all of
  them the first time (250 at a time, as QRZ.com asks), then at each start
  only the new ones, and **Read now** at once; they count as Wavelog's do,
  each contact once with this app's log and Wavelog's. **Remove** forgets
  the key, the queue and the QSOs read back.
  **LoTW confirmations** (since build 239; asked by Ranjith VU2OY,
  GitHub #23): which QSOs are confirmed (by LoTW, or a QSL card), so
  **New DXCC** can mean a DXCC you have not *confirmed* yet, the way DXCC
  counts, rather than one not worked. They come from two places: the
  logbooks read above (Wavelog keeps the QSOs LoTW confirmed; QRZ.com
  likewise), with nothing more to set, and LoTW itself: type your LoTW
  **user name** (your call) and **password** and *Save*; the app reads
  LoTW's list of your confirmed QSOs (ARRL's own report, the first time
  all of them, then those confirmed since), once a day and on **Read
  now**. The line beside Read now says how many QSOs LoTW has confirmed
  and how many DXCC count as confirmed. **Remove** forgets the account and
  the confirmations read. **New DXCC**: *Not worked* (as before) or *Not
  confirmed*: the FTx tab's New DXCC filter, the highlight colours and
  New DXCC then mean a DXCC (overall, or on the band) not confirmed yet.
  With Not confirmed the Wavelog and QRZ.com logbooks are read whole once
  a day, so a confirmation of an older QSO arrives too.
  **How the DXCC are counted** (since build 241; Ranjith VU2OY: LoTW said
  268, the app 263): by the entity LoTW itself gives each confirmation
  (from the confirming station's certificate), which is right also for
  DXpedition and special calls a prefix table gets wrong; a logbook's own
  DXCC number is used the same way, and only a QSO with neither is placed
  by its callsign. Sicily, Shetland, European Turkey and the other areas
  that are countries for WAE only count under their DXCC entity. The count
  is of today's entities (LoTW's *Current*). LoTW's own account total can
  still be higher: it adds DXCC credits from QSL cards, which are not in
  its list of QSLs. After the update the app reads LoTW's whole list once
  more by itself, for the entity of each confirmation.
  **Shared ADIF file** (both ways, for a logging program without a cloud
  connection: Log4OM, N1MM, DXKeeper, MacLoggerDX…): put an ADIF file in
  iCloud Drive, Google Drive, OneDrive, Dropbox or Nextcloud (export one
  from the program, or *Share the log* there) and **Choose…** it. Its QSOs
  count as worked before (read at each start and with **Read now**), and
  every QSO you log is added to its end for the program to import. A
  contact you edit or delete in the Log tab is changed or deleted in the
  file too (since build 200, thanks Christoph Steinert DM5HF): the app
  finds it by the call, date, band, mode and the time's hours and minutes,
  as another program may have saved it its own way, and writes the file
  back with only the fields you changed changed in that record (what the
  other program keeps there, such as its own fields and QSL states, stays);
  a contact not in the file leaves the file as it was (the Log tab says
  so). The app never makes a new file
  in its place: when the file is away (a cloud file not yet on the device),
  the QSOs, edits and deletions wait in their order and the QSOs of its
  last read still count. **Change** picks
  another file, **Remove** forgets it (the file stays). When you choose
  another file (since build 225 / Android beta 125), the app asks
  *Start a new log with this file?*: **New log** starts a fresh log as
  **New log…** on the Log tab does, named after the file and holding its
  QSOs, so the Log tab follows the file (an empty file gives 0 contacts;
  a QSO you log goes to both, as before); **Keep the log** only changes
  the file.
  **Logger32**: with your PC's address (e.g. `192.168.1.10`, or
  `192.168.1.10:52001` for another port than Logger32's 52001), *Save*
  checks that Logger32 answers there; from then on every QSO you log also
  goes to Logger32 as an ADIF record over TCP. Away from home the phone
  reaches the PC through your VPN; Windows' firewall must let the port in.
  Logger32 may listen on the PC itself only (127.0.0.1): if *Save* says it
  does not answer, forward the port to it and let the phone in, in a
  PowerShell run as administrator (Juho Kontio's steps; `192.168.1.5` is
  the PC, `192.168.2.6` the phone's VPN address, or the whole VPN as
  `192.168.2.0/24`):

  ```
  netsh interface portproxy add v4tov4 listenaddress=192.168.1.5 listenport=52001 connectaddress=127.0.0.1 connectport=52001
  New-NetFirewallRule -DisplayName 'Logger32 TCP 52001 (portproxy)' -Direction Inbound -Protocol TCP -LocalPort 52001 -RemoteAddress 192.168.2.6 -Action Allow -Profile Any
  ```

  Coming in a later Logger32 version, not in a released one yet (a test
  version from its developer works for Juho Kontio): the address in
  `logger32.ini`,

  ```
  [TCP Server Settings]
  TCP Server LocalIP=192.168.1.5
  ```

  with which Logger32 listens on all the PC's networks and the port
  forward (`netsh`) is not needed; Windows' firewall must still let the
  phone in (the `New-NetFirewallRule` line, if the firewall is on). Until
  that version is out, use the port forward above.
  QSOs that cannot be sent wait on the device and go with the next QSO, the
  next start or every two minutes; the line under the field says how many
  wait. Clear the address to stop. (Asked by Juho Kontio.)
  **Logging program (WSJT-X UDP)**: for a logging program that takes QSOs
  from WSJT-X, such as **RUMlogNG** on a Mac, MacLoggerDX, Log4OM, N1MM+ or
  GridTracker (asked by Christoph Steinert DM5HF for RUMlogNG). Give the
  computer's address (e.g. `192.168.1.10`, or `192.168.1.10:2238` for
  another port than WSJT-X's 2237; the app on the same Mac: `127.0.0.1`)
  and *Save*; from then on every QSO you log goes to the program as WSJT-X
  sends one (its QSO Logged and Logged ADIF messages over UDP), FT8 / FT4
  logs too. In RUMlogNG: *Preferences › UDP › WSJT-X*, the same *Data
  port*, **Save QSOs to logbook** on, and *Switch PTT* off. The WSJT-X
  port must be RUMlog's only use of it: where its N1MM or Flex / ADIF
  receiving also uses 2237, give WSJT-X a port of its own, e.g. *Data
  port* 2238 and `127.0.0.1:2238` here (found by Christoph DM5HF; on a
  shared port only one of RUMlog's receivers gets each QSO). UDP brings no
  answer back, so *Save* cannot check that the program listens: log one
  QSO and look in the program; the line under the field says when the
  last one went. A QSO that does not arrive (the computer off, away from
  home without your VPN) is not sent again; take it from the shared ADIF
  file or the app's log. Clear the address to stop.
  **Where the log is** (shown on the Log tab): on an iPhone or iPad in
  Files › On My iPhone / iPad › OksaSDR › `oksasdr-log.adi`, from where it
  can be moved to iCloud Drive or opened in a logbook; on Android a copy is
  kept in Files › Documents › OksaSDR; on a computer in
  Documents/OksaSDR. A log from an earlier build moves there by itself.
- **FTx** — FT8 and FT4 in the app itself, no computer, DAX or WSJT-X
  needed.

  | FTx tab | Decodes in WSJT-X colours |
  |---|---|
  | ![FTx](manual/tab-digi.jpg) | ![Decodes](manual/digi-decodes.jpg) |

  **Decode** turns decoding on and takes the slice to DIGU when it is in
  another mode (PTT gives way while the TX slice is in DIGU or DIGL, with
  decoding on or not, unless RADE, RTTY or PSK uses it there, since build
  243 (Dean Landis II N7VBN); a TX slice in a voice mode keeps its PTT).
  When decoding starts, a receive filter narrower than FT8 / FT4 need opens
  to the full 3 kHz (FreeDV's filter stays on the radio as DIGU's own
  filter, and with it FT8 hears little outside that part). A filter you
  narrow while decoding runs is left as you set it; the signal reports are
  measured against the noise inside the filter, so they stay right with a
  narrow one (stations outside it read as weak as the filter leaves them).
  *FT8* or *FT4* is chosen per slice, for the
  active one, so one slice can decode FT8 and another FT4 at once (FT8 on
  7.074 on slice A and FT4 on 7.0475 on slice B): a slice on a mode's dial
  frequency starts in that mode, an FT4 decode shows its time with the
  seconds (as WSJT-X), and transmitting, the slot bar and the log go by the
  TX slice's mode. The slot bar turns red, as WSJT-X's, in a slot that is
  yours to transmit in (a CQ or a QSO going) and while the radio
  transmits (since build 249). A band button makes the
  active slice the TX slice, tunes it to the mode's dial frequency in DIGU,
  starts decoding and zooms the display to the 4 kHz audio band (again with
  *Zoom*). The bar shows where in the 15 s (FT4: 7.5 s) slot you are.
  **Clear** at the end of the CQ row (after *Halt TX*, and *More* with
  *List only*) empties the decode list, as JTDX's Erase; decoding goes on
  and the next slot's decodes fill it again. Since build 250 / Android and
  Linux beta 142 (Ranjith Unnikrishnan VU2OY's request); in the same place
  on every phone, tablet and computer and in both scroll modes since build
  256 (before, a whole tab had it at the Decode row's end; thanks Eddie
  K3CU and Ranjith). Since build 256 a **Disconnect** of your own empties
  the list too, so the next session starts clean; a reconnect after a
  dropped link keeps the same radio's decodes, and another radio's go
  (Ranjith VU2OY).

  **My QSO** (since build 254; thanks Eddie K3CU): a blue line ends the
  band's decodes, and this station's own traffic shows apart under it, as
  WSJT-X's Rx Frequency window: its transmissions (yellow) and the decodes
  calling it (red), the last three. Shown while there is any.

  **Scroll**: *Whole tab* scrolls the tab in one piece, as before. *List
  only* means the list: while decoding runs, only the slot bar, the row
  CQ, Keep CQ, Answer CQ, Halt TX and **More**, and the QSO's state stay
  at the top, and the decode list takes all the rest with its own scroll
  bar (on a phone with the panel at full screen about twelve rows). The
  rest opens in place with **More**: Decode, FT8 / FT4 and Clear, the bands,
  Show, DXpedition, CQ slot, the time line, TX Hz and TX level, the
  colours, and the button to Setup › FTx, which names the settings it
  opens: *Auto stops 10 min · 5 calls · PSK Reporter off…* (the presence
  limit, Answer CQ's calls to a station and PSK Reporter, in the FTx tab
  until build 200). Until decoding is started, Decode, FT8 / FT4 and the
  bands show without More, as they start it. The choice is offered in the
  panel and, when FTx is the only section shown, in the pinned controls
  of an iPad, a Mac or a tablet. Where the tab's view is lower than about
  260 px (a phone on its side), the whole tab scrolls anyway. (Michael
  Whaley's request; since build 214 / Android beta 119 the list has the
  room: until then Decode, the bands and Show stayed fixed too and left
  a phone four rows, and the choice took effect only from a 520 px view.)
  Until you choose, a phone shows *List only* and a tablet *Whole tab*
  (since build 224 / Android beta 124: Michael Walker VA3MW looked for a
  full screen of decodes and the way to it was hard to find); your choice
  under **More** › Scroll stays.

  ![List only on a phone with the panel at full height: the slot bar, the CQ row with More, then the decodes](manual/ft8-list-only.jpg)

  **Every slice in DIGU / DIGL decodes at once** (say 40 m on slice A and
  20 m on slice B, each band on a panadapter of its own: see *Slices on
  several bands*), each on a DAX channel of its own so the other slices'
  audio stays out: a slice without one, or one sharing its channel with
  another slice, gets a free channel while it decodes and its old one back
  after. The decodes come at the end of each slot, newest first: slice
  letter, UTC, SNR, DT, audio frequency and the message. When a slice
  moves to another band, its decodes from the old band leave the list (the
  other slices' stay), and the slot it was hearing is dropped.

  The colours are WSJT-X's own defaults (since build 254; before, a new
  call was cyan and a worked-before CQ grey): green a CQ, red your call,
  yellow your own transmission, magenta a new DXCC (light pink: new on
  this band), amber a new CQ zone (light amber: on this band), red-pink a
  new continent (light pink-red: on this band). As in WSJT-X, New call,
  New call on this band and the kinds WSJT-X has not (new mode, worked
  before and confirmed, worked before) have no colour until you give them
  one in **Radio Setup › FTx › Decode colours**, so such a CQ is green.
  "New"
  is counted from the Log tab's log, so import your logbook there (ADIF)
  or turn on **Worked before from the logbook** (Wavelog, QRZ.com) or a
  **Shared ADIF file** to see what you still need. **Show** filters the list: **All**, **CQ**
  (CQ calls only), **CQ POTA** (park activators calling `CQ POTA`; a
  contact with one goes into the log with SIG POTA, the park itself is not
  in the message), **New** (a new continent, CQ zone or DXCC, overall or on
  this band), **New DXCC** (a DXCC not yet in the log, overall or on
  this band; or not yet *confirmed*, with Setup › Logging › New DXCC
  *Not confirmed*, since build 239) or **New call** (a call not yet in the log, or not on this
  band); your call, your own transmissions and the station you are
  working always show. The line above the list says how many of the last
  decodes the filter shows.

  **Tap a decode** to answer that station: the row flashes yellow, TX,
  the active slice and the display move to the slice it was heard on, and
  the app starts calling. A decode shows only as the station's slot ends,
  so your slot has already begun when you tap: the call goes out at once
  in it while less than three quarters of it has gone by, without the
  part of the message already past, so it stays in time with the other
  station (as WSJT-X's late start; since build 206, thanks George Molnar
  KF2T: the call went out a whole cycle late, after the station's next
  CQ). Tested on the air at 10 W: a call started 5 s late was answered
  in the next slot. Later than that it waits for your next slot, and the
  following calls start on time; Answer CQ does the same.
  The same holds during a QSO: when the other station's reply is decoded
  only after your own slot has begun (over a slow link it comes about a
  second into it), the message already on the air turns into the next one
  from where it has got to, while less than three quarters of the slot has
  gone by, instead of the old one going out in full and the QSO losing a
  whole cycle (as WSJT-X; since build 224 / Android beta 124). The list
  shows the new message as a TX row of its own. Tested on the air at 10 W:
  a reply fed in 1.4 s into a CQ turned it into the report in the same
  slot.
  **CQ** calls CQ on the **TX slice** (the one with the red TX badge), in
  the slot set by **CQ slot**: *Auto*, *Even* (FT8: 0 and
  30 s, FT4: 0, 15, 30, 45 s) or *Odd* (15 and 45 s; FT4: 7.5, 22.5 …).
  *Auto* takes the slot that is freer at your TX frequency (the next one
  when they are alike), and **Free** with *Auto* looks at even and odd apart
  and picks the best frequency and slot together, as a full band often has
  a gap in one slot only (since the Christmas build; thanks Vesa Laulumaa
  OH6HPS); with *Even* or *Odd* Free looks only at that slot.
  **Space weather** (under More, off by default; thanks Vesa Laulumaa
  OH6HPS) puts a line under the band buttons, e.g. *K 1 · Kp 0.3 ·
  MUF 9.6/10.7 · 16 min*: **K** the local K index of the current 3-hour
  block, and the block before it when that was worse (*K 4, 6 earlier*); during a new block's first hour
  of data the worse of the two counts, after that the current one, for
  the line's words and the band buttons alike (a block just begun reads
  low). It is estimated from the Kiruna magnetometer (IRF, CC BY 4.0) by the
  range method on Kiruna's own scale, shown only within 1200 km of Kiruna,
  where the global Kp says little (the auroral zone: Kp 2 while the local K
  is 5); **Kp** NOAA SWPC's estimated planetary K; **MUF** the MUF(3000) of
  the nearest fresh ionosonde and of one about 1500 km toward the equator
  (KC2G's list of GIRO and INGV stations), where a low-band hop lands;
  where no fresh ionosonde is within 2000 km (much of Asia, Africa and South
  America) the MUF over your locator from KC2G's map instead, e.g. *Kp 1.0 ·
  MUF 21.3 map · 3 min* (since build 267; the map is fetched for the line
  only then); then the age of the oldest number. K 4 is orange, 5 and more red, a MUF from
  14.1 MHz green; in a disturbance the line says what it means for the
  radio (*aurora: 160 and 80 m absorbed*, *unsettled: 160 and 80 m may
  fade*, *storm: HF fades, polar paths closed*). A press and hold shows the
  sources and their times. Nothing is fetched while it is off or the FTx
  tab is not shown.
  **Even / Odd** (since the Christmas build; thanks Vesa Laulumaa OH6HPS):
  every decode row says after its time which period it was heard in
  (*0100 Even*, *0059 Odd*), and while FT8 / FT4 decodes a narrow strip at
  the waterfall's left edge marks each period as a band of its own named
  *Even* / *Odd*, its bounds taken from each waterfall line's own time, so
  the gaps between the periods in the waterfall line up with it; your own
  transmit period (the CQ slot, or the QSO's) has an amber edge and text.
  **After RR73** (under More): *Send 73* answers the other station's RR73
  with 73, as before; *End QSO* logs the QSO and ends it without sending
  anything more. After RRR a 73 always goes out (thanks Vesa OH6HPS).
  **CQ to** directs the CQ: *All* is a plain CQ, *DX*, *NA* or *EU* send
  *CQ DX K1ABC FN42* and so on, and the CQ button then reads *CQ DX*.
  **+** adds your own: 1 to 4 letters (a continent, a country, POTA) or 3
  digits, what FT8 and FT4 carry after CQ; a press and hold on one removes
  it. Only a standard callsign can send a direction: with a nonstandard
  one (OH6OKSA, a call with a prefix) the CQ goes out plain, as WSJT-X
  sends it, and the row says so.
  **Keep CQ** (between CQ and Halt TX) goes back to CQ after every QSO your CQ brought (and after a
  station that answered goes quiet), until **Halt TX**; a CQ nobody
  answers still stops after its tries. When your RR73 did not reach the
  station just logged and it sends its R-report again, the app sends RR73
  again and logs the QSO only once: while calling CQ for ten minutes after
  it, and after a QSO you started by answering for two minutes (since build
  260, Vesa Laulumaa OH6HPS).
  **Answer CQ** (beside Keep CQ) answers CQs by itself while you are not
  in a QSO or calling CQ: after each slot it picks a CQ heard on the TX
  slice that **Show** lets through and that is not from a station already
  in the log on this band and mode, the rarest first in WSJT-X's colour
  order (a new continent, CQ zone, DXCC, then a new call), the strongest
  among equals. It calls that station up to five times; when they answer,
  the QSO runs and is logged as usual, and when they don't, it moves on to
  another station (one called is left alone for 30 minutes). **Answer CQ
  calls each station … times** (Setup › FTx, − / +) sets how many calls:
  2 to 20, 5 by default; a busy DX may need more, a quiet band fewer. The
  same number limits each later message of its QSO (a report or RR73 sent
  again while the reply does not come). (Kurt DL5EAG asked for the
  setting.) A CQ to some
  (`CQ DX`, `CQ EU`) is answered only where you are them, `CQ POTA`, `SOTA`,
  `WWFF`, `IOTA` and `QRP` always, contest CQs (`CQ TEST`, `CQ WW`) never.
  It is on for this session only: **Halt TX**, decoding off, TX moving to
  another slice or the transmit lock going back to SB switch it off.
  (Kurt DL5EAG's request.)
  **Auto stops after … min untouched** (the presence limit, in Setup ›
  FTx; 1 to 60 minutes, 10 by default) is how long Answer CQ
  and Keep CQ go on without a touch, a click or a key on the app: after
  that Answer CQ switches off and Keep CQ ends after its QSO, so the app
  never runs a station unattended for long. While either runs, the state
  box counts the time down; any touch on the app starts it again.
  Timing and transmitting follow the TX slice: move the TX
  badge, press a band button with another slice active, or tap inside
  another DIGU / DIGL slice's passband to move it; a QSO under way stops
  when TX moves, and adding slices does not take TX away.

  While a QSO or CQ runs, its state is a box under TX level: amber while
  waiting (*Calling K1ABC*, *Next (odd): …*), red while transmitting. The
  same state also shows at the top of the display, where it stays in view
  however far the decode list is scrolled. On
  the display the red band is your TX tone and a green **RX** band shows
  where the station you work is heard, as WSJT-X's markers (below, FT8
  decoding on 20 m: the 4 kHz FT8 view, the TX and RX bands, and Controls
  in PTT's place).

  ![FT8 decoding on the display](manual/ft8-running.jpg)

  RX is
  always shown: after a QSO it stays on the last station worked; before
  the first one, and while you call CQ, it sits on your own TX tone; both labels sit on solid grounds over the
  waterfall.

  **Report to PSK Reporter** (Setup › FTx, off by default) sends the stations this
  device decodes, with their locators, frequency and SNR, to
  pskreporter.info under your callsign and grid (set *My grid* in Radio
  Setup › Logging › Station if the radio has no GPS), as WSJT-X does: each station at most once
  per band in five minutes, sent every five minutes and when decoding stops.
  The line under it counts what was reported. With your station PSK Reporter
  also shows your rig, the radio's model (*FlexRadio FLEX-6600M*), and your
  antenna as you type it in the **Antenna** field under the setting (*160 m
  loop*, *3-el yagi*; empty sends none; asked by Vesa Laulumaa OH6HPS).

  A QSO between two **nonstandard calls** (yours with a four-letter suffix,
  and theirs with a / suffix such as /QRP) has no FT8 message for a report:
  the app makes it with the calls and RR73 only, and logs it without RST.

  **DXpedition → Hound** (FT8 only; asked by Michael Whaley AF0F and
  Gianluca IK6QOO) works a DXpedition running WSJT-X's FT8 DXpedition
  mode, the *Fox*, by the rules WSJT-X keeps for its *Hounds*:

  - The list shows what is heard below 1000 Hz, where the Fox transmits;
    **All Hz** shows the Hounds' pileup above it too. Your call, your own
    transmissions and the Fox always show.
  - **Tap the Fox's CQ or a message from it** (a station above 1000 Hz is
    another Hound and is refused): the app calls the Fox by its base call
    (*KH7Z* for KH1/KH7Z) in the second (odd) slot. A TX tone below
    1000 Hz moves to a random 1000-2650 Hz, as the Fox does not answer
    calls below 1000 Hz; drag the TX band or use **Free** (which looks at
    1000 Hz and up in the odd slot) for a clear spot among the Hounds. A CQ
    to a continent (*CQ EU KH7Z*) is answered only from there. **CQ**,
    **Keep CQ** and **Answer CQ** are off: a Hound only calls the Fox.
  - **Four calls** (two minutes), then the app stops: tap the Fox again to
    go on, as WSJT-X asks for Enable Tx every two minutes.
  - The Fox sends your report in its own message (*OH6OKSA KH7Z -13*) or a
    combined one (*K1ABC RR73; OH6OKSA <KH1/KH7Z> -13*: RR73 to one Hound,
    a report to the next). The app then sends **R+report by itself** on
    the frequency the Fox called you on (300-900 Hz), each repeat 300 Hz
    off it; also within three minutes after your calls stopped, as the
    Fox's queue may reach you late (WSJT-X answers then too).
  - The Fox's **RR73** (alone or in a combined message) ends the QSO: it is
    logged under the Fox's full call and transmitting stops at once.
  - **A nonstandard call** (one outside FT8's standard form, such as
    OH6OKSA with four letters after the digit) cannot complete a QSO with
    a WSJT-X Fox: the Fox takes your call and sends your report, but it
    does not read your R+report (*C8K <OH6OKSA> R-13*), so it repeats the
    report and gives up. WSJT-X sends the same message, so this is the
    Fox's limit, not the app's (tried on the air with C8K in November
    2026). Hound says so when turned on with such a call.
  - A Fox works on its own announced frequency, never the FT8 calling
    frequencies; Hound says so when turned on there. It is on for this
    session only, goes off on another band or with FT4, and your own TX Hz
    comes back when it does. SuperFox (one wide signal from the largest
    DXpeditions) is not decoded yet.

  **Contest and DXpedition messages** show as WSJT-X shows them: ARRL Field
  Day (*WA9XYZ KA1ABC R 16A EMA*), the ARRL RTTY Roundup (*TU; W9XYZ
  K1ABC R 579 MA*, or a serial number), the EU VHF contest (*<PA3XYZ>
  <G4ABC/P> R 590003 IO91NP*) and the Fox's combined messages. The app
  shows them but does not answer in the contest formats.

  FT8 needs the time within about a second. When decoding starts, and every
  30 minutes while it runs, the app asks a time server (time.cloudflare.com,
  or else pool.ntp.org or time.google.com) and
  runs FT8 / FT4, and the times in the log, on that time whatever the
  device's clock says (an app cannot set the device's clock). A line under
  PSK Reporter names the time server and how far off the device's clock
  is, in milliseconds, or says that no time server has answered yet. The
  line stays dim while a server is in use, however far off the device's
  clock is (the app runs on the server's time); without one it turns amber
  when the decodes' DT says the clock is 0.3 s or more off. Without the internet, if the decodes' DT is off by more than
  0.8 s on average, a red notice says this device's clock looks off: set
  Date & Time to automatic.

  The app then runs the QSO as WSJT-X does (report, R-report, RR73 or RRR,
  73), stops after six tries without the reply it waits for, and writes the
  contact to the Log tab's log (MODE FT8, or MFSK / FT4) with the
  frequency of the slice it was made on. A DX working several stations at
  once (MSHV's multi-answer, without Hound) sends your report and your RR73
  inside its messages to others (*RC3KK RR73; OH6OKSA <KH8A> -16*, then
  *OH6OKSA RR73; JK1TMP <KH8A> -16*): the app reads both, and that RR73
  logs the QSO and ends it without a 73, as WSJT-X does, since the DX has
  gone on (thanks Ben Morris KT4O). As soon as a QSO starts, the Log
  tab shows its call (lookup and worked before), FT8 / FT4 as the mode and
  the reports as they are exchanged; the app logs the QSO itself at the
  end, so the Log button there is not needed: the tab then says *✓ In the
  log* with the mode and the time. **TX power** in the log is
  the last transmission's measured peak (an amplifier's output when a
  linked PGXL, RF2K-S or KPA1500 is in Operate), not the RF power setting. **Halt TX** stops at once. PTT is
  hidden while FT8 / FT4 decodes (the app keys the radio itself), and the
  display gets the room. Switching the FT8 slice to a voice or CW mode
  (by hand, or with a band button on a band the radio remembers in LSB /
  USB) ends decoding: PTT comes back and the display returns from the
  4 kHz FT8 view to the width it had before.

  **TX … Hz** sets the transmit tone (200–3000 Hz, default 1200; − / + step
  1 Hz and repeat while held). The red band on the display is the tone:
  **drag it** to any frequency, or **tap** the waterfall near the dial to
  put it there (while decoding, a tap there sets the tone instead of
  retuning; the passband shading is left out in FT8 / FT4, the filter edges
  stay). A callsign the standard messages cannot carry (such as OH6OKSA,
  with a four-letter suffix) is sent as WSJT-X sends it: in full in CQ and
  in RRR / RR73 / 73, as <CALL> in the messages with a report. The transmit
  audio goes to the radio past the TX processing (no gate, EQ or
  compression), and the radio's speech processor (PROC) is switched off
  for each FT8 / FT4 transmission and back on right after it, so a PROC
  left on cannot distort the tones. **TX level** (0 to −20 dB, default 0 dB, as WSJT-X's
  Pwr) sets how hard that audio drives the radio: at 0 dB it is fully
  driven and the power out follows the TX tab's RF power; lower it to back
  off. Under it, **Last TX** shows the last transmission's peak power and
  SWR beside the band's RF power: well below it means the drive (TX level)
  or the SWR; equal means the band's RF power is the limit. On an Aurora
  (AU-510 / AU-520) the RF power is a percentage of its 500 W, so it shows
  as % (29 % is about 145 W out). **Free** moves
  the TX tone to the clearest spot between 200 and 2800 Hz among the
  stations heard in the last minute on the TX slice (in the CQ slot's
  period when Even or Odd is chosen); the status line says where. Decoding copes with audio
  that arrives in bursts (SmartLink, a VPN over a mobile link).

- **FreeDV** — RADE digital voice and FreeDV Reporter.

  ![FreeDV tab](manual/tab-freedv.jpg)

  **RADE digital voice** (FreeDV's Radio Autoencoder, in the app itself, no
  FreeDV waveform needed): *RADE* puts the slice in DIGU (DIGL where the
  band's voice mode is LSB) with a filter of the version's own width
  (1000–2000 Hz for V2, since build 285; 750–2250 Hz for V1; the radio's own
  filter comes back when RADE is turned off), mutes its ordinary
  audio and plays the decoded speech instead. The speaker's volume and mute
  work on that speech (idea: Stephen Mitchell K7CB); the line beside it shows
  *Synced* and the SNR when a RADE signal is heard (a meter can show it
  too: SNR in the meter list), and the callsign each
  station sends at the end of its over. Talk with PTT as usual, with
  **Mic level** on the TX tab for how loud (the *Mic* meter shows it; the
  radio's EQ and the eSSB tab do not act on RADE): this
  device's microphone goes through the RADE encoder to the radio's DAX
  transmit (turned on for RADE, off again after), and the end-of-over frame
  with your callsign plays out before the carrier drops. While RADE is on,
  the filter list's widths centre on RADE's 1500 Hz (the list says
  so), not on the radio's DIGU / DIGL offset, so a narrower or wider filter
  stays on the signal. *RADE* again, or another mode, ends it and restores
  the mode and filter (unmuted; when the mode before RADE is not known, the
  band's voice mode with a 2.7 kHz filter); a band button, a frequency on
  another band, an FTx band button, *Decode* and *Disconnect* end it first
  too, so the radio remembers the band as it was before RADE (not muted).
  If the app was closed or the link lost while RADE was on, the next
  connection unmutes the slice RADE had muted. When a band comes back muted
  anyway (the radio remembers each band's slice), the app says so: tap the
  speaker on the info panel.

  ![RADE on 14.236 MHz: DIGU with RADE's filter above the slice line](manual/rade-on.jpg)

  **Microphone** (since build 276, asked by Stefan DF6VI) shapes your voice
  on its way to RADE, which no EQ of the radio or the eSSB tab reaches.
  **Change** opens three sliders: **Low cut** (up to 300 Hz) takes away hum
  and rumble below it, **Bass** makes the low part of a voice weaker or
  stronger (−12 to +12 dB, below about 250 Hz) and **Treble** the high part
  (above about 2.5 kHz). The line shows what is set, *as it comes* when
  nothing is. Start with *Low cut* at 100–150 Hz and *Bass* a few dB down
  if others say you sound boomy or RADE breaks your voice up. The *Mic*
  meter shows the level after them.

  ![The microphone's sliders for RADE](manual/rade-microphone.jpg)

  **Report to FreeDV Reporter** (off by default) puts this station on
  [qso.freedv.org](https://qso.freedv.org), as FreeDV does, while RADE is
  on: your callsign and grid (*My grid* in Radio Setup › Logging › Station
  or the radio's GPS),
  the frequency, when you transmit, and the stations RADE hears with their
  SNR. The line under it says whether it reports (green: *Reporting as …*)
  or what it needs; the text field sets the short message shown there.

  **Heard by**, in green beside the RADE button, is how well others hear
  *you*: for example *Heard by DF6VI 7 dB*. It comes from the other
  station's own report to FreeDV Reporter, also while you are still
  transmitting, so you see whether it makes sense to go on. A second station
  of the last minute is beside it, and an older report tells its age (*3 min
  ago*). The line is there only when someone on your frequency has reported
  you in the last 10 minutes; another frequency or RADE off clears it. The
  other station must have its reporting to FreeDV Reporter on.

  **Stations** lists who is on FreeDV Reporter now: **My freq** (only the
  stations on your frequency), **This band** or **All bands**. **Now** (since
  build 278) leaves only the active ones on the list: those that transmit,
  hear someone or were on the air within the last five minutes. The button
  under it is their order, and a tap changes it: **On air** has those
  transmitting now first (*TX now* in red), then the most recently heard
  (*TX 3 min ago*), then the others by frequency; **A–Z** keeps the order of
  the callsigns, so a station stays in its place; **Nearest** has the
  shortest distance from your grid first, and the stations without a grid
  last. Each shows its callsign, grid and distance, frequency,
  mode, whom it hears and the message it shows. A row's colour tells what
  the station does (since build 276, asked by Stefan DF6VI): **red**
  *Transmits now*, **green** *Hears someone now* (it has reported a
  callsign within the last 20 seconds, or a signal without one within the
  last 5, as FreeDV's own list does). The buttons above the
  list show the colours; tap one to choose another colour, and **Default**
  there takes it back. Your own station is outlined. A tap tunes there; for a RADE station (mode RADEV1) RADE comes
  on too, and for an SSB station (LSB / USB) RADE goes off and the slice
  takes the station's sideband, so you hear it. The list is fetched only while the tab
  is open.

  **The four arrows** (since build 278, drawn by Larry Averbeck W9FLA) tell
  where the active stations are: **Lower** and **Higher** on this band, below
  and above your frequency, and **Lower bands** and **Higher bands** on the
  others. The number is how many, and the colour says the same at a glance:
  green 1 to 4, yellow 5 to 9, red 10 or more; an empty frame has nobody. The
  colours are yours to change under the arrows. A tap on an arrow tunes to the
  nearest active station that way, as a tap on the station itself would. It
  never transmits. The **?** beside *Stations* opens a box that explains the
  arrows, the colours and the buttons.

  ![The FreeDV stations and the arrows](manual/freedv-stations.jpg)

  **Ask a station to your frequency:** press and hold it on the list (or
  click it with the right mouse button). A card shows who it is, with
  **Tune there** and **Request QSY to** *your frequency*. The request goes
  over the internet through FreeDV Reporter to that station alone; nothing
  is transmitted, and no answer comes back: you see it accepted when the
  station moves. The card then says when you asked. When the station is
  already on your frequency, the card has **Log** and the callsign in the
  same place: see below. Asking needs RADE and
  *Report to FreeDV Reporter* on at your end, and the other station's
  program has to show requests (FreeDV's own does).

  **Log the contact from the list** (since build 282; thanks Sloan Davis
  N3UPS): press and hold a station that is on your frequency and tap
  **Log** *its callsign*. The contact goes into your log as FREEDV, with the
  time, the frequency, 59 both ways and what is known of the station: its
  locator from the list, its name and QTH when your callsign lookup finds
  them. The card then says *In the log* with the time, and the button says
  *again*, so that a second tap is no accident. Reports, a comment or a
  mistake are corrected in Controls › **Log**.

  **When a station asks you**, a notice says so on any page, for example
  *DL2GRF asks you to 14.240 USB*, with the station's message if it wrote
  one. **Tune there** goes to the frequency, **Stay here** closes the
  notice. Nothing tunes by itself, PTT works while the notice is open, and
  during your own transmission it waits until you stop.

- **Digi** — the keyboard digital modes: RTTY, PSK31, PSK63 and Olivia,
  received and sent, as in [Operating by mode › RTTY](#rtty),
  [PSK31 / PSK63](#psk31-and-psk63-digu) and [Olivia](#olivia-digu), and SSTV pictures
  ([SSTV](#sstv-slow-scan-tv-pictures)).

  ![Digi tab](manual/tab-rtty.jpg)

  **Mode**: **RTTY**, **PSK31**, **PSK63**, **Olivia** (PSK and Olivia in
  DIGU, Olivia's **Tones / bandwidth** right under it; FT8 / FT4 stop) or
  **SSTV** (its own view: the picture, the pictures kept and the Send
  slots; see [SSTV](#sstv-slow-scan-tv-pictures)).
  Under it, for RTTY and PSK, a button per **band** for the mode's usual
  frequency there (by the band plan's IARU region; since build 258).
  For PSK: the status (where it listens, the quality), the text, **AFC**,
  **Squelch**, **Clear**, the operating rows below, and **Carrier** −10 /
  +10. For RTTY, **Receive in**: **RTTY (LSB)** (the radio's RTTY mode, the standard),
  **DIGL** or **DIGU** (AFSK; DIGU's mark is the upper tone, which the
  decoder follows; both stop FT8 / FT4). Then **Decode on / off**, the
  status (how it listens, whether it has locked on, when it transmits), the
  text so far (sent text as [TX] lines), **Autotune**, **Squelch** and
  **Clear**; **Call** with the calls heard; the eight **macros** (tap sends,
  press and hold edits; F1-F8); **Text to send** with **Send** and
  **Stop**; **Log QSO**; then **Shift**, speed, **Reverse** and the mark tone.
  The text also runs along the top of the waterfall, where a tap opens the
  receive settings over the display.

- **Amp** — an RF-KIT **RF2K-S** amplifier, over its own network
  interface (its REST API), an Elecraft **KPA1500**, or an Elecraft
  **KPA500** amplifier and **KAT500** tuner (below), once its
  address is set in [Radio Setup › Amp](#9-radio-setup). The tab shows what the amplifier
  reports; with **Control the amplifier** on (Radio Setup › Amp, off until
  you turn it on) it also switches Operate / Standby and the antenna and
  resets an error, each after asking you.

  ![Amp tab](manual/tab-amp.jpg)

  At the top the amplifier's name and its state, **OPERATE** (red) or
  **STANDBY**, as the amplifier reports it, and the link: *Read from
  192.168.1.60:8080, every half second*, *Connecting…*, or *not reached*
  with the reason (the app keeps trying every 5 s). Then **Forward**
  (0-1600 W) and **Reflected** (0-200 W) power and **SWR** (red from 2:1;
  held at – in receive), on the amplifier's own scales. Forward has an
  amber peak marker: the highest reading of the last 3 seconds, falling
  back slowly, as on the desktop's amplifier panel, so the peaks of speech
  or CW show between readings. Then the PA's **Temperature**, **Voltage**
  and **Current**; the **Band** and **Frequency** the amplifier is on; the
  active **Antenna** (1-4, EXT for the external one); the **Tuner** (mode
  and network); the **Interface** the amplifier follows the radio with
  (UNIV, CAT, UDP or TCI); its **Status** text and **Firmware**. An error
  the amplifier reports shows in red under them. A reading not received
  yet shows as –, never 0.

  The amplifier is read while the app is on screen and connected to a
  radio: twice a second in receive, four times a second while the radio
  transmits, so the power follows the keying. It stops in the background
  (but during Tune, below).

  **Control** (with Control the amplifier on), under the readings:
  - **Mode** — *Standby* and *Operate*, the amplifier's present mode dark;
    tap the other one to switch.
  - **Antenna** — the internal antennas *1*-*4*, the active one dark; one
    the amplifier has not set up is dim. *EXT* lights while the
    amplifier's external antenna is in use: shown, not switched from the
    app.
  - *Reset error* — clears the amplifier's error state (it latches to
    protect the amplifier); deal with the cause first.

  ![The Amp tab's controls](manual/amp-controls.jpg)

  Each asks first, naming the change (*Put the amplifier in OPERATE?*,
  *Switch the amplifier to antenna 2?*, *Reset the amplifier's error?*),
  and goes only with the button that names it; *Cancel* or a tap beside
  the question sends nothing. Before Operate, check that the radio's power
  suits the amplifier. None of them works while the radio transmits
  (*Not while transmitting.*: the amplifier's relays must not switch with
  RF on them), and a question still open closes by itself when the radio
  keys, the link drops or Control is turned off. One change at a time:
  *Asking the amplifier…* until it answers. The tab changes only when the
  amplifier reads the new state back. If it refuses, its reason shows in
  red (*The amplifier did not take it: Function currently disabled (HTTP
  409)*); if no answer comes, *No answer from the amplifier: it may or may
  not have done it*, and the tab shows its state again once it is read.

  ![Asking before a change](manual/amp-confirm.jpg)

  **Tune** (with Control on) is for the amplifier's own tuner. RF-KIT's
  API reads the tuner but cannot start a tune, so its Tune is pressed on
  the amplifier's screen (at the amplifier, or over VNC) while the radio
  sends a carrier; on a phone the carrier used to stop as the app left
  the screen for the VNC app. Tune asks first (*Send a tune carrier for
  the amplifier?*), puts the amplifier in STANDBY if it is in OPERATE (the
  RF2K-S tunes in standby), then sends the radio's TUNE carrier at the TX
  tab's Tune power and keeps it on while the app is away, for 20 s at
  most; the button shows *Stop* and the seconds left. Open the
  amplifier's screen and press its Tune: the carrier stops by itself once
  the amplifier reports the tune done (*The amplifier tuned (SWR 1.15).
  Put it in OPERATE when you are ready.*); then put it in OPERATE with
  Mode. The carrier also stops when the amplifier goes to OPERATE, the
  radio sends more than 45 W, the link to the radio or the amplifier
  drops, TUNE is pressed elsewhere, on *Stop*, and after 20 s (*No tune
  seen in 20 s*). The RF2K-S tunes with 4-39 W in, 10 W or more best:
  outside that, or with the transmit lock in standby, Tune says why and
  sends nothing. If the app is closed or stops, the radio ends the carrier
  itself as the connection drops. The amplifier's TCI interface does not
  help here: the RF2K-S takes only the frequency over TCI.

  ![Tune asks first](manual/amp-tune.jpg)

  **Elecraft KPA1500** (asked by Rich Yost N2RY): the tab shows what the
  amplifier reports, and with **Control the amplifier** on (Radio Setup ›
  Amp, off until you turn it on) it also switches it, each change after
  asking you. *Experimental: tested only against a simulator so far, not
  on a real KPA1500. No responsibility is taken for any problems using
  OksaSDR may cause to your equipment; reports from owners are welcome.* At the top *Elecraft KPA1500* and its state, **OPERATE**
  (red), **STANDBY** or **POWER OFF** (its main supplies off: only that is
  read until they are on), and the link (*Read from 192.168.1.70:1500
  every half second*, or *not reached: no answer* while it does not
  answer; the app keeps asking). A fault the amplifier reports shows in red
  right under it with its text and code, e.g. *Amplifier fault:
  Temperature is too high (40)* (the KPA1500 goes to STANDBY on a fault).
  Then **Forward**, **Reflected** and **SWR** as for the RF2K-S, the
  heat sink **Temperature**, the **Fan** (its fans' speed now, 0 off to
  5, and the minimum set for them: *3 (min 2)*; the amplifier speeds them
  up as the heat sink warms, never below the minimum), the PA's
  **Voltage** and **Current**, the **Drive** (the radio's power into it; 0 in STANDBY or while its ATU
  tunes), the **Band**, the **Antenna** (ANT1 or ANT2), the **Tuner** (*In
  line*, *Bypassed*, *(setting bypassed)* when a tune found the antenna
  good without it, *Tuning…*) and the **Firmware**. The app reads it over
  the amplifier's UDP server: the KPA1500 takes only one TCP connection,
  which stays free for Elecraft's own KPA1500 Utility or a logger while
  Control is off.

  ![Amp tab with a KPA1500](manual/tab-kpa.jpg)

  **Control** (with Control the amplifier on), over the amplifier's one TCP
  connection (if Elecraft's KPA1500 Utility or another program holds it,
  the tab says *Control link not connected* and the app tries again every
  5 s; close that program):
  - **Mode** — *Standby* and *Operate*, the present one dark. Operate's
    question names the radio's power: the KPA1500 gives 1500 W from 50-60
    W and faults above 65 W in (*Lower it to 50-60 W first* when it is
    more).
  - **Antenna** — *ANT1* and *ANT2*, the amplifier's two connectors.
  - **ATU** — *In line* or *Bypass*, the ATU mode for this band and antenna
    (as holding ATU MODE on the amplifier).
  - **Tune** — the ATU's full-search tune: an amplifier in OPERATE is put
    in STANDBY first (*Asking the amplifier for STANDBY…*), so the carrier
    is never amplified (a tune in OPERATE sent it out at full power once
    the ATU had tuned: Rich Yost N2RY's log); then the amplifier starts the
    search and the radio sends its TUNE carrier at the TX tab's Tune power,
    which must be 10-50 W (Elecraft's manual; over 20 W tunes more
    exactly). The button shows *Stop* and the seconds left; the carrier
    stops by itself once the amplifier shows the tune done (*The amplifier
    tuned (SWR 1.20). Put it in OPERATE when you are ready.*), if it ever
    reads OPERATE, on
    a fault (*The amplifier's ATU found no match: check the band and
    antenna.*), when the radio sends more than 55 W, the link drops, on
    *Stop* or after 20 s (the search is then cancelled). Not while the
    amplifier shows a fault.
  - **Fan minimum** — *−* and *+* step the fans' minimum speed, 0 (off,
    the amplifier's own setting by temperature) to 5 (all fans at the
    highest, e.g. for long AM or digital transmissions; thanks Rich Yost
    N2RY), with the value the amplifier reads back between them. The
    only control that asks nothing and also works while the radio
    transmits: it switches no RF, and the amplifier still speeds the fans
    up as it warms. The same as the amplifier's FAN SPEED menu item.
  - *Clear fault* — clears the amplifier's present fault; a temperature
    fault clears only as it cools (*The fault is still there…*).

  ![The KPA1500's controls](manual/kpa-controls.jpg)

  Each asks first, as for the RF2K-S, and none works while the radio
  transmits (but Fan minimum, above). The amplifier answers no command, so the tab shows the change
  once the amplifier reads it back (*The amplifier has not shown the
  change in 3 s* if it does not). The amplifier stays keyed by its KEY IN
  cable from the radio (TX1 on a FLEX-6400 / 6500, as Elecraft's Flex
  guide wires it); the app does not key it over the network.

  Wiring it to the radio, as Elecraft's *Interfacing KPA1500 to Flex
  6000-series* note, with this app instead of SmartSDR: the phono cable
  from the radio's keying output (TX on a 6300, TX1-TX3 on a 6400 / 6500,
  Out1-Out3 on a 6700 / 6800; Radio Setup › Transmit sets its delay) to
  the amplifier's KEY IN, and an Elecraft KXUSB cable from its PC DATA
  jack into one of the radio's USB ports for the frequency. Set that
  cable in [Radio Setup › USB](#9-radio-setup): **Type** *CAT*,
  **Frequency from** *TX slice*, **auto report** on, speed 38400; and on
  the amplifier its menu's RADIO TYPE *SERIAL* and SERIAL SPEED XCVR
  38400. The amplifier then follows the band and picks its ATU setting
  before you transmit.

  **Elecraft KPA500 and KAT500** (asked by Sergio Landoni LU7YS): both are
  serial devices, so the app reaches each through a raw TCP serial bridge
  at the station, one TCP port per device, e.g. a Raspberry Pi Pico W with
  two RS-232 adapters, or ser2net on a Raspberry Pi (Radio Setup › Amp:
  each its bridge's address and port). A bridge port takes one program at
  a time: AetherSDR on a PC and this app take turns (the app lets go of
  them when it leaves the screen). *Experimental: the KPA500's readings,
  Operate / Standby and band following and the power of both have been
  used on Sergio's own devices; the KAT500's other controls and its tune
  so far only against simulators. No responsibility is taken for any problems using
  OksaSDR may cause to your equipment; reports from owners are welcome.*

  The **KPA500** shows as the other amplifiers: *Elecraft KPA500* and
  **OPERATE**, **STANDBY** or **POWER OFF**, the link (*Read from
  192.168.1.194:2000*), a fault in red (*Amplifier fault: 07*: the
  amplifier's fault number), **Forward** (0-600 W), **Reflected** (from
  the forward power and SWR it reports), **SWR**, the PA **Temperature**,
  the **Fan** minimum, the PA **Voltage** and **Current**, the **Band** and
  the **Firmware**.

  ![Amp tab with a KPA500](manual/tab-kpa500.jpg)

  With **Control the amplifier** on: **Power** (*On* / *Off*, as the
  amplifier's own power button and AetherSDR's ON / OFF; thanks Sergio
  Landoni LU7YS): *Off* while it answers as on; *On* also while it is
  silent, as a KPA500 is when off, with the same wake signal the desktop
  sends; its rear power switch must stay on for that. Off, the link line
  says *Link to … open, but the amplifier does not answer: it is off
  (Power › On below wakes it), or the bridge is not connected to it*; the
  wake shows *Waking the amplifier…* and its readings come once it
  answers, within 15 s (else the result names the rear switch and the
  bridge). **Mode** (*Standby* / *Operate*; the
  question names the radio's power: the KPA500 gives its 500 W from about
  30 W, much more drive faults it), **Fan minimum** (− / +, 0 off to 6,
  at a tap and also while transmitting, as the KPA1500's) and **Clear
  fault**. A Flex gives the KPA500 no band data, so with Control on its
  band follows the radio's TX frequency: *Band: Following TX frequency →
  20m* under the controls; the change goes before you transmit, never
  while the radio transmits, and shows once the amplifier reads it back.
  The amplifier stays keyed by its KEY IN cable from the radio.

  ![The KPA500's controls](manual/kpa500-controls.jpg)

  The **KAT500** shows its **mode** (*AUTO*, *MANUAL* or *BYPASS*, or
  *TUNING* while it searches) beside its name, the link, a fault in red
  (*Tuner fault: No suitable tuning match*), its **SWR** (the last it
  measured: live on the bar while the radio transmits), the **SWR
  (last)** and **Bypass SWR** (without its network), the **Antenna** (ANT
  1-3), the **Network** (*In line* or *Bypassed*), the **Band**, the
  **Frequency** its memory is set for and the **Firmware**. A tuner
  turned off (with its own button, or from a program) answers only who it
  is: its badge then says **OFF** and the tab *The tuner is off* with how
  to turn it on, instead of readings.

  With **Control the tuner** on:
  - **Power** — *On* / *Off*, as the tuner's own power button and
    AetherSDR's ON / OFF (thanks Sergio Landoni LU7YS); off, it is the
    only control that works.
  - **Mode** — *Auto* (it recalls its stored match for the frequency and
    tunes by itself when the SWR is high), *Manual* (it keeps the present
    match and tunes only when asked) or *Bypass* (its network out of line,
    no tuning).
  - **Antenna** — *1*, *2* and *3*; one the tuner has not enabled on this
    band is dim.
  - **Network** — *In line* or *Bypass* (its bypass relays; in Auto the
    next tune or recall can put the network back in line).
  - **Tune** — its full-search tune: a KPA500 in OPERATE is put in
    STANDBY first (the carrier is never amplified), the radio's own ATU is
    bypassed (two tuners in line do not tune), the tuner is set to the TX
    frequency (its memory for it) and starts its search, and the radio
    sends its TUNE carrier at the TX tab's Tune power, which must be 10-100
    W (Elecraft: 20 W or more matches best). The button shows *Stop* and
    the seconds left; the carrier stops once the tuner says it is done,
    and the result shows (*The tuner tuned (SWR 1.05). Put the KPA500 in
    OPERATE when you are ready.*), or on a fault (*The tuner: No suitable
    tuning match.*), if the KPA500 reads OPERATE, when the radio sends
    more than 110 W, the link drops, on *Stop* or after 30 s (the search
    is then cancelled). Not in Bypass mode or while the tuner shows a
    fault.
  - *Clear fault* — clears the tuner's present fault.

  ![The KAT500's controls](manual/kat500-controls.jpg)

  Each change asks first and none works while the radio transmits (but the
  KPA500's Fan minimum); the tab shows a change once the device reads it
  back (*The amplifier has not shown the change in 3 s*, *The tuner did
  not show the change* if not).

  **KM3KM Mercury LUX** (asked by Dan Weite; Linux and Windows only,
  *experimental*): the amplifier's USB serial port on the computer running
  the app. The iPhone, iPad and Mac app and the Android app cannot open a
  serial port, so there the maker is not offered. Radio Setup › Amp › **KM3KM**: tap the
  port among the ones found (*/dev/ttyUSB0*, *COM11*; **Look again** after
  plugging it in) or type it, then **Read the amplifier** and, to change
  it, **Control the amplifier**. KM3KM publishes no protocol: this follows
  a capture of KM3KM's own Mercury LUX PC talking to an amplifier (thanks
  Rick N0VT), so close KM3KM's program first (a serial port has one user)
  and tell the developer what does not match.

  ![Radio Setup › Amp › KM3KM](manual/lux-setup.jpg)

  Controls › **Amp** then shows *KM3KM Mercury LUX* with its state
  (**OPERATE** / **STANDBY**), and while it transmits its forward and
  reflected power, SWR and current; the temperature, voltage, band segment
  (*30-20 m*, *6 m* ...) and antenna come with each change of its state.
  With Control on, **Mode** (*Standby* / *Operate*) and **Antenna** *1-3*
  change it, each asked first and none while the radio transmits; its tuner
  and a fault reset stay on the amplifier itself. Its readings can go on the
  four main meters (*Amp power*, *Amp SWR*, *Amp volts* ...), as the other
  amplifiers' can.

  ![Amp tab with a Mercury LUX](manual/lux-tab.jpg)

  **4O3A Power Genius XL and Tuner Genius XL.** A PGXL or TGXL connected to
  the radio shows on the Amp tab by itself: the radio reports it and relays
  its state, power, SWR and Operate / Standby. Over SmartLink its state and
  Operate / Standby come too, but at a station with both devices their power
  and SWR did not (January 2027): the meters are then empty. This device
  also reads it directly at its address (the PGXL's port 9008,
  the TGXL's 9010; on the same network or your VPN) for more. A line under
  each name says how it is read. The tuner comes first, then the
  amplifier (asked by Hanno Vogels DK3HV: the tuner is used far more).
  - **Tuner Genius XL**: its state (*OPERATE*, *BYPASS*, *STANDBY*,
    *TUNING*), forward power (0-100 W as for the amplifier, so a tune
    carrier reads) and SWR, **Mode** *Standby* / *Bypass* / *Operate*, **Tune** (it keys the radio for its tune carrier itself, and
    keys or holds its amplifier as its own utility says; *Stop tuning*
    ends it), the relays **C1**, **L** and **C2** a step at a time with − /
    +, on a 1x3 model **Antenna** 1-3, and on an SO2R model **Channel**
    *A* / *B* (the radio port its meters and Tune belong to, with each
    side's frequency); an alert such as *Tuned SWR 1.13:1*.
  - **Power Genius XL**: its state (*OPERATE*, *STANDBY*, *TRANSMIT A* /
    *B*, a fault), **Forward** (0-100 W, past 100 W 0-2000 W, red from
    1500), **SWR** (red from
    2.5, – below 5 W) and **Drive** (the radio's power into it, 0-100 W),
    current, supply (the PA's volts and the mains), PA and harmonic-load
    temperatures, the bands and bias of its ports A and B, an alert when it
    shows one; **Mode** *Standby* / *Operate* and **Fan** *Standard* /
    *Contest* / *Broadcast* (until the amplifier restarts).
  - **Antenna Genius** (at the address set in Radio Setup › Amp): each
    radio port's band, RX and TX antenna, *auto* or *manual*, *TX* while
    it transmits, *inhibited*; and the antennas the Antenna Genius allows
    on that band as buttons (one only for receive marked *(RX)*). A tap
    switches the port to it (asked first): receive, and transmit where the
    antenna may transmit on the band (else the TX antenna stays). Not
    while that port or the radio transmits. OksaSDR sends the Antenna
    Genius nothing else: it and a Tuner Genius keep their own antenna for
    each band.

  The buttons change a device only with **Control** on in Radio Setup ›
  Amp, and each change asks first (stopping a tune does not). A command
  the radio refuses says *The radio refused it:* with the radio's own
  words. Tune goes to the tuner over this device's own link when that is
  up, otherwise through the radio, and some radios do not pass it on
  (*code 0x50001000*): the note then says the link is down and to check
  that the tuner is on and its address in Radio Setup › Amp. A tuner the radio does not report, reached at its address alone,
  takes Standby / Bypass / Operate directly. The devices
  guard their own SWR, power and temperature, and the radio waits for the
  amplifier before it transmits; the tuner's relays and antenna switch wait
  while the radio transmits.

  ![The Amp tab with a Power Genius XL and a Tuner Genius XL](manual/tab-genius.jpg)

## 9. Radio Setup

**Setup** in the top row (on an iPhone: **⋯** → *Radio Setup*) holds the
radio's own settings — the ones a radio needs on first use, as in SmartSDR's
and the desktop AetherSDR's Radio Setup; every change to those is written to
the radio. It also holds this device's own settings that are changed
seldom: Logging, MIDI, the amplifiers' addresses, and since build 202
**App**, **Spots**, **FTx** and the first parts of **Transmit** (the PTT
key) and **Phone/CW** (the keying), moved there from the Controls tabs so
the tabs keep what is used while operating (the user's request). Each of
those tabs has one button to its place here (*Logbooks…*, *Keying…*,
*PTT key…*, *Theme, text size, band plan…*, *Spot sources…*, and the FTx
tab's settings button). The line under the tabs says whose settings each
tab holds.

![Radio Setup](manual/setup.jpg)

- **Radio** — callsign (what `{CALL}` sends), the radio's name in radio
  lists (letters, digits and . , / - only, as the radio takes it), **This
  station's name** (how this device shows in the radio's
  station list and to other stations, sent at once and on every connect;
  spaces become dashes), *Remote on* (SmartLink may power the radio on),
  muting the radio's own audio while remote, whether **multiFLEX** is on
  (several stations at once), **Connected stations** (every program on the
  radio; *Disconnect* ends another station's session after asking, which
  frees its slices), **Second radio** (since build 278: another FLEX of yours
  open beside this one, see [Two radios at once](#two-radios-at-once)), and
  the model, serial, firmware, region, address and
  options. **License**: the subscription, when it expires, the highest
  licensed SmartSDR version and the radio ID. **GPS** (a radio with GPS
  fitted): its status, satellites tracked and visible, grid, position,
  altitude, frequency error and UTC. **Restart the radio…** restarts it
  after asking: every station loses the radio for about a minute; over
  SmartLink, connect again by hand.
- **Transmit** — first this device's **PTT key** (*Learn* / *Clear*, see
  [the PTT key](#11-keyboard-and-apple-pencil); not used in CW) and
  **PTT button** (*Find* / *Forget*, a Bluetooth push-to-talk button, the
  same place), then the
  radio's: maximum power, TX delay, transmit timeout (0 = off) and the
  TUNE signal (single or two tone). On a FLEX-8000 or Aurora, **APD**: the
  sampler port for each TX antenna that has a choice (*INTERNAL*, sampled
  inside the radio, or *RX_A*, *RX_B*, *XVTA*, *XVTB* for a coupled sample
  of an external amplifier's output) and the **Equalizer** *Reset*. Then what an amplifier, a sequencer or
  a preamp needs, as in SmartSDR's Radio Setup (so no other program is
  needed), kept in the radio's TX profile (its name is shown):
  - **Keying outputs: delay after PTT** — *RCA TX1*, *RCA TX2*, *RCA TX3*
    and *ACC TX* (the accessory connector's TX): how long after PTT each
    output closes, in ms. The radio's signal waits for **TX delay**, so set
    the amplifier's output early enough for its relays (about 20 ms): for
    example TX1 20 ms and TX delay 30 ms.
  - **TX REQ inputs** — *RCA TX REQ* and *ACC TX REQ*: a footswitch or
    sequencer there keys the radio on the bands where the input is on.
    *Active low* (a contact to ground transmits) is the usual; *Active high*
    asks first, as an open input then keys the radio. **PTT mic override**
    (a radio with SmartSDR 4.3 or later): on, a hardware PTT (the RCA PTT,
    ACC or the mic jack) sends the analog mic whatever the TX source.
  - **Inhibit during TUNE (this device)** — *RCA TX1*, *TX2*, *TX3*, *ACC
    TX*: the outputs held open while TUNE or the ATU transmits, so tuning
    at low power does not key the amplifier. Only the outputs TUNE itself
    turned off close again after: one that was off on the band stays off,
    and an output you change in the TX band settings during TUNE is left as
    you set it. This device's setting (as the desktop's), not the radio's.
  - **TX band settings** — pick a band (the one the radio is on is
    picked first), then for that band: **RF power** and **Tune power** (%),
    which outputs close there (**RCA TX1 / TX2 / TX3**, **ACC TX**: e.g.
    the amplifier's PTT only on the bands it covers), the **TX REQ inputs**
    that work there, **PTT inhibit** (no transmitting on that band) and
    **Hardware ALC** (the amplifier's ALC at the ALC jack). Turning a TX
    REQ input on while it is set active high asks first. On a radio with
    SmartSDR 4.3 or later, **RCA TX1-3 held off during TUNE (the radio's
    own)**: the radio itself keeps the RCA outputs open while it tunes on
    that band, kept in the radio for every program (SmartSDR 4.3.19 shows
    the same setting as *Tune Supp* in its TX Band Settings). It works alongside
    *Inhibit during TUNE* above; either alone is enough. It is shown only
    when the radio reports it.

  ![Radio Setup › Transmit: the PTT key first](manual/setup-transmit.jpg)
  ![Radio Setup › Transmit: the TX band settings](manual/setup-txband.jpg)
- **Phone/CW** — first this device's CW keying: **Key** (*Straight key* or
  *Paddles*) and **Paddles on a keyboard** (*Off*, *Ctrl*, *Alt ⌥*, *[ ]*,
  see [KEY](#7-transmitting-ptt-key-and-tune)); then the radio's: the CW
  keyer's break-in delay, iambic mode (off, A, B) and swapped paddles, the
  **CW sideband** (*CWU*, upper, as usual, or *CWL*, lower) and **CWX text
  at the keyer's speed** (CW memories and typed CW at the radio's keyer
  speed); the microphone bias and boost (the radio's own microphone
  inputs; this device's microphone gain is the TX tab's Mic level), and
  **Mic level meter in receive too**. **RTTY**: the
  radio's default RTTY mark (2125 Hz as usual), the mark a new RTTY slice
  starts with.

  ![Radio Setup › Phone/CW: the keying first](manual/setup-phonecw.jpg)
- **Audio** — the radio's line out and headphone levels and muting, and on
  a model with a front speaker (an M model) muting that speaker. On a Linux
  computer also **This computer's audio**: the **Speaker** and
  **Microphone** the app uses there, *System default* (the desktop's own
  choice) or one of the devices listed; an iPhone, iPad, Mac or Android
  device routes its audio itself. With *System default* the sound and the
  microphone follow the desktop's default when it changes while the app
  runs (a Bluetooth speaker switched on later, for example; since build
  245 / Linux beta 137); a device chosen here stays. At the top of
  the page **Live translation** (since 1.1 (285)): the original words too,
  words while they are spoken, 2, 3 or 5 lines, the text's colours and the
  **Languages** with **Download** and **Remove** ([Live
  translation](#live-translation)).
- **RX** — what the radio's receiver is set to, as SmartSDR's Receive and
  Filters pages:
  - **Frequency calibration** — the radio measures a steady carrier of known
    frequency and sets its own frequency offset from it. Enter the carrier's
    frequency (MHz: a GPS-locked source, or a time station such as WWV on
    10 or 15 MHz, strong and in the clear) and press **Calibrate**: it asks
    first, says the offset now, then shows *Calibrating…* and the result in
    ppb. If the radio refuses, the old offset is put back; if it reports no
    end in 20 s, the page says what the offset was, to enter it back.
    **Frequency offset** sets the offset by hand (parts per billion).
  - **10 MHz reference** — the radio's frequency reference: *Auto*, *TCXO*,
    *GPSDO* (with one fitted) or an *External* 10 MHz input. A change asks
    first: on an input with no signal the radio unlocks and drifts. Below it
    the source in use and whether the radio is locked.
  - **Binaural receive** — on or off, as the radio reports it.
  - **Filters: low latency 0 … 3 sharp** — the radio's filter sharpness for
    *Voice*, *CW* and *Digital*: 0 the least delay, 3 the sharpest skirts,
    or *Auto* (the radio chooses). **Low-latency digital filters** (for
    PACTOR and the like) shows as the radio reports it.
  - **Antenna names** (since build 275) — your own name for each antenna
    port, for example *Yagi* for ANT1 (thanks Stephen K7CB). The main screen
    shows the name (a name of more than six characters is shortened), and the
    lists of the RX and TX antenna show the name with its port: *Yagi (ANT1)*.
    A name can have 16 characters; an empty field gives the port its own name
    back. The names are kept on this device, for this radio: write them on
    each device you use. The radio itself still works with ANT1, ANT2 and the
    rest.
  - **KiwiSDR receivers** — the KiwiSDR receivers this device can use as a
    slice's receive antenna: **Name**, **Address:port**, **Add**, **Remove**
    and **Find receivers…** (see [Listening through a
    KiwiSDR](#listening-through-a-kiwisdr)).
  - **Other FLEX radios** (since build 277) — other FlexRadios of yours as a
    slice's receive antenna: **Add a radio…** and **Remove** (see [Listening
    through another FLEX of yours](#listening-through-another-flex-of-yours)).

  ![Radio Setup › RX](manual/setup-rx.jpg)

  FLEX firmware 4.3 refuses the commands that change multiFLEX, binaural
  receive and the low-latency digital filters ("could not parse"), so the
  app shows them as the radio reports them.
- **Network** — the radio's address as it reports it (IP address, netmask,
  gateway, MAC), and how it gets one: **DHCP**, or **Static** with the IP
  address, netmask and gateway and **Apply the static address…**. Either
  change asks first: the radio restarts with it (every station loses it for
  about a minute), so connect again at the new address. A wrong static
  address can leave the radio out of reach until it is set back at the
  radio. **Private addresses only** shows whether the radio takes stations
  only from private network addresses. Then the network MTU: the largest
  packet the radio sends the app (1450 by default, as in SmartSDR and the
  desktop). Lower it if the waterfall or audio break up over a VPN or
  tunnel; over Tailscale at most 1200 is used.
- **XVTR** — the radio's transverters, as the desktop's XVTR tab: *Add
  transverter* creates one; for each, its name (shown on the band buttons),
  RF frequency (the band, MHz), IF frequency (the radio's, MHz; LO = RF −
  IF is shown), LO error (MHz, for the converter's offset), RX gain (dB),
  max power (dBm of drive to the transverter at its IF, kept within what the
  radio allows) and *Receive only*; *Remove* deletes it. The radio says when
  a transverter is valid.
- **Amp** — **Drive limit (club station)** at its top (since build 256; asked in FlexRadio Enthusiasts by Kari Gustafsson SM0HRP: club members drove a legal-limit amplifier with full power): a limit in watts for each band, 160 to 6 m, and one for FT8 / RTTY (DIGU, DIGL, RTTY; the lower of the two applies), changed only after the **admin PIN** (*Set PIN…* the first time, at least 4 digits; then *Unlock…*, and *Lock* or a restart locks it again; *Change PIN…* while unlocked). With **Drive limit** on and an amplifier in Operate (Power Genius XL, KPA1500, KPA500, RF2K-S): this device's RF and tune power stay at or under the band's limit, the radio's own **Max power** is set to it so the radio holds every client on it to the limit, and both go back as they were when the amplifier leaves Operate (*Holding 20m at 15 W* shows meanwhile). If another client raises the radio's Max power over the limit, or the radio's forward power reads well over it while transmitting, this device's transmission stops and the amplifier goes to **Standby**, with the reason under the limit (the amplifier's Control must be on). It works while OksaSDR is connected, e.g. on the club's PC or a tablet by the radio.
  **Standby at Disconnect** below it (off by default; since build 254, thanks Larry Averbeck W9FLA): on, Disconnect sets the amplifier and the tuner (Power Genius XL, Tuner Genius XL, KPA1500, KPA500, RF2K-S) to Standby first, with their Control on; closing the app without Disconnect may not reach them. Not a setting of the radio: the amplifier this device reads
  for the [Amp tab](#8-controls) and the meters, kept on this device.
  First **Manufacturer**: tap **4O3A** (Power Genius XL, Tuner Genius XL,
  Antenna Genius), **Elecraft** (KPA1500, KPA500, KAT500) or **RF-KIT** (RF2K-S) to show
  its devices; tap again to hide them. A maker whose device is set up reads
  *· in use*, always shows and comes first. More makers are planned (SPE).
  **Elecraft KPA1500**: its **Address** (the amplifier's IP address or
  host name, `:port` after it when not 1500) with *Save*; **Read the
  amplifier** on or off; **Control the amplifier** on or off (off until
  you turn it on: then nothing that changes the amplifier is ever sent;
  on: the Amp tab's Mode, Antenna, ATU, Tune, Fan minimum and Clear fault,
  each but Fan minimum asking first, over the amplifier's one TCP
  connection); the link's state
  (*Connected: KPA1500, firmware 03.08. Control link connected.*);
  *Forget the amplifier* removes it, the Amp tab and Control. As for the
  RF2K-S, this device reaches it directly (the same network or your VPN),
  not through the radio and not over SmartLink.
  **Elecraft KPA500** and **Elecraft KAT500**: each its **Address**, the
  address and port of its raw TCP serial bridge at the station (e.g.
  *192.168.1.194:2000* for the amplifier and *:2001* for the tuner; a
  bridge has no port of its own, so the port is always given), with
  *Save*; **Read the amplifier** / **Read the tuner** on or off; **Control
  the amplifier** / **Control the tuner** on or off (off until you turn it
  on: then nothing that changes the device is ever sent, and the KPA500's
  band does not follow the radio); the link's state (*Connected: KPA500,
  firmware 01.54.*); *Forget the amplifier* / *Forget the tuner*. The
  bridge serves one program at a time: the app reads them while it is on
  the screen and connected to a radio, and lets go otherwise.

  ![Radio Setup › Amp: the KPA500 and KAT500](manual/setup-elecraft.jpg)

  **RF-KIT RF2K-S**: its **Address** (the IP address or host name of the
  amplifier's network port, `:port` after it when not 8080) with *Save*;
  **Read the amplifier** on or off; **Control the amplifier** on or off
  (off until you turn it on: then nothing that changes the amplifier is
  ever sent; on: the Amp tab's Mode, Antenna, Reset error and Tune, each
  asking first); the link's state; *Forget the amplifier* removes it, the Amp tab
  and Control (a new address starts read only). This device reaches the
  amplifier directly: on the same network, or over your VPN when away —
  not through the radio, and not over SmartLink.
  The RF2K-S picks its band itself, from what its INTERFACE menu sets
  (the Amp tab's **Interface** shows which): *UNIV* measures the drive's
  frequency, no cable; *CAT* takes the radio's frequency before you
  transmit, through its CAT USB port (FlexRadio is among its makes). For
  CAT with a FLEX: a USB-A to USB-A null-modem cable with FTDI chips at
  both ends from one of the radio's USB ports to the amplifier's (a FLEX
  user reports FTDI's USB-NMC-2.5M working), set in [Radio Setup ›
  USB](#9-radio-setup): **Type** *CAT*, **Frequency from** *TX slice*,
  **auto report** on, and a speed; in the amplifier's CAT setup choose
  FlexRadio and the same speed. No SmartSDR is needed for either.
  **4O3A Power Genius XL** and **Tuner Genius XL**: each one's state (found
  by the radio and read directly at its address, read directly at an
  address you set, or through the radio only),
  **Control the amplifier / tuner** (off until you turn it on; the buttons
  it allows are on **Controls › Amp**: Standby / Operate and the fan, the
  tuner's Standby / Bypass / Operate, Tune, relays and antenna), the
  **Address** — the device's own address, not the radio's: the radio
  reports it (it shows in the empty field); enter one when the radio
  reports none or your VPN shows the device at another address, and
  *Use the address the radio reports* (or *Clear the address*) goes back —
  and **Remote code** when the device asks for one: the device's
  *Authorization code* (set in its utility's Network settings), asked when
  this device reaches it from outside its own network (a VPN or the
  internet; until then it works through the radio only; kept in this device's secure store once the
  device has accepted it). Away from home the device is reached over a VPN
  that routes your station's network, e.g. WireGuard or a Tailscale subnet
  router (a PC, Raspberry Pi or Apple TV at the station sharing its
  network), or, as FlexRadio's guide to remote Genius devices, without a
  VPN: TCP port 9008 (PGXL) or 9010 (TGXL) forwarded to the device in the
  station's router, the station's public address or DDNS name entered as
  the Address, and the Remote code set (the device then asks for it).
  SmartLink carries only what the radio relays: the state and Operate /
  Standby, the power and SWR not at every station.
  **4O3A Antenna Genius**: the radio does not report one, so it is read
  at the **Address** set here (its own, TCP 9007; on the station's network
  or a VPN), with its state, name and version; **Control the antenna
  switch** (off until turned on: the Amp tab's antenna buttons) and its
  **Remote code** when it asks, as for the PGXL and TGXL.
  **Rotator** (since build 279): how each of up to four antenna rotators is
  reached, and its address and name ([Turning the
  antenna](#turning-the-antenna-a-rotator)).

  ![Radio Setup › Amp](manual/setup-amp.jpg)
- **USB** — USB-serial (FTDI) cables in the radio's USB ports, as
  SmartSDR's *USB Cables*: they give an amplifier, a tuner or an antenna
  switch the frequency or the band without a computer. A cable shows once
  plugged into the radio (one it remembers but is unplugged says so;
  *Forget this cable* drops its settings after asking). For each: its
  **Name**, **Enabled**, and its **Type**:
  - **CAT** — the frequency as CAT text (e.g. to an ACOM or SPE amplifier):
    **Frequency from** (none, the TX pan, the TX slice, the active slice,
    a transmit or receive antenna, or a slice by letter), **auto report**
    (sent as it changes, not only when asked), and the serial port:
    speed, data bits, parity, stop bits, flow control, as the amplifier
    wants them.
  - **BCD** — the band as BCD lines (HF, VHF or both), active high or low,
    for an amplifier's or antenna switch's band input.
  - **Bit** — eight lines (*Bit 0-7*), each on for a band or a frequency
    range, active high or low, from a source as above, and if wanted only
    while transmitting, with a PTT delay and a TX delay (ms): e.g. an
    antenna relay per band.
  - **LDPA** — a FlexRadio 2 m / 4 m LDPA amplifier: its band and preamp.
  - **Pass** (passthrough) — a serial port through the radio, with its
    port settings.

  The radio keeps these settings; it answers each change with an OK
  rather than a status, so the page shows a change once the radio has
  taken it.

  ![Radio Setup › USB](manual/setup-usb.jpg)

- **Logging** — not a setting of the radio: where this device logs each
  QSO besides its own log, the accounts for it, and contacts to import
  (the ADIF import, the station and the QRZ.com account, Wavelog /
  Cloudlog, the QRZ.com Logbook, the shared ADIF file, Logger32 and the
  logging program, as described under [Controls › Log](#8-controls)), and
  at the top **Share the log (ADIF)** with the log file's place (from the
  Log tab since build 202). **Logs** (since build 225 / Android beta 125,
  shown once the Log tab's **New log…** has filed a log away): the log in
  use with its name and count, and under it each filed log with
  **Share** (the share sheet with it as an `.adi` file) and **Open**
  (it becomes the log in use again, and the one in use is filed in its
  place, so nothing is lost). The files are in a *Logs* folder beside the
  log file (on iPhone and iPad in Files › On My iPhone / iPad ›
  OksaSDR › Logs). **After logging** (since build 206):
  *Keyboard away* (the default) takes the keyboard from the call field
  after Log (Enter, or the on-screen keyboard's Done, logs; on Android it
  was Next, a Tab into the next field, until beta 117), so Space is PTT again; *Back to the call* keeps the cursor
  there for a run by keyboard (Esc or a tap outside the field gives
  Space back to PTT). The Log tab's **Logbooks…** opens this tab.
  **Contest** (since build 245): **Contest mode** *Off* / *On*, in every
  mode (CW, phone, RTTY, PSK, FT8 / FT4). Start the contest in a log of
  its own (the Log tab's **New log…**), then set the **Contest** (its
  Cabrillo name, e.g. *CQ-WW-CW*), the **Exchange sent** (`{NR}` is the
  serial number, as in the CW memories and macros, or a fixed exchange
  such as a zone, *14*), **Dupes** *Per band* or *Per band and mode*, and
  **Report in the exchange** *Yes* / *No* (*No* for contests without an
  RST, such as CWT or Field Day: the RST fields go and Cabrillo leaves
  them out). While it is on, the Log tab's Sent / Rcvd row holds the
  exchange fields (**Exch** sent and received); each contact logs the
  contest's name and both exchanges (ADIF CONTEST_ID, STX / STX_STRING,
  SRX / SRX_STRING) and `{NR}` counts up; a dupe counts only in the log
  in use, so contacts read back from Wavelog, QRZ.com or the shared file
  make no false dupes. **Share the log in use as Cabrillo…** makes the
  contest's Cabrillo 3.0 file to send to the contest's robot.

  ![Setup › Logging: Contest](manual/setup-contest.jpg)

  ![Setup › Logging](manual/setup-logging.jpg)
- **MIDI/Keys** (*MIDI* until build 253; the same list takes a keyboard key for each function, see [Own keys](#11-keyboard-and-apple-pencil)) — not a setting of the radio: a MIDI controller as a VFO knob
  and buttons on this device, such as Lynovation's **CTR2-MIDI** (asked by
  Hanno Vogels DK3HV and Michael Walker). On an iPhone, iPad, Mac,
  Android (since beta 93), Linux and Windows.
  - **Controller**: the MIDI devices this device sees; tap one to use it
    (tap it again to let it go). A Bluetooth controller is paired first:
    on an iPhone or iPad with **Pair a Bluetooth MIDI controller…** (iOS's
    own sheet: tap the controller, then *Done*), on a Mac in Audio MIDI
    Setup. Android has no pairing screen for Bluetooth MIDI, so there the
    same button makes the app search for 15 s (*Searching for Bluetooth
    MIDI controllers…*): switch the controller on, it joins the list, then
    tap it. The first search asks for *Nearby devices* (Android 12 and
    later; *Location* before it, which Android needs for a Bluetooth
    search); allow it and tap the button again. A Bluetooth controller
    used once is opened again by itself later, without a search. A USB
    controller shows when plugged in (USB-C, or a USB OTG adapter). **Connect to it by
    itself** opens the last one used whenever it is there (the CTR2 once
    it is switched on). **Last message** shows what the controller sent,
    e.g. *CC 100 = 65, channel 1*. The app's log also gets the VFO knob's
    first messages and steps of each turn, so a log sent with **Log ›
    Send to the developer** tells how a controller's knob is read. A knob
    learned for the VFO that sends a position (0-127, a count a click, as
    a CTR2's knob does in its modes 1-3) instead of turns is named in
    orange under Last message (*The VFO knob sends a position…*) and does
    not tune: on a CTR2, long-press the knob until its yellow LEDs are off
    (its Home mode, CC 100), then Learn the VFO knob again (thanks Hanno
    Vogels DK3HV).
  - **Functions**: tap **Learn** by a function, then turn or press the
    control on the controller; a knob learned for the **VFO knob** tunes
    by the tuning step. Since build 255 the functions also have **VFO knob,
    slice A** to **D**: a knob learned for one tunes that slice by the
    tuning step whether it is the active slice or not (a DJ controller's two
    jogs on slices A and B; asked by Juan Carlos EA5WA). Learn ends at the
    control's first message; keep turning and it tunes from there. Since
    build 256 the rest of the turn that did the Learn is not tuned in one
    jump when the app was busy saving it (Juan Carlos EA5WA's log: one jump
    of 243 kHz). One jog tick is one tuning step: with a DJ jog, which sends
    many ticks a turn, a small step (10 or 50 Hz) feels like a VFO knob.
    Since build 258 the view of a slice that is not the active one follows
    it near its edge as the active slice's does, so the slice tuned by its
    own knob stays in sight. A control another function already has is not
    taken over silently (thanks Rich Yost N2RY): the row names it (*Ch 1
    CC #100 is already the VFO knob's.*) and nothing changes until you tap
    **Replace** (it moves to this function) or **Learn again** (the other
    keeps it; move another control). **×** clears one, **Clear all** every
    one.
    **Import a map…** takes the controller's map for SmartSDR for iOS /
    macOS (*.map*, as Lynovation ships for the CTR2) or an AetherSDR
    profile (*.xml*) and replaces the functions; the result names what has
    no function here. The functions: the VFO knob, step larger / smaller,
    tune down / up a step (one click of the VFO knob, for keys; since
    build 233 / Android beta 130), up / down 1 MHz, zoom in / out, split, band up / down and each band,
    mode next / previous and each mode, filter wider / narrower, slice
    volume, mute, AGC-T, NB, NR, ANF, and since build 251 / Android and Linux beta 143 the DSP
    list's other kinds: NRL, NRS, RNN, NRF, ANFL, ANFT, APF, WNB and BC
    (asked by Peter W2JV; a kind your radio or the mode does not offer,
    such as RNN on a FLEX-6000 or BC in a data mode, leaves the button
    doing nothing, as the list leaves it out or dims it), RF power, CW speed, MOX, TUNE, ATU,
    Tuner Genius XL Tune, PTT (hold), the CW paddles (dit, dah) and the
    straight key; and under
    **Macros** **F1**–**F12** and **Stop (Esc)** (asked by Christoph
    Steinert DM5HF). F1–F12 do what a keyboard's F-keys do: in a voice
    mode they play the voice keyer's recordings (a press while one plays
    stops it), in CW they send the CW memories M1–M12, in RTTY and PSK the
    Digi tab's macros F1–F8. Stop ends any of them, as Esc. TUNE is the
    radio's tune carrier (on, then off with the next press) and ATU the
    radio's own tuner; **Tuner Genius XL Tune** starts the Tuner Genius XL's
    own tune cycle, as its Tune on the Amp tab without the question, and a
    press while it tunes stops it (asked by Hanno Vogels DK3HV). PTT (hold)
    transmits only while the button is held; MOX stays on until the next
    press.
    Since build 257 the list also has the knobs and faders of a DJ
    controller's decks (asked by Juan Carlos EA5WA), for any MIDI
    controller: **Filter width (knob)** steps through the mode's filter
    widths from the narrowest to the widest over the knob's travel, **RIT
    (knob, centre off)** sets RIT in 20 Hz steps (about ±1.3 kHz, off at
    the centre), **Slice A**–**D volume**, **Filter width, slice A**–**D**
    and **RIT, slice A**–**D** work one slice each whether it is active or
    not, and **PROC on / off**, **PROC level, next** and **MON on / off**
    the transmit processor and the monitor. Since build 258 **Select slice
    A**–**D** makes that slice the active one, as a tap on its button does,
    and **Crossfader A ↔ B** moves the sound between slices A and B (asked
    by Juan Carlos EA5WA): in the middle both play at their own volume;
    toward the left slice B fades out and is muted at the end, toward the
    right slice A. Each slice keeps its own volume (its fader, or the
    volume set in the app) and plays at it again in the middle, and a slice
    you muted yourself stays muted.
    **Starlight map** (since build 257; shown beside **Clear all** when a
    Hercules DJControl Starlight is the controller) learns the whole
    controller at once, after asking, in place of the functions learned
    before: each deck works its own slice (the left deck slice A, the right
    deck slice B: the jog tunes it, the fader and knobs set its volume,
    filter width and RIT), the left deck's buttons are MOX, TUNE and PROC
    and the right deck's PROC level, each deck's headphones button selects
    its slice and the crossfader moves the sound between slices A and B
    (both since build 258), and the pads change the mode, the
    filter, the zoom and the step and play the macros F1–F8. SHIFT gives the
    same controls, so with SHIFT held the jog tunes on every tick.
  - **Transmit from the controller** is **Off** until turned on (it asks
    first). While off, the controller's PTT, MOX, TUNE, ATU, Tuner Genius XL
    Tune, CW paddles and F1–F12 do nothing, so an accidental press does not key
    the radio. A transmission
    the controller started ends when the controller goes (switched off or
    out of range). The app's own rules apply: PTT is for voice, as the PTT
    button. The same switch covers the Ulanzi Dial.
  - **Ulanzi Dial** (the D100H, a Bluetooth keyboard; asked by Christoph
    Steinert DM5HF): pair it in the device's Bluetooth settings as a
    keyboard, then turn **Ulanzi Dial** on here. It is then one more
    controller for **Learn**: tap Learn by a function and press a key of
    the dial, or turn its knob for the VFO knob or a level (slice volume,
    AGC-T, RF power, CW speed, a step a click). Until you learn otherwise
    the knob tunes by the step and its press is *Step larger*, and the top
    keys ⏮ / ⏭ tune down / up a step and ⏯ is **MOX** (since build 233 /
    Android beta 130; a dial learned before gets them once where the key
    and the function are free). MOX transmits only with **Transmit from
    the controller** on. A key held for **PTT (hold)**, a paddle or the
    straight key is let go when the dial goes. **Last message** names the
    dial's control (*Dial Ctrl+V*), and a learn says what it did (*Dial
    Ctrl+C runs PTT (hold).*, or which function it was taken from).
    - On **Android** every control reaches the app while it is on the
      screen: the knob, its press, the three top keys (*Dial ⏮*, *⏯*,
      *⏭*), the four side keys (*Dial Ctrl+V*, *Ctrl+C*, *Ctrl+Y*,
      *Ctrl+Z*) and Mode Cycle. The dial is told apart from the phone's own
      volume buttons, a headset and other keyboards, which keep theirs; the
      line names it when connected (*Connected: Ulanzi Dial Keyboard.*).
      Away from the screen the dial's keys are the phone's again.
    - On an **iPad or iPhone** the four side keys come, and since build
      231 the three top keys too, as the system's media keys, while
      OksaSDR is on the screen and plays receive (asked by the developer's
      own iPad). A top key is a press without a hold, so it cannot be
      **PTT (hold)**; and iOS does not tell a headset's play / pause
      from the dial's ⏯, so with ⏯ as MOX a tap on such a headset keys
      too (with Transmit from the controller on): learn ⏯ another
      function if you use one. The knob and its press stay the iPad's
      volume and mute (iPadOS keeps them). While the dial is on, Control
      is its keys' (not a CW paddle), and Control+V, C, Y or Z from
      another keyboard counts as the dial too.
    - On **Linux** (the AppImage; since Linux beta 136) every control
      reaches the app as on Android, read straight from the dial, and the
      app takes the dial for itself while the switch is on, so the knob no
      longer turns the desktop's volume nor the side keys paste. Linux
      lets a program read the dial only with a udev rule: once, install
      [70-ulanzi-dial.rules](https://github.com/OH6OKSA/OksaSDR/blob/mobile/oksasdr/packaging/linux/70-ulanzi-dial.rules)
      (`sudo cp 70-ulanzi-dial.rules /etc/udev/rules.d/`, then
      `sudo udevadm control --reload` and `sudo udevadm trigger`) and turn
      the dial off and on. Without it the line says the dial is paired but
      cannot be read. The desktop AetherSDR takes the dial the same way, so
      only one of them can have it at a time.
    - On a **Mac** use Ulanzi Studio to give the dial the app's keys
      (below); the switch is not shown there.
  - **FlexControl** (the FlexRadio knob on USB; Windows and Linux, since
    build 271; asked by Vel Tins DJ3CW): it is a USB serial device, not
    MIDI, so it has its own place under the Ulanzi Dial. Tap its port among
    the ones found (Windows: a COM port; Linux: */dev/ttyACM0* or
    */dev/ttyUSB0*; **Look again** after plugging it in); the chosen one
    again lets it go. The line under the ports says *Open on COM5.*, or why
    it was not opened (most often SmartSDR or the desktop AetherSDR has it:
    a serial port has one program at a time); it is tried again every few
    seconds. Until you learn otherwise the knob tunes by the step and its
    press is *Step larger*; **Learn** by a function, then turn the knob (the
    VFO knob or a level) or press a button: each of the three buttons and
    the knob's press counts as three controls, a tap, a double tap and a
    hold (*FlexControl 2 (double tap)*). The buttons send a press without a
    hold, so **PTT (hold)**, the paddles and the straight key are not
    learned for them: learn **MOX**, which keys only with **Transmit from
    the controller** on and ends when the FlexControl goes. **Reverse the
    knob** turns its direction around. On Linux the port needs the user
    in the *dialout* group (or *uucp*, by the distribution).

  ![Radio Setup › MIDI/Keys](manual/setup-midi.jpg)
- **App** — not a setting of the radio: how this app looks and behaves on
  this device (from the View tab since build 202; its **Theme, text size,
  band plan…** opens this tab): **Radio skin** (*Simple* or *Real 3D*, see [Radio skin](#radio-skin-simple-or-real-3d)), **Theme** (*Dark*, *Light* or *Auto*, see
  [Light theme](#light-theme)), **Text size** (*System* follows the system's text size —
  iOS Settings › Display & Brightness › Text Size, Android's font size —
  or a fixed *100 % / 115 % / 130 %*; the panels', dialogs' and setup
  pages' text grows, the operating screen's dense controls and the
  buttons keep their size so they still fit; the app stops at 135 %;
  a 13" iPad, a Mac window or an external display shows larger type
  throughout; an iPhone with Display Zoom set to *Larger Text* gets the
  whole app, scaled to its screen)), **Zoom
  buttons** (*Left* or *Right*: the display's corner buttons), on a tablet,
  an iPad, a Mac or Linux **Mouse wheel** (*Normal* or *Reversed*: which
  way a mouse wheel or a trackball's ring tunes on the display, one step a
  notch; zooming with Ctrl or Cmd held stays as it is; since build 250 /
  Android and Linux beta 142, Joe N9VX's request), **Distances**
  (*km* or *mi*: every distance the app shows, the FT8 / FT4 decodes,
  FreeDV Reporter's stations, the Log tab's call card and who heard you on
  the Spots tab; until you choose, your device's region decides, miles in
  the US; since build 250 / Android and Linux beta 142, Sloan Davis's request), on a phone
  **PTT** (*Left*, *Wide*, *Right* or *Hidden*: see
  [Transmitting](#7-transmitting-ptt-key-and-tune)), **At start** (*Radio
  list* or *Last radio*: see [Connecting](#1-connecting)), **Band buttons** (the bands lit show on the band row and in an own layout's Bands block, the others give them their room; the **Band** button's list keeps every band; since build 254, thanks Ian Gilchrist VK1HF), **Band plan**
  (the strip at the foot of the spectrum: *Off*, *ARRL (US)*, *IARU Region
  1 / 2 / 3*, *RAC (Canada)*, *SSA (Sweden)* or *WIA (Australia)*: the
  WIA's Australian Amateur Radio Band Plan 2026 on 160–6 m, 2 m and 70 cm,
  with its centres of activity as spots, since build 255, asked by Ian
  Gilchrist VK1HF; the licence classes are not marked yet), **Band plan lock (mode)**
  (see [Band plan lock](#band-plan-lock)), **Felt taps (phones)** (see
  *Felt taps*), **Hints** (*Show again*), where there is a mouse **Explain
  what the mouse rests on** (since build 279, see [What does this
  do](#what-does-this-do)), on Android, Linux and Windows
  **New versions** (see [Android](#13-android)) and **Usage summary** (since build 249,
  asked by Ian Gilchrist VK1HF): *Off* by default; *On*, the app counts on
  this device how you use it (app starts, connections over the home
  network or SmartLink, minutes connected and in each mode, FT8 / FT4 and
  RADE, QSOs logged per mode, the radio's model; never your call,
  frequencies or the radio's serial) and shows the summary in full under
  the switch. **Send to the developer** opens your mail app with it, so
  you decide whether it goes; **Share** (since build 255) hands it to any
  app instead, such as the Gmail app or Messages; **Clear** empties it.

  ![Radio Setup › App](manual/setup-app.jpg)
- **Spots** — where this device reads spots from and puts them on the
  radio, so every program on it shows them (the Spots tab's **Spot
  sources…** opens this tab). What the display shows is chosen on the
  Spots tab (*Spots shown*). A spot whose call the radio already has
  within 1 kHz, from any source or program, is not added again (since
  build 204, the user: no duplicates from many places).
  - **DX cluster** — tap to connect, again to disconnect. Set the server and
    port (default dxc.nc7j.com 7300) and the callsign it logs in with (the
    radio's own when left empty); **Auto** connects whenever the radio
    does. Its spots go to the radio, so SmartSDR and every other program
    on it show them too; they expire after 30 minutes. The line under the
    button tells whether it is on: green *Connected to … as …* with the
    spots so far and the latest one's time (UTC), *Connecting…*, or red
    with the reason when it could not connect. The same callsign from two
    devices: a cluster lets one on at a time, and each knocks the other
    off; the app then waits longer between tries and says so. Give each
    device its own SSID in the callsign, e.g. *OH6OKSA-2*. Right after
    this device moves to another network (Wi-Fi to the mobile network or
    back) the cluster may still hold its login from the network before
    and refuse the new one, for many minutes on some clusters (each
    network change leaving another old login): the line says so as long as
    the refusals go on, and the app gets on by itself once the cluster lets
    the old login go. To get on at once, give this device its own SSID in
    the callsign, e.g. *OH6OKSA-2*. A cluster may also refuse a callsign
    for some minutes after many logins in a short time: the line then
    tells the time, and the app makes the next login after it. The
    cluster stays connected while the app reconnects to the radio by
    itself (since build 272).
  - **Park spots** (asked by Robin Bishop G5OUT) — **POTA** and **WWFF**
    each bring in the activators on the air now, from pota.app and
    wwff.co, read once a minute while a radio is connected. Like the
    cluster's, the spots go to the radio (POTA's yellow, WWFF's green),
    with the park's reference, name and mode as the comment, and go when
    the activation's spot runs out (POTA's own time, WWFF's after 30
    minutes). Tap one to tune to it; the Log tab then offers the call,
    and its button also fills **Their park** (POTA or WWFF with the
    reference). A cluster spot of an activator the lists hold gives the
    park the same way. The line under the buttons tells how many each
    list holds now and when it was read (*Listed now (07:12 UTC): POTA 15,
    WWFF 2.*), or why a list could not be read. Both lists are public and
    want no account; switched off, the spots already on the radio stay
    until they run out. SOTA is not there: its spot interface wants its
    approval first.
    **Parks you have not hunted** (since build 236; asked by Tyler
    K0OTC): an activator's spot in a park you have not hunted shows its
    tag filled in the spot's colour (the others keep the dark tag, or the
    background their program gave them), and
    an alert of *New park* can call it out (*Alert* below). The parks you have
    hunted come from your log and logbooks (*Their park*; Wavelog's and
    QRZ.com's POTA_REF, WWFF_REF and SIG_INFO too, so build 236 reads
    them whole once) and from pota.app: on pota.app open *My Stats*,
    download *My Hunted Parks* (a CSV file of every park you have hunted)
    and tap **Import Hunted Parks (CSV)** under Park spots (since build
    237, thanks Tyler K0OTC: all of them at once, 12,470 parks in his
    file). Import it again after a new download; it takes the place of the
    list read before. The line above the button tells how many parks count
    and from where (*Parks hunted: 12470. pota.app's Hunted Parks: 12470
    parks (imported …)*); **Forget** drops what was read from pota.app.
    It stays on this device. (The file of the parks you *activated* has
    the same look and is refused: those parks were not hunted.)

    ![Setup › Spots › Park spots](manual/park-spots.jpg)

  - **Spot colours** (GitHub #33; by TnxQSO): what the colours of the
    spots on the display tell. **By source** (the default): where a spot
    came from, the cluster's tan, RBN's light blue, PSK Reporter's green,
    POTA's yellow and WWFF's green. **By my log**: what you need, so one
    look at the band tells where to tune first:
    - a **new DXCC** fills the tag dark blue, one **new on this band**
      bright blue, with a light border; the call's text turns light or
      dark by itself. A POTA or WWFF spot keeps its own colour as the
      border, and a strip of it at the foot tells that you have not hunted
      the park yet (another spot of such a station gets the strip too).
    - a DXCC you have on this band, but not in the spot's **mode**, fills
      the tag light blue (GitHub #43; by TnxQSO). The mode is CW, phone or
      digital: FT8 and RTTY are both digital. It is the one the spot or its
      comment names; when they name none, the app takes it from the
      frequency, which can be wrong, and the box (below) says *Mode taken
      from the frequency*. A contact whose mode the app does not know
      counts for all three.
    - **other spots** from the cluster, RBN and PSK Reporter are light
      grey: their DXCC is not needed.
    - a **ring** on the corner: you have worked this very call on this
      band, in any mode. A **dot**: a contact with it on this band is
      confirmed. When its DXCC is not needed the call is fainter too, so
      what is left is easier to see. A needed one with a ring is worked but
      not confirmed yet; on a light blue one the ring and the dot can be
      from another mode. POTA and WWFF spots and those filled for a park
      not hunted yet have no marks, as there the park counts, unless the
      DXCC is needed.
    - POTA and WWFF spots not needed have a colour each, yellow and green
      until you choose others: filled for a park not hunted yet, an outline
      for a hunted one. A colour another program gave a spot stays.

    ![Spots coloured by my log](manual/spots-by-log.jpg)

    ![Setup › Spots › Spot colours](manual/setup-spot-colours.jpg)

    Each row under **By my log** shows a sample of the tag as it looks on
    the display. A tap on a colour opens the same kind of colour list as
    under FTx, with a few blues more for the three DXCC colours; **Default**
    there puts the colour back. The ring and the dot share one colour, and
    POTA and WWFF have one each for all three of their rows. Only this
    display changes, not the spots on the radio.

    **LoTW mark** (GitHub #50; by TnxQSO), off until you choose *Needed
    DXCC*: a red mark in the top right corner of a needed DXCC spot shows that
    the station has not uploaded to ARRL's Logbook of the World lately.
    - **No upload for** decides what lately is: 90 days, 180 days, 1 year
      (the default) or 2 years before the date of ARRL's list. The mark's
      colour can be changed like the others.
    - The box (below) says it in words on every spot while the mark is on,
      also of a station that does upload: *Last LoTW upload 2026-12-20* or
      *No LoTW upload found for this call*. Your own call has no such line,
      and no spot has one while the app cannot use your log or has no list
      from the last 30 days.
    - For *SM0ABC/P* there is no mark when only SM0ABC uploads; the box
      tells it.
    - The app downloads the list from ARRL (lotw.arrl.org) itself, about
      2.3 MB, only while **By my log** and the mark are on: at once the first
      time, then about once a week, also over mobile data. An unchanged list
      is not downloaded again. The lines under the choice tell the list's
      date and size, when it was checked and when the next check is;
      **Update now** asks at once, at most once a minute.
    - Without a list, or with one more than 30 days old, no spot has the
      mark, and the lines say why. A new list that does not look whole is
      not taken, and the one before it stays.

    To read what a spot is, **hold** it, or rest the mouse on it (the right
    button does the same as a hold): a box tells its call and frequency,
    what your log knows of it on this band, its park, who spotted it and
    where, and the comment. With your own grid square in the app it tells the
    **bearing** too, the short and the long path (since build 278): *Bearing
    about 226°, long path 46°*. It is to the middle of the country, so
    *about*. After a hold the box stays until you tap beside
    it or the spot leaves the view, as on a change of band. A tap on the
    spot tunes as before. With **By source** the box leaves out what the log
    knows. "No confirmation" means in the logs the app has read.
    *Needed* follows **New DXCC** in Setup › Logging, *Not worked* or *Not
    confirmed*, and the spots change when that or your log does. The
    colours are as fresh as the log the app has read: contacts it does
    not know of make a DXCC look needed. A needed DXCC goes before a park
    you have not hunted and before the background another program gave the
    spot; a screen reader says both the needed DXCC and the new park. On a
    full band, where not every spot has room, the needed ones get theirs
    first, and after them the parks you have not hunted (since build 276,
    asked by TnxQSO; only when the app knows some of the parks you have
    hunted, from your log or pota.app). A DXCC new only in the mode comes
    after those parks.
    When the app cannot tell, the spot looks as by source: while the log is
    being read, before a logbook you have set up has been read,
    with no contact in the log (*Not confirmed*: no confirmed one), and
    for a call whose DXCC is not certain.
    **Calls with a /**: the DXCC is the one the station is in.
    *LA/SM6ABC* and *LA/SM6ABC/P* are Norway (a spot written *SM6ABC/LA*
    is understood too); */P*, */M*,
    */QRP*, a beacon's */B* and the like change nothing; *SM6ABC/7* is
    still Sweden. Not certain, and so coloured by source: */MM* and */AM* (no
    DXCC), a digit that could mean another DXCC (*EA1ABC/8*, *KH6ABC/4*)
    and endings that may not be a country (*/YL*, */SOTA*).
    When the app cannot tell for any spot, a line under the choice says why.
    Your own call is always coloured by source. The FT8 / FT4 list and its colours are not
    affected.

  - **RBN and PSK Reporter** (since build 204; the user's idea) — three
    switches:
    - **RBN skimmer spots** — the Reverse Beacon Network's CW, RTTY and
      PSK skimmers, through your DX cluster, as RBN asks end users to (its
      own servers are for the clusters). The app asks the cluster (DX
      Spider, as the default dxc.nc7j.com) for skimmer spots from
      skimmers near you: in your country with *From* on your country,
      else on your continent (the whole world's would be several spots a
      second). The DX cluster must be on. RBN's FT8 / FT4 spots are left
      out: they all carry the band's FT8 frequency, and PSK Reporter has
      those modes better.
    - **PSK Reporter spots** — digital stations (FT8, FT4 and the rest)
      heard by receivers in your country, live from PSK Reporter's feed
      (mqtt.pskreporter.info; no account). Stations of your own country
      are left out.
    - **Heard me** — who hears your own signal: PSK Reporter's reports of
      it and RBN's spots of your call, shown on the Spots tab. At the
      start it asks PSK Reporter for the last half hour (at most every 5
      minutes, as PSK Reporter asks), then follows live.

    The busy feeds are kept in check: a station goes onto the radio once a
    band in 10 minutes (RBN) or 15 minutes (PSK Reporter), at most 40 new
    ones a band in that time, only on the radio's bands; a station
    that one of your alerts hunts (*Alert* below) always does. The line
    under the switches tells what each is doing (*RBN: through the DX
    cluster, 233 skimmer spots so far. PSK Reporter: live, 1339 reports
    so far.*).

    ![Setup › Spots › RBN and PSK Reporter](manual/setup-spot-feeds.jpg)

  - **A tap on a spot, and Tune in an alert**, go to the station and set the
    radio for the spot's mode (since build 204; the user's idea): CW, USB, LSB, AM or FM by the
    spot; RTTY into RTTY with the mark on the signal; PSK31 / PSK63 into
    the Digi tab's PSK (PSK125 and other PSKs it does not decode: DIGU
    with the signal at 1000 Hz, to see and hear); an FT8 or FT4 spot onto
    the band's FT8 / FT4 frequency in DIGU with FTx decoding in that
    protocol and the green **RX** mark on the station's audio frequency
    (FT8's dial is the bottom of the audio window: a spot at 10.1384 MHz
    is the 30 m dial 10.136 with the station at 2384 Hz), the station
    marked so its CQ comes up in the FTx list (a
    DXpedition's own frequency, such as 1.835 or 14.090, on the kHz below
    the spot); and it opens the mode's Controls tab (FTx, Digi, CW).
    A spot that names no mode on an FT8 / FT4 frequency goes the same way
    (since build 277), but is only tuned and marked, never called, as its
    mode is a guess.
    **An FT8 or FT4 spot is also called** (since build 223 / Android beta
    123; before, the call took a tap on the station's row, which a weak
    station seldom gives): heard on that band in the last two minutes, the
    station is called at once from its latest transmission, as from a tap
    on that row; not heard, the app waits (*… : called when heard*, in the
    FTx tab and in the amber line at the top of the display) and calls
    from its next decoded transmission, since only that tells which period
    to answer in. Up to three spotted stations wait at once (since build
    251, Sloan Davis N3UPS: work the DX instead of watching it move on),
    listed in the same places (*Called when heard: D8JJ2 · VK9XY · 3B8M*):
    the first one heard is called, the others keep waiting through that
    QSO; a second tap on a waiting spot takes it out (not the second half
    of a double tap), and a fourth tap pushes the oldest out. **Halt TX**, another band, a CQ of your own, a tap on
    another station's row or the FTx auto stop's minutes without a touch
    end the wait; a QSO under way is finished first. With transmit locked
    (SB) the tap only tunes. **A CW, RTTY or PSK spot is answered too**
    (since build 224 / Android beta 124): the spot's call becomes the one
    worked (*{HIS}* in the macros, the Log tab's Call), and once the slice
    is on the station (about a second in CW, two and a half in RTTY,
    three and a half in PSK, after the autotune) its answer goes out: CW
    memory **M2** (by default your own call, the answer to a CQ), in RTTY
    and PSK the Digi tab's **Answer** macro (F2 unless renamed). With
    transmit locked (SB) the tap only tunes and sets the call. Setup ›
    Spots › **A tap on a spot** (since build 226; thanks Sebastian
    Schumann DG5CST) chooses *Answer* (the default) or *Tune*: the tap
    then tunes and sets the call worked, and sends nothing; since build
    242 / Android beta 136 (thanks Kent Winrich K9EZ) the choice covers
    FT8 and FT4 too: on *Tune* such a spot is tuned and its station
    marked, and its CQ row waits for your tap. Tested on
    the air at 10 W in CW and RTTY. The
    mode is the spot's own, else a digital mode named anywhere in its
    comment (*CQ RTTY test*, *TNX FT8*, *BPSK31*), else its comment's
    first or last word, else the band plan. A tap on
    a spot label switches the tab only when the controls show.
    A spot the slice cannot go to is not tuned and never answered, and the
    app says why (since build 276; found from an issue by Manoj Ramawarrier
    VU2CPL): one the radio does not reach (2 m or 70 cm without a
    transverter in Setup › XVTR), or any other while the slice is locked.
    **A spot of your own call** is only tuned to, whatever *A tap on a spot*
    says: the tap sends nothing and calls nobody, and the call worked and
    the Log tab stay as they were. Your own call is the radio's or the DX
    cluster's callsign, also with /P or a prefix: with *CALL/P* on the
    radio, a spot of *CALL* is yours too.
  - **Spot alerts: Setup › Alert** opens the alerts, which have a tab of
    their own since build 275 (*Alert* below).

  ![Radio Setup › Spots](manual/setup-spots.jpg)
- **FTx** — **Decode colours** at its end (since build 254; thanks Eddie K3CU): **Colours** *Off* draws every decode plain; *On* (the default) colours them by kind, in WSJT-X's order of priority: My call, New continent, New CQ zone, New DXCC, New call (each also *on this band*), New mode (worked on this band in another mode), Worked before and confirmed (LoTW or a card), Worked before (this band and mode), CQ and My TX. As in WSJT-X a decode takes the colour of the first kind it is that has one, and a kind with none gives way to the next, so every CQ is at least green. The defaults are WSJT-X's own: New call, New call on this band and the three kinds WSJT-X has not start with none. A tap on a kind's colour opens sixteen colours, **None** and **Default**; **Default** below the list puts them all back. Not a setting of the radio: FT8 / FT4 in this app (from the
  FTx tab since build 202; the FTx tab's settings button opens this tab):
  **Auto stops after … min untouched** (the presence limit), **Answer CQ
  calls each station … times**, **Answer a CQ with** *Grid* / *Report*
  (Skip Tx1) and **Report to PSK Reporter**, as
  described under [Controls › FTx](#8-controls).

  ![Radio Setup › FTx](manual/setup-ftx.jpg)

  ![Radio Setup › FTx › Decode colours: WSJT-X's defaults](manual/setup-ftx-colours.jpg)
- **Alert** (since build 275; before, the *Spot alerts* part of the Spots
  tab, since build 202; the user's idea) — **OksaSDR Alert**: the stations
  you hunt call you when they are spotted. Each alert is a rule of its own,
  with an **On / Off**; a tap on it opens it, **New alert** adds one and
  **Delete** in the open one takes it away. A rule says:
  - **what** it hunts: **Calls** (separated by commas, `*` for any
    characters: *VK9XY, 3Y0\**; a pattern is the whole call, *3Y0\** is 3Y0J,
    not K3Y0X), **Needed DXCC** (*On the band*: a DXCC not yet in the log on
    the spot's band; *New*: not in the log at all, by the same log and
    country list as the FTx tab's *New DXCC*, worked or confirmed by the
    choice in Setup › Logging),
    **Countries** (their prefixes: *JA, ZL*; the line under the field names
    them), **New park** (an activator, by the POTA and WWFF lists, in a park
    you have not hunted) or **Parks and summits** (thanks Ian Gilchrist
    VK1HF): one alone (*FI-0001*, *OHFF-0001*, *VK1/AC-040*), a country's
    (*FI*, *OHFF*, *VK1*) or an area's (*OH/JS*). A summit is read from the
    spot's comment (*SOTA VK1/AC-040*).
  - on which **Bands** and **Modes**: *All*, or any of them together; of the
    digital modes all (*Digital*, FT8 too) or FT8, FT4, RTTY, PSK, Olivia
    and JS8 by name (Olivia and JS8 since build 278, thanks Ian Gilchrist
    VK1HF). *All*
    bands are the ones your radio reaches, its transverters counted (since
    build 278, thanks Manoj Ramawarrier VU2CPL): an HF station gets no 2 m
    alerts. With no radio connected, the last one's bands count. To hear of
    *4m*, *2m*, *70cm* or *23cm* all the same, tap them.
  - **Heard in**: a spot given anywhere, on your continent or in your
    country, by the spotter's call. Each alert has its own; the Spots tab's
    *From* decides only what the display shows.

  A spot that fits a rule shows in the middle of the
  screen, above everything else (also above the open Controls, Radio Setup
  and a dialog): the call, frequency, mode and country, why, the spotter and
  the time. **Tune** goes to it as a tap on the spot does (*Spots* above);
  where your radio does not reach, it is grey and the alert says so
  (*Your radio does not reach 2m.*).
  **×** shows the next (held, clears them all). **▼ 5** opens the list of the
  other alerts, here five of them: each row has its own **Tune ›**, and a tap
  anywhere on the row does the same. While the list is open the rows stay
  where they are and a new alert goes last (since build 277), so you always
  tune to the station you pressed; opened again the newest is first. **Clear
  all** ends them all. Each call alerts once per band in 30 minutes.

  **Mute all alerts for a while** (since build 281, asked by Ian Gilchrist
  VK1HF): tap the bell with a line on the alert, or **Mute for…** at the top
  of Setup › Alert, and choose 10 or 30 minutes or 1, 2, 6, 12 or 24 hours.
  No alert then comes on the display, as a notification or while OksaSDR is
  closed. The page says *Muted until 16:19*, and **End the mute** there ends
  it sooner. The alerts come back by themselves, and a station that is still
  spotted then alerts. Your alerts stay as you made them, and each device is
  muted on its own. On Android an alert's notification has a button of its own,
  **Mute 2 h** (since build 285): it mutes every alert for two hours without
  opening OksaSDR, and takes the other alerts' notifications away.

  **While the app is open** (since build 279) you choose how an alert comes
  when OksaSDR is in front of you. *On the display* is the pop-up above.
  *Notification*: the device's own notification comes over the app
  instead and goes away by itself; a tap on it tunes to the station.
  *Notification during a QSO*: the pop-up as before, but while you transmit
  and for five minutes after your last transmission a notification without
  a sound. If the device does not allow OksaSDR's notifications, and in the
  quiet hours, the alert comes on the display after all, so none is missed
  (asked by Ian Gilchrist VK1HF).

  **Quiet hours** (such as 22:00 to 7:00, by this device's clock): an alert
  only shows on the screen then, without the sound or a notification.
  **Sound** plays two short tones with an alert.

  **No radio is needed**: while an alert is on, the app reads the cluster of
  the Spots tab with its skimmer spots, and the POTA and WWFF lists, by
  itself, whether a radio is connected or not and whatever the display
  shows. **Alerts** on the start page (in its **⋯** on the simple start
  page) opens the same settings without a radio. **Tune connects to** (since
  build 277) tells what **Tune**, or a tap on the notification, does when no
  radio is connected: *Last radio* connects to the radio you used last and
  tunes to the station, *The radio I choose* waits up to 15 minutes for you
  to connect to one. The start page then also has the button **Last used:**
  with that radio's name. If the last radio does not answer, the start page
  waits for you in the same way. The green line tells what is watched now
  and what the last alert was.

  **While it is behind others or closed** (called *Notifications* before
  build 279): *In the background* gives one while the app runs but is
  away from the front (the first time, the system asks for permission). A
  phone or a tablet stops an app in the background after a while unless it
  plays the radio. ***Also when closed*** is for that. On an iPhone, an
  iPad, a Mac (Apple silicon) and Android OksaSDR's own server watches the same public spots for you and
  calls the device through Apple or Google, also when the app is closed and
  the screen is dark. A tap on the notification opens OksaSDR on the
  station; an Apple Watch or a Wear OS watch shows it as it shows the
  phone's others. The server gets your alerts and what they need, never
  your callsign or name, and turning it off removes them
  ([privacy](../../mobile/PRIVACY.md)). The green line says *With the app
  closed: on* once the server can call this device, usually in a few
  seconds; until then the app goes on trying and the line says why (since
  build 276). An Android device without Google Play services cannot be
  called; its alerts come while the app runs.

  On **Windows and Linux** *Also when closed* needs no server: a small part of OksaSDR
  without a window goes on watching when you close the app, and starts when
  you sign in to the computer. It reads the same cluster and park lists and
  shows the desktop's own notifications; a click on one opens OksaSDR on the
  station. On Windows its icon is beside the clock, with *Open OksaSDR* and
  *Stop watching until OksaSDR is opened* in its menu: choose the latter
  before you put a new version in the old one's folder. The app itself ends
  it when it opens. *Off* or *In the background* takes it away from the
  sign-in too.

  **Send a test alert** shows and sounds as a real one, also in the quiet
  hours, and with *Also when closed* on, a notification comes the whole way
  through the server a few seconds later (not on Windows and Linux).

  The watch list, *Needed DXCC* and *New park* of an earlier build become
  alerts by themselves the first time.

  ![A spot alert in the middle of the screen](manual/spot-alert.jpg)
  ![Setup › Alert](manual/setup-alert.jpg)

**A new radio.** When the app connects to a radio that has no callsign yet —
a new or reset radio — it offers *Set up* once, a few seconds after
connecting. *Later* skips it; Setup stays in the top row either way. A radio
that has a callsign never shows the offer.

## 10. Notices and problems

Notices and refusals pop up in the middle of the display, also over an
open Controls panel; tap one, or wait 6 s, to close it. A tap elsewhere
(PTT, tuning) never closes it by accident. Since build 248 every refusal of
something you did shows there, for example a tune the tuning lock refuses,
a tuning step, a USB cable setting or calibration the radio did not take, a
spot the DX cluster or POTA did not take, and an amplifier, tuner or
antenna switch command that cannot go now. An ATU tune that fails says so
there too, with the SWR it ended on. Since the Christmas build the radio's
own warnings and errors show there as well, as *The radio: ...* (thanks Ian
VK1HF and Ed).

![No slice notice](manual/noslice.jpg)

| You see | Why | What to do |
|---|---|---|
| **Slice A's tuning lock is on** | A tune (a band button, Band, a step, the VFO, a drag) was refused: the slice's frequency is locked, maybe from an earlier session, as the lock stays on the radio | Tap the padlock beside the frequency (close Controls to see it) |
| **No slice** (frequency 0.000.000) | The radio did not give the app a slice. The app first retries once on a fresh panadapter; if it still fails, the radio's slices may all be in use by other programs | **Stations…** shows them; close a slice there or disconnect it, then **Try again** |
| *The radio did not give this app a panadapter* | The radio's panadapters are all in use by your other devices or programs (each device shows one, but empty ones left by closed slices held theirs before build 202) | On the other device: **Close N other pans**, or close a panadapter in SmartSDR; then connect again |
| *No slice transmits* | No slice has transmit | Press and hold a slice → **Make TX slice** |
| *Interlock / did not accept the transmit request* | The radio refused to transmit; its reason is shown | Check TX antenna, band, other clients |
| *The radio: Untuned SWR above 3:1. ATU power limited to 250W.* (the power slider goes back to about half) | The radio (here an Aurora AU-510 with its ATU) limits its own power on a band whose antenna is not matched; *ATU power limit cleared. Full power restored.* when it is | Pick the band's antenna from the antenna label on the info panel (the radio remembers it per band), or tune with **ATU** |
| A band button opens another band | The radio's band stack (in its global profile) holds that frequency | Tune the band where you want it and save the profile |
| *The radio has no callsign for {CALL}* | No callsign in the radio | Setup → Radio → Callsign |
| *No call for {HIS} …* | A memory with `{HIS}` and no call being worked | Pick a heard call on the CW tab or type it in the Log tab's Call field |
| *The TX slice is in DIGU: PTT is for voice …* | PTT pressed with the transmit slice in DIGU / DIGL | Switch it to USB / LSB to talk; FT8 / FT4 run from the FTx tab, RADE from the FreeDV tab |
| *Break-in is off …* | CW keyed with Break-in off: the key does not put the radio on air | Controls → CW → Break-in |
| *This slice is muted on this band …* | The radio remembers the band's slice muted | Tap the speaker on the info panel |
| *The radio's CW pitch was 0 Hz …* | The radio had a CW pitch of 0 stored for this app, so CW at zero beat was silent | Nothing: the app set 600 Hz; change it under Controls → CW → Pitch |
| *Microphone access is off …* | The device does not let the app use the microphone | Allow it in the device's settings (Settings › OksaSDR › Microphone) |
| *The Bluetooth headset's call link stopped the network twice …*, or the link lost again and again seconds after connecting with a Bluetooth headset (Android) | The headset's call link and the device's 2.4 GHz Wi-Fi share one radio, and the call link starves the Wi-Fi | Use 5 GHz Wi-Fi; on 2.4 GHz keep **Audio output** on *Bluetooth media* (Controls › Audio), which the app chose itself |
| Bluetooth headphones silent now and then, or Bluetooth media silent (Android) | The headphones are connected to another phone, tablet or computer at the same time, with media audio on there too: that device takes the music link, for example for a message's sound | Disconnect the headphones from the other device, or switch its media audio off for them in that device's Bluetooth settings; on this phone, check that the headphones' media audio (on some phones just Audio) is on in Android's Bluetooth settings |
| Receive stays silent after a call, an alarm, Siri, dictation or another app's sound, with the app in the background (iPhone, iPad) | iOS does not let the app take its microphone's audio session back in the background | The app takes a playing-only session there instead, one that mixes with other sound (since build 233; the one of build 221 did not mix and iOS refused it), trying again for a few seconds while nothing else plays, so receive should come back by itself when the other sound ends (the microphone's session returns when the app is in front). Since build 234 only when iOS says the other app is done: after dictation in another app iOS does not always say so, and taking the sound back anyway put the radio's audio into the middle of that app's recording. If it stays silent, open the app; if it still does, send the log |
| At home the radio is missing from *On this network* after the app was in the background, and over SmartLink the display shows spots but no signals (iPhone, iPad) | iOS takes the app's network listener away in the background; over SmartLink from inside the radio's own network many home routers do not pass the radio's data back in | Since build 234 the app listens for the radio again when it comes back to the front, and the radio returns to *On this network* within a few seconds: at home, connect there, not through SmartLink. With an older build, close the app fully and open it again |
| PTT keys the radio, but the power stays at 0 W, over SmartLink at home (all devices) | SmartLink from inside the radio's own network goes out of your router and back in, and your voice does not reach the radio | At home connect under *On this network*, or by the radio's IP address when the device is on another part of the home network (a VLAN); SmartLink is for when you are away |
| *Host unreachable* or *timed out* to a home-network address (iPhone, iPad, Mac) | iOS keeps the app off the home network until it may use it (Local Network permission); the error then names where | Settings › Privacy & Security › Local Network › OksaSDR on; also check the address and that this device is on the radio's network or VPN |
| *No free slice for the transmit side of a split* | All the radio's slices are in use | Close a slice (press and hold its slice button, or Stations…) |
| *Set the radio's callsign first* / *The DX cluster needs a callsign* | FT8 / FT4, or the DX cluster, needs a callsign | Setup → Radio → Callsign (the DX cluster can also take one under Spots) |
| *The radio takes transmit audio from its … input* | FT8 / FT4, RADE or a text mode needs this device's microphone | Controls → Audio or TX → **Microphone** → *This device* |
| *The 3D view was too slow …* / *The app stopped while the 3D view was on …* | The app went back to the 2D waterfall, with several panadapters in one of them | View → 3D to try again |
| Amp: *not reached: Connection refused* or *timed out* | Nothing answers at the amplifier's address and port from this device | Check the address (Radio Setup › Amp) and the port (8080 unless changed on the amplifier); away from home the VPN must be up; on an iPhone, iPad or Mac allow Local Network for OksaSDR |
| Amp: *Not an RF-KIT amplifier* | Something else answered at that address (a router, another web page) | Check the amplifier's address and port |
| Amp: *The amplifier did not take it: … (HTTP 409)* | The amplifier refused the change: the function is disabled on it, or it does not allow an antenna change now | Check the amplifier's own display and settings; the tab keeps showing its real state |
| Amp: *No answer from the amplifier* or *The link was lost before the amplifier answered* | The link dropped while the change was on its way | Look at the amplifier's display: it may or may not have done it; the tab shows its state again once it is read |
| Amp: Mode, Antenna and Reset error are dim | The radio is transmitting, a change waits for its answer, or the link is down; with no Mode or Antenna rows at all, Control is off | Wait for receive or the answer; check the link line at the top; Radio Setup › Amp › Control the amplifier |
| Amp: *Tune power is … W: the RF2K-S tunes with 4 to 39 W …* | The TX tab's Tune power is outside the amplifier's tuning range | Controls → TX → Tune power 10-39 W |
| Amp: *No tune seen in 20 s* | The amplifier's Tune was not pressed, or the amplifier did not report tuning, within the 20 s | Press Tune on the amplifier's screen sooner after the carrier starts; check that its tuner is in AUTO, not bypassed |

## 11. Keyboard and Apple Pencil

On a **Mac** (the iPad app, through TestFlight) click a text field and type
in it as on an iPad. If the Mac's keyboard does not reach a field (as on
some Macs before), **press and hold** the field: a small text box (Apple's
own) opens with the field's text; type there and press Return or OK to put
the text in the field, Esc or Cancel to leave it as it was. OK only fills
the field: logging a contact, sending CW text or saving is still the
field's own button (until build 139 OK also pressed Return, so the Log
tab logged a half-typed call at once). The iPad's GameController keyboard
reading is not used on a Mac.

**The on-screen keyboard** (since build 204; thanks Robin Bishop G5OUT):
while it is up, **Done** by the field you type in finishes the field as
its Enter does and puts the keyboard away: in the Log tab's call it logs
the contact, in CWX it sends the text, in a name it saves (since build
211; before it Done only hid the keyboard). In an empty field, and one
whose Enter does nothing (a comment), it only puts the keyboard away. It sits below the field at its
right end, or above the field when the keyboard covers the space below
(the screen then slides up to keep the field in sight), where it covers
no button (else over the field's own empty end, as in Big buttons' Log,
where until build 211 it sat on the mode). Since build 211 it sits first
beside the field on its row: fields are as wide as what they hold (a call
about 16 characters, a grid 8, an IP address 15), so there is room. With a hardware
keyboard on an iPad there is no on-screen keyboard and no Done.

**A text longer than its field** (since build 276, asked by Stefan DF6VI):
draw a finger along the field and the cursor follows it; at the field's
end the text goes on moving under the finger, to its first or last letter.
**×** at the right end of the field empties it at once. The fields for a
long text have both: messages, CW and RTTY text, remarks, notes and web
addresses.

While the on-screen keyboard is up the page makes room for it instead of
lying under it (on Android since beta 117: before it the keyboard's size
came in screen pixels and no room was made, so an opened OnePlus Open had
PTT under the keyboard upright; and since build 211 the layout no longer
turns to the phone's under the keyboard, which on an iPad in landscape and
an opened OnePlus Open rebuilt the page and sent the keyboard away): the display, **Macros** and **PTT** move up above the
keyboard (the waterfall gets lower), the controls panel and Setup end at
its top, and the field you type in is scrolled into sight. So that the waterfall
keeps some height on a tablet (since build 211), in landscape the band
row and the step buttons step aside while the keyboard is up, and upright
the controls panel above the keyboard is only as high as its tabs, three
rows of fields and PTT, the display above it, where that leaves room (an
11" iPad, an iPad mini; on a narrower screen, such as an opened OnePlus
Open upright, the panel takes the page above the keyboard). They come
back when the keyboard goes. On Android the keyboard never takes the
whole screen in landscape (since beta 118: on a phone's low screen it hid
the app). **PTT keeps
the field and its keyboard**: in a run, type the call, key, and go on
typing the report before **Log**. While the keyboard is up, a press that
lands just under PTT (up to 32 points, the gap above the keyboard) keys as
PTT too, so a low press no longer puts the keyboard away (since build 214
/ Android beta 119). (On a phone in landscape Setup stays
full size and slides up with the field, as there is too little room
above the keyboard.) A tap anywhere outside the text
field does the same. Either way the open controls or Setup stay open, and
with a hardware keyboard Space keys PTT again, also when the field was in
the Controls panel (since build 227; before it Space keyed nothing there
until a control of the page was pressed).

With a Magic Keyboard, trackpad or any hardware keyboard (also a
Bluetooth keyboard on a phone, or Android's DeX):

| Key | Action |
|---|---|
| ← / → | Tune one step |
| ↑ / ↓ | Tune ten steps |
| Shift + arrows | Ten times as far |
| Space | PTT (hold), unless *Space is PTT* is off (below); never with Control and Option together or with Command |
| + / − | Zoom |
| F | Frequency entry |
| T | TUNE on / off (the TX tab's Tune power) |
| Shift + T | TUNE with the radio's two-tone test signal on / off; the radio's own tune mode is put back afterwards |
| A | An ATU tune cycle (the ATU button bypasses the ATU when it is tuned on this frequency; A always tunes) |
| F1–F12 | CW memories (CW modes), the Digi tab's macros (F1–F8, RTTY and PSK) or voice macros (voice modes); a held key starts it once (since build 200; before, the key's repeat started it again and again) |
| ⌘1–⌘9, ⌘0 | As F1–F10, for a keyboard without F-keys (an iPad's Magic Keyboard); Ctrl with the digit on Android and a PC keyboard (not while Ctrl keys the CW paddles) |
| Esc | Stop CW text, RTTY or PSK text, or a voice macro; it also closes what was opened last: a list (antenna, step, filter), Radio Setup, the Log, a dialog or the Controls panel (not a spot alert or the macros panel). A question Setup asks is cancelled first and Setup stays open |
| Scroll | Tune; ⌘- or Ctrl-scroll zooms |

T, Shift + T and A transmit, so the transmit lock (TX tab › Lock) holds
them as it holds PTT and TUNE. **Setup › Transmit › T and A transmit**
switches these letters off, so an accidental key or a dictation keys nothing
(since build 224 / Android beta 124; on by default, as before; Justin
Mann AI5OS, WCAG 2.1.4). The heading above it, *This device: the
keyboard*, also holds Space is PTT.

**Own keys** (Radio Setup › **MIDI/Keys**; thanks Justin Mann AI5OS): any
function on that list can take a key or a combination of its own, as a
MIDI control does: tap **Learn** by the function and press the key (with
Command, Control, Option or Shift held as you like; Esc cancels). The key
shows under the function's name. A band (Band 160m … Band 6m), a mode
(Mode USB, Mode LSB, Mode CW …), Frequency entry, TUNE, ATU, the macros
F1–F12, Stop and the rest are there; a knob's function (the VFO knob,
volume, RF power) takes no key. The keys above show by their functions as
*(default)* and can be given away: learning ⌘1 for Band 160m asks first
(*⌘1 is F1's key (default)*), and **Replace** makes ⌘1 the band's
instead of macro F1's. A key already learned for another function asks
the same; **×** clears a function's key with its MIDI control. Own keys
act wherever the keyboard is except in a text field, which keeps its
typing, and transmit as the PTT key does (Transmit from the controller
is the MIDI controller's switch, not the keyboard's).

**PTT key** (Setup › Transmit, this device's part: the TX tab's **PTT
key…** opens it; since build 200, in the TX tab before build 202; thanks Rob Metallo VA3MET):
any key a button sends can be PTT, for a handset's side PTT key, a
Bluetooth button or a foot switch that acts as a keyboard. Tap **Learn**,
then press the button: its key shows beside *PTT key* (Esc cancels).
A key combination can be PTT too: hold the modifiers (Option, Control,
Shift, Command), then press a key, such as Option + Space; or let go of
the modifiers without pressing a key, such as Control + Option. A
combination keys only when exactly its modifiers are held, so Space alone
stays Space, and PTT lets go when the key or one of its modifiers is
released.
Held, it keys PTT as Space does, and lets go when released; with PTT *Tap
on / off* a press keys and the next unkeys. The key no longer does what it
did before (a rugged phone's PTT key that sends F2 no longer plays voice
macro 2), and Space stays PTT beside it (unless switched off, next). **Clear** forgets it. PTT is let go
when the app leaves the front, and the key keys nothing while an own
layout is edited. The transmit lock holds it as it holds PTT.

**PTT button** (Setup › Transmit, under *PTT key*; since build 276, asked
by Sloan Davis N3UPS): a small Bluetooth button made for push-to-talk
programs, which is not a keyboard and does not show in the phone's own
Bluetooth list: **PTT-Z**, **Focket PTT-Z01** and **PRYME BT-PTT-Z**; since
build 278 also the PTT of a Bluetooth hand microphone, such as the TIDRADIO
**TID-MIC-Q2L**. A PTT-Z and a TID-MIC-Q2L are in use on an iPhone and on a
Windows computer. On Windows pair a hand microphone first in the computer's own
Bluetooth settings: *Find* sees it only after that (thanks Sloan Davis N3UPS). Build 282
also tries the **Uniwa BM008**, which keys the radio on an Android phone, and the
**Inrico B01** and **B02**, which nobody has told about yet (thanks Tim Vite
K9RZL). Tap
**Find** and press the button about once a second until it is found, up to 45
seconds (since build 285 the app listens to a microphone it has found for all
of that time): the app connects to it and keeps it
(allow Bluetooth, or *Nearby devices* on Android, when the system asks).
The line shows its name, whether it is connected and its battery, when the
button tells it.

![Setup › Transmit with a Bluetooth PTT button](manual/setup-ptt-button.jpg)

- Hold it to transmit, let go to receive; with PTT *Tap on / off* a press
  keys and the next unkeys. The transmit lock holds it as it holds PTT.
- **If the link to the button is lost** while you transmit (its battery is
  empty, or it is too far away), the transmission ends as soon as the
  device notices it, and the app says so. A device can take a few seconds
  to notice, so keep an eye on the red PTT.
- After Find, presses do nothing for the first three seconds, so finding
  the button never transmits.
- The app connects to a kept button by itself after a start, or when it
  comes near or wakes up again. **Forget** lets it go.
- **Two buttons can be kept** (since build 282; thanks Sloan Davis N3UPS),
  for example a small button for a walk and a hand microphone for the car.
  Tap **Find another** and press the second one's PTT. After that both names
  are on a row of their own: the one in use is lit, and a tap takes the
  other. Only the one in use is connected and keys the radio. *Forget* leaves
  the one in use, and the other comes in its place.
- On a phone or tablet the app has to be in front. On a computer the
  button works also while another program, such as a log, is in front.
- It needs Bluetooth LE (Bluetooth 4.0 or newer) on the device.

**Space is PTT** (Setup › Transmit, *This device: the keyboard*; since
build 221, on Android and Linux since beta 123; thanks Justin Mann
AI5OS): with a keyboard Space keys as PTT, and that is how it stands at
first. Switched **Off**, Space keys nothing: for a screen reader that
presses the control under its cursor with Space, where the radio could key
at a press meant for a button. PTT is then the button on the screen or a
learned PTT key. Either way, Space pressed with Control and Option together
(VoiceOver's own keys for a press) or with Command never keys; on Android
and a PC keyboard the same goes for Ctrl and Alt together and for the
Search (Windows) key. Control or Option alone, which can be the CW paddle
keys, hold nothing back. With VoiceOver's key set to Caps Lock, or its keys
locked, a plain Space reaches the app: switch *Space is PTT* off then.

**A Ulanzi dial on a Mac** (thanks Christoph Steinert DM5HF): with Ulanzi
Studio running on the Mac, give the knob and keys key combinations there,
and the dial drives the app through the keys above: the knob ← and →
(tuning), the keys for example F1, F2 and F3 (the voice keyer), Esc
(stop), T (TUNE), A (the ATU) and Space (PTT). F1–F12 and Esc from a
Mac's keyboard or Ulanzi Studio work since build 182 (before, the Mac
handed them to the app in a form it did not read). If the Mac stops
handing the app its keys (the log then says *no key routing on the Mac*),
the app asks for them back when it comes to the front and at a click in
its window (since build 200). If a key sends Space only
as a short press, choose **Tap on / off** under PTT on the TX tab: the
first press keys, the next one unkeys. On an iPad or
iPhone Ulanzi Studio does not run, and the dial's knob stays the
device's volume; its side keys work there through Radio Setup › MIDI/Keys ›
**Ulanzi Dial**, as on Android every control of it.

Sliders, switches and lists do not keep the keyboard: after one is used
(on a tablet's pinned controls or in the panel over the page), Space and the arrows work on
the page again at once. A text field keeps it until you tap outside it.
In the Log tab's fields (the call, reports, comment, name, the parks and
the spot comments) F1–F12, ⌘1–⌘0 and Esc still do what they do on the
page, so a pile-up can be worked from the log (asked by Christoph
Steinert DM5HF); letters, digits and Space type there, as do T and A. The
CW tab's text and the Digi tab's *Text to send* take them the same way.

While you edit an [own layout](#own-layouts) the keys do nothing on the
page (Space is not PTT); **Done** gives them back.

**Apple Pencil:** a drag that starts on the slice's passband tunes ten times
finer than a finger, for zero-beating. A drag that starts elsewhere moves
the view, as a finger's does, and a tap outside an open menu closes it
(both since build 278, thanks Vesa Laulumaa OH6HPS).

### OksaSDR on a watch

An Apple Watch or a Wear OS watch works as a remote control of the OksaSDR
on the phone it is paired with (asked by Scott Stanford W5SLS and Sebastian
Schumann DG5CST). The phone keeps the connection to the radio; the watch
alone reaches no radio. Turn it on in Setup › App › **Watch**, connect the
phone to the radio and open OksaSDR on the watch.

- **Apple Watch:** the watch's app comes inside OksaSDR for the iPhone and
  needs watchOS 11 or newer. With TestFlight, open OksaSDR in TestFlight on
  the iPhone: the button that installs it on the watch is under *Information*.
- **Wear OS:** the watch's app is made but not out yet. If you have such a
  watch and would like to try it, write to oh6oksa@gmail.com.

![Radio Setup › App › Watch](manual/setup-watch.jpg)

On the watch:

- **Frequency:** turn the crown. The underlined digit is the one it changes;
  tap the frequency for the next step (10 Hz, 100 Hz, 1 kHz, 10 kHz).
- **Band, mode, mute:** the three keys under the frequency.
- **S meter:** the arc on the watch's rim and the reading above the
  frequency; while the radio transmits, the power and the SWR.
- **PTT:** off until you choose it at **PTT on the watch** in the same place,
  with the same two ways as on the phone (Controls → TX → PTT), but a choice
  of its own:
  - *Hold to talk:* the radio transmits while your finger is on the lower part
    of the watch.
  - *Tap on / off:* a short tap on the lower part starts the transmission. The
    next tap, anywhere on the watch, ends it. While it is on the watch shows
    *On air ■*.

  The lower part turns red and says *On air* only when the radio itself says
  that it transmits.
- **Talk into:** *Phone* or *Watch*, which microphone is used. The phone's
  works only while OksaSDR is open on the phone; with the watch's the phone
  may be in your pocket. With the radio's own microphone chosen as the input
  that one is used, and the watch only keys.
- **Listen on:** *Phone* or *Watch*, where the radio's sound comes from. With
  *Watch* it comes from the watch's own speaker, or from headphones connected
  to the watch, while OksaSDR is open on the watch, and the phone is silent. The
  watch's **Mute** mutes it there, and the watch is silent while you transmit.
  The sound comes a little later than on the phone, and it uses more of the
  watch's battery. When the watch cannot play it, for example when you leave
  OksaSDR on a Wear OS watch or the watch is too far away, the sound comes back
  to the phone within about two seconds. An Apple Watch may refuse to play from
  its speaker while it charges.

**The transmission ends by itself**, whichever way you started it:

- at once when you open another app or the watch face on the watch;
- within about a second and a half when the connection between the watch and the phone
  drops, or the phone no longer hears the watch for another reason, for
  example an empty battery in the watch;
- when the microphone gives no sound any more, when the radio stops, and when
  somebody presses PTT on the phone;
- after three minutes. The watch shows *Stops in … s* for the last half minute
  and vibrates at 30 and at 10 seconds.

It never starts again by itself: lift your finger and press again, or tap
again. A tap within a second of the end does nothing, so a tap meant to end
the transmission cannot start a new one.

**When you lower your wrist,** *Hold to talk* ends. With *Tap on / off* the
transmission goes on as long as you can see *On air* on the watch, dimmed or
not:

| | The screen dimmed (wrist down) | The screen dark (always-on display off) |
|---|---|---|
| Wear OS | goes on | ends |
| Apple Watch, *Talk into: Watch* | goes on, but usually two minutes at most: then the watch goes back to its clock | ends |
| Apple Watch, the phone's or the radio's microphone | may end at any moment: the watch puts apps to sleep that do not record | ends |

A palm on the screen dims a Wear OS watch, and the transmission goes on. On an
Apple Watch it closes the app, and the transmission ends.

On a dimmed screen the first tap may only light it. If the watch still says
*On air*, tap again.

With the wrist down an Apple Watch may not vibrate before the time limit; the
phone ends the transmission all the same.

The transmit lock and the phone's other limits hold the watch as they hold PTT
on the phone, and the watch tells why when a press does not transmit.

## 12. Asking for help and reporting a problem

**Ask the support** (since build 278) opens our AI support page
<https://oksasdr.oksa.fi/support> in your browser: on a phone behind **⋯**, on
the start page under **Help**, on the **Log** page, and as **Support** in the
top row of a wide screen. It answers from this manual, day and night, in your
language, and it can be wrong. So that you need not explain how the app is set,
a line above the question box tells it, for example *Your app: build 278,
Windows, FLEX-6600M, DIGU, RADE off, own layout*. The line goes along with your
question; **Remove** takes it away. It never holds your call, a frequency, a
serial number or an address.

Open **Log** right after the problem (on an iPhone behind **⋯**) and tap
**Send to the developer**: a mail to oh6oksa@gmail.com opens with the
subject (app, build, device and system) filled in and the log attached,
this run's and the previous run's in one file. Write what you were doing
and send it. On an iPhone or iPad without an account in Apple's Mail (Gmail
or Outlook instead) the share sheet opens with the file and the address is
copied: paste it as the recipient. Nothing is sent until you send the mail.
On Linux (since Linux beta 143, asked by Joe N9VX) the log is saved
as *~/Documents/OksaSDR-log-….txt* (only the newest stays) and the address
is copied; your desktop's mail program opens with the file attached
(Thunderbird, Evolution, KMail …), and with no mail program (a webmail in
the browser) the Documents folder opens instead: attach the file to a
mail to the address. The page says which. Before, it only copied the
address.
**Share** gives this run's log as text to any other app (Messages, Notes,
AirDrop to a Mac; *Copy* is in its sheet; on Linux it copies the log to the
clipboard).

![Log page](manual/log-page.jpg)

After a crash, open the app
again: the log is also kept in a file as the app runs, and Log shows *The
previous run ended in a crash* in red: Send to the developer sends that
log too, ending with the crash and where in the app it happened. (Juho
Kontio's crash left no log to send.) With a Power Genius XL, Tuner Genius
XL or Antenna Genius the log also holds what the radio and the devices
report of themselves (a remote code hidden), the meters they make on the
radio and each transmission's highest readings: send it after a moment on
Controls › Amp. The log header shows the app
version and build. A press and hold on the title *Log* shows **Clear**
(empties the log, so the next report starts from a known point) and the
**Developer link** (with a PC address), which is only for the developer's
own devices: leave it off.


## 13. Android

OksaSDR for Android is the same app as on the iPhone and iPad, built from the same code; this section covers what is particular to
Android.

| Inner screen | Controls open | Outer screen |
|---|---|---|
| ![OksaSDR on Android](android-foldable.jpg) | ![Controls panel on Android](android-foldable-controls.jpg) | ![OksaSDR on an Android phone screen](android-phone.jpg) |

**Installing.** Open [OksaSDR on Google Play](https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr)
on the device and tap **Install**. If you have OksaSDR from the APK file, tap
**Update** or **Install** there without removing the old one first: Play's
version carries the same signature, so it should install over it and keep your
settings. 1.1 (282) is the last one that is also an APK file.

**New versions.** Google Play updates the app it installed. A copy from the
APK file asks GitHub about once a day (and at start) whether a newer version is
out. When one is, it says *Android build N is out*
(the same build number as on the iPhone and iPad, in brackets in the top row):
**Google Play** opens OksaSDR there (since build 282; tap *Update*), **What's new**
OksaSDR's own site, [oksasdr.com](https://oksasdr.com), **Later** asks no more about that
build. A preview has the coming release's number, so its release is offered
too (*The released Android build N is out*). **Setup › App
→ New versions** shows the last check and *Get build N from Google Play*, and turns the
check off (GitHub then sees nothing from the app). Since build 255 (asked
by Ian Gilchrist VK1HF) **Check now** beside it asks at once, also with the
daily check off, and on a touch screen a **pull down on the radio list**
(the full list and My radios) does the same before connecting: a line at
the list's top says *Let go to check for a new version*, then the result.
On the iPhone, iPad and Mac TestFlight updates the app, and an app installed
from Google Play is updated by Play: neither has *New versions*. On Windows
the Microsoft Store updates the OksaSDR it has installed.
The Linux AppImage asks the same since build 236 (*Linux build N is out*):
**Download** gets the new AppImage, which you make executable and start
in place of the old one (your settings stay).
Android 9 or newer, 64-bit ARM (practically every phone and tablet from the
last years). The Android itself must be 64-bit: some tablets with a 64-bit
processor run a 32-bit Android (e.g. the Galaxy Tab A 10.1 of 2019, SM-T510),
and there Android answers *App not installed*.

**Permissions, asked once.**
- *Notifications* and *microphone* — the first time you connect. Once
  allowed, the microphone is open while the app is connected and in front,
  so that its level can be set without transmitting; the radio transmits
  only at PTT or by its VOX. If you refused it, PTT asks again, and when
  Android no longer asks, turn it on in Settings → Apps → OksaSDR →
  Permissions → Microphone.
- Allow notifications: while connected, OksaSDR runs a service with a notification
  (*OksaSDR — Connected to the radio*) so receive audio and the connection
  keep going when another app is in front or the screen is off.
- *Battery* (Setup › App): its line says whether Android's battery
  optimization leaves OksaSDR alone (*Unrestricted*) or may stop receive in
  the background (*Optimized*, the default on many phones). *Settings* opens
  OksaSDR's App info page: there Battery › *Unrestricted* (on OnePlus,
  Xiaomi and Huawei: *Allow background activity*). OksaSDR no longer asks
  this with a dialog of its own, as Google Play does not allow that dialog
  for an app like it. When the radio was lost in the background with the
  setting on *Optimized*, the app says so once it is in front again, at most
  once a week, with **Settings** to the same page and **Not now** (since
  build 272).

**Bluetooth headsets.** With a headset connected, receive audio and the
microphone go through it (the hands-free link, as on the iPhone). Since
Android beta 114 receive opens again on the headset after each
transmission, as opening its microphone ends the receive stream on some
phones (it stayed silent until a restart; thanks Mattias SM6YEC), and
since beta 116 the hands-free link is also taken again first, as at
connecting, so receive comes back with the headset's *Media audio* off
in Android's Bluetooth settings too (only *Calls* on). A PTT press shorter
than the moment Android takes to open the headset's microphone does not
open it at all (since beta 117: opened after the release and shut at
once, it left the headset chirping until a longer press). Since beta 121
the app keeps the headset's link itself: while it is in front it holds
the headset's microphone open (Android shows its microphone indicator for
as long; until beta 134 its audio also went to your radio the whole time,
some 50 MB an hour over mobile data, since beta 135 only while the radio
transmits or with VOX on; the radio transmits only at PTT), so the link
stays up and receive is back at once after PTT. A link that drops is
taken again: five quick tries, then (since beta 122) one every 20 seconds
for as long as Android lists the headset, so the sound does not stay on
the phone. A headset that is switched off or goes out of reach gives the
sound to the phone, and is taken again within five seconds of coming
back; so is one you switch on only after connecting (since beta 124;
before, it waited for the first PTT). During a phone call the app leaves the headset to the call and
takes it again afterwards. In the background the microphone is closed
(Android does not let it stay open there), and since beta 122 the headset
goes on playing through that: with the screen off, the cover closed or
another app in front receive stays in the headset. Before, the sound
stopped for a few seconds each time the app left the front; if the link
still drops there, it is taken again at once. Since beta 123 the app also
keeps Android's audio mode its own for as long as the headset is the route:
in beta 122 the mode changed each time the app left the front or came
back, with a short break in the sound. A headset switched off or
lost with its *Media audio* on could stop the whole app for some 15
seconds, until the radio dropped the connection; since beta 122 the app
goes on and stays connected, and the sound moves to the phone once Android
lets it (that can still take those 15 seconds). Back in front, the route of
a headset used for calls only (*Media audio* off) is renewed once if its
link is down, with a second and a half of silence. If Android does not open the
link, a notice says so: Controls › Audio › Audio output › *Speaker* and
back to *Auto*, or the headset connected again, has brought it back. If receive still goes
silent, send the log: it says the headset's link at each step. Without
one, the phone's speaker and microphone are used. **A USB-C headset** (or a
USB-C to 3.5 mm adapter) is used the same way with *Auto*, ahead of
Bluetooth; plugged in or out while connected, receive moves over at once,
and since beta 123 so does the microphone that is kept open. Controls › Audio ›
**Audio output** changes this: *Speaker* keeps both on the phone, *Bluetooth
media* plays over the music link with the phone's microphone (see
[Controls](#8-controls)).

**Accessibility services.** Unless a screen reader (TalkBack) is on, the
app does not answer Android's accessibility queries: services such as a
pen app or the accessibility menu asked about the screen all the time, and a
held PTT froze the app into "not responding" on a Lenovo tablet. With
TalkBack on, the app works with it as before.

**Finding the radio.** On the radio's own network, *On this network* lists
it. Over SmartLink or a VPN, use those sections instead (the radio's
broadcasts do not cross a VPN). At home, connect under *On this network* or
by the radio's IP address, also from another part of the home network (a
VLAN): SmartLink from the radio's own network does not work, as the traffic
would have to go out of the router and back in. The display may stay empty,
or the radio keys but your voice does not reach it.

**Log.** *Log → Share* opens Android's share sheet (Gmail, Messages, …).

## 14. Windows

OksaSDR for Windows is a preview since build 257: the same app as on the
other devices, from the same code, for 64-bit Windows 10 and 11 (x64).

**From the Microsoft Store.** Open
[OksaSDR in the Microsoft Store](https://apps.microsoft.com/detail/9N8DQQSZ952B)
and press *Install*: the icon comes to the Start menu, Windows asks nothing
about an unknown program or the firewall, and the Store updates OksaSDR.
At the first connection Windows asks *Let OksaSDR access your microphone?*:
choose **Yes**, it is your voice to your own radio (later: Windows'
Settings › Privacy & security › Microphone › OksaSDR). **Setup › App → New
versions → Check now** opens the Store's page, which offers a newer version
when the Store has one. If you have used the zip, your settings, sign-ins
and log go on in the Store's OksaSDR; close the zip's OksaSDR first, and
delete its folder when you no longer need it. *Uninstall* in the Start menu
removes OksaSDR; your log in Documents\OksaSDR stays, and so do the saved
sign-ins in the Windows Credential Manager. The rest of this chapter is
about the zip.

**Installing the zip.** Download `OksaSDR-windows-….zip` from
[the latest release](https://github.com/OH6OKSA/OksaSDR/releases/latest),
unpack it (right-click › *Extract All*) and start **OksaSDR.exe** in the
unpacked folder. Nothing is installed: to remove it, delete the folder.
Wait until everything is out of the zip (about 1,470 files) and keep
OksaSDR.exe with them: started inside the zip or moved away alone it says
*Qt6Gui.dll was not found*. On the desktop put a shortcut to it.

If it says so although the file is there, Windows has blocked the files as
coming from the internet (found by Chuck Bigbie N5ANY). Delete the unpacked
folder, right-click the zip › **Properties** › tick **Unblock** › *OK*, and
extract it again: then all its files are free.
(For *Links that tune*, chapter 3, the program writes one key into your own
part of the registry, `HKEY_CURRENT_USER\Software\Classes\oksasdr`.)
If Windows' firewall asks at the first start, allow OksaSDR on private
networks, or the radio is not found on your network.

**Starting it.** SmartScreen may say *Windows protected your PC*: **More
info › Run anyway** starts it. With Smart App Control on (some new Windows
11 installations) Windows does not start it, and that setting has no way to
allow one app.

**Files out of the app** (since build 274; found by Larry Averbeck W9FLA).
What opens the share sheet on a phone or a tablet, *Share*, *Export* or
*Send* on a log, a setup, a layout, a picture or a recording, saves the
file in your **Downloads** folder on Windows and Linux, and the app says
so: *Saved in Downloads: OksaSDR-setup-Home.json*. A name already there
gets (2), (3) and so on: nothing is written over.

**New versions.** As on Android and Linux the zip's app asks GitHub about once a
day whether a newer version is out (*Windows build N is out*): **Download**
gets the new zip; unpack it and start its OksaSDR.exe in place of the old
one. Your settings stay: they are kept apart from the desktop AetherSDR's,
in `%LOCALAPPDATA%\OksaSDR`, and the SmartLink sign-in and other secrets in
the Windows Credential Manager.

**Not in the preview yet:** the Ulanzi Dial switch (Radio Setup ›
MIDI/Keys), spelling a call by voice (**🎤** on the Log tab), and the
program stack in a report of a stall. **Log → Send to the developer** saves the report in your
Documents folder, opens the folder and copies the developer's address:
attach the file to a mail to that address, and say "Windows".
