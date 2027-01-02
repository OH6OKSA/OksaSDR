# OksaSDR: privacy policy

OksaSDR is a FlexRadio client for iPad, iPhone, Mac, Android, Linux and
Windows, built on the
[AetherSDR](https://github.com/aethersdr/AetherSDR) engine. It is
maintained by Niko Oksa (OH6OKSA). This policy covers the app distributed
through the App Store, TestFlight and as the Android, Linux and Windows
betas from
[this source](https://github.com/OH6OKSA/OksaSDR/tree/mobile/oksasdr).

## Summary

The app collects no personal data. Nothing you do in the app is sent to the
developer by the app itself: the log and the optional usage summary (off by
default) reach the developer only when you send them from your own mail
app. The one exception is a choice of yours, off by default: spot alerts
*Also when closed* (**OksaSDR Alert** below) keep your alerts, without your
name or callsign, on a server the developer runs (on Windows and Linux your
own computer does that work, without the server). The app connects to a third-party service only when you use a feature
that needs it (SmartLink, QRZ.com, a DX cluster, POTA, WWFF, PSK Reporter, your
own Wavelog or Cloudlog logbook, Logger32 on your PC, your amplifier, a time
server for FT8 / FT4, a KiwiSDR, FreeDV Reporter, LoTW, the QRZ Logbook, KC2G's
MUF map, ARRL's list of LoTW users, the space-weather line's sources (IRF Kiruna, NOAA SWPC, KC2G), the
developer's AI support page when you open it, and on
Android, Linux and Windows GitHub for new versions; on every device GitHub
for a language of the live translation you download), as listed
below.

## Network use

The app talks to your radio and, only for the features you turn on, to
these services:

- **Your radio.** It connects to the IP address or host name you enter (a
  name is looked up through your device's own DNS), or to a radio
  discovered on your local network. Control commands, spectrum, waterfall and
  audio travel directly between your device and your radio. They go through a
  VPN only if you route them that way. The station name (the app's name, or
  the one you set in Radio Setup) goes to the radio, which shows it to its
  other stations; the radio's GPS position, if it has GPS, is only shown in
  Radio Setup.
- **Local network discovery.** It listens for radio and accessory discovery
  broadcasts on the local network. The Hermes-Lite 2 side build also sends a
  small discovery probe (a broadcast to UDP port 1024) on the local network
  every five seconds while the app runs, to find a Hermes-Lite 2 or an ANAN
  radio; the probe carries nothing about you. iOS asks for permission
  ("Local Network") before this is allowed.
- **SmartLink** (FlexRadio), if you sign in on the Connect page: your
  FlexRadio account sign-in and the connection to your radio go through
  FlexRadio's SmartLink service, under FlexRadio's terms. With several
  accounts signed in, only the active one talks to SmartLink at a time.
  *Forgot password?* on the sign-in form sends the e-mail address you
  typed to the same sign-in service, which mails its reset link to that
  address; the app handles no password in it and keeps nothing of it.
- **QRZ.com**, if you save a QRZ.com account in Radio Setup › Logging: the callsign
  you type is looked up there with your account.
- **The support page** (oksasdr.oksa.fi/support, since build 278), only when
  you tap **Ask the support** or **Support**: it opens in your browser, and
  the address carries how the app is set after its # sign: the build, the kind
  of device, the radio's model, home network or SmartLink, the mode, and which
  of a few functions are on or off (RADE, FT8 / FT4, the decoders, the page
  and look, the PTT button's place, the microphone, VOX, sound, lock, spots,
  alerts). A browser does not send that part when it opens a page. The page
  shows it above the question box, where you can remove it, and sends it only
  together with a question you ask. It never holds your call, a frequency, the
  radio's name or serial number, or an address. What happens to a question is
  told on the page itself, under *Privacy*.
- **ARRL's list of LoTW users**, if you turn on *LoTW mark* in Radio Setup ›
  Spots (off by default, with *By my log* only): the app downloads the whole
  list of callsigns with their last upload from lotw.arrl.org, about once a
  week and when you tap Update now, and looks the spots up in it on the
  device. No callsign and nothing of your log is sent (ARRL's server sees
  only the device's network address and the app's name and version). The
  list is kept in the app's cache on the device, also after the mark is
  turned off, so that it need not be downloaded again.
- **PSK Reporter's spot feed**, if you turn on *PSK Reporter spots* in
  Radio Setup › Spots: the app subscribes to PSK Reporter's live reports
  (mqtt.pskreporter.info) for the bands you watch and receives them; it
  sends nothing of yours there. **Band conditions › Stations** in Radio
  Setup › App, if you turn it on, subscribes on the same feed to the reports
  of the receivers in the four-character locator squares within the radius
  you choose (10 to 500 km): the squares (about 100 km each) tell the feed
  your rough area, nothing more. **Band conditions › MUF** (or Both) reads
  KC2G's whole MUF map (prop.kc2g.com) every 15 minutes while a radio is
  connected and the app is in view; the MUF at your locator is worked out on
  the device, so your locator is not sent (KC2G's server sees only the
  device's network address, as any web server does). **Space weather** on
  the FTx tab (FTx › More, off by default) reads, every 10 minutes while the
  FTx tab shows and the app is in view, three public files whole: the Kiruna
  magnetometer's data for the day (www2.irf.se, Swedish Institute of Space
  Physics), NOAA SWPC's planetary K (services.swpc.noaa.gov) and KC2G's
  ionosonde list (prop.kc2g.com); the local K and the nearest ionosondes are
  worked out on the device, so your locator is not sent (each server sees only
  the device's network address). **Heard me** on the Spots tab, if you turn
  it on, asks retrieve.pskreporter.info who heard your callsign in the last
  30 minutes: your callsign goes in that query.
- **A DX cluster**, if you turn it on: the app connects to the cluster
  server you choose, signs in with your callsign and receives its spots.
  While a spot alert is on (Setup › Alert, since build 275) the app reads
  the same cluster under your callsign with a number after it (such as
  -7), and the public lists of POTA (api.pota.app) and WWFF
  (spots.wwff.co), also with no radio connected.
  When you tap **Spot** on the Log tab and confirm, the spot (the call,
  the frequency and the remark shown to you) goes to that cluster under
  your callsign, and the cluster publishes it to its users.
- **OksaSDR Alert's server** (alert.oksa.fi), only while you have chosen
  *Also when closed* in Setup › Alert (since build 275; off by default; for
  the iPhone, iPad, Mac and Android; on Windows and Linux the same choice
  keeps a small part of the app running on your own computer, which reads
  the public lists itself and uses no server of ours). A closed app cannot watch
  anything, so this server, run by the developer, reads the public spots
  for you and calls your device through Apple's push service or Google's.
  For that it keeps: the push address Apple or Google gives the app on this
  device, your alerts (the calls, countries, parks, bands and modes they
  hunt), the quiet hours with your time zone, the time until which you
  have muted the alerts (since build 281), your country and continent,
  and only if an alert needs them the countries you have worked on each
  band and short marks (parts of a hash) of the parks you have hunted. It
  gets no name, callsign, e-mail address or log. The device is known by a
  random number made in the app. The network address a request comes from
  is used only to slow down a caller in a hurry and is not stored.
  Cloudflare carries the encrypted connection to the server. Turning it off
  removes all of this from the server; so does 180 days without a word
  from the app, and Apple's or Google's word that the app is gone from the
  device. The alert itself (the station, its frequency and mode, why, and
  who spotted it) goes through Apple's or Google's push service.
- **A KiwiSDR receiver**, only while you choose one as a slice's receive
  antenna (**KIWI:** and its name, saved in Radio Setup › RX): the app
  connects to that receiver over the internet, names itself OksaSDR,
  sends the callsign set in Radio Setup › Radio as the listener's name and
  the slice's frequency, mode and filter, and receives its audio, S meter
  and waterfall. The receiver's operator sees your internet address, your
  callsign and what you listen to. **Find receivers…** only opens the
  public receiver list (kiwisdr.com) in your browser.
- **Another FlexRadio of yours**, only while you choose it as a slice's
  receive antenna (**FLEX:** and its name, added in Radio Setup › RX): the
  app connects to that radio as it does to the first one, on your network
  or over SmartLink, and receives its audio, S meter and display. Nothing
  goes to anyone else.
- **Speech recognition**, only while you use the voice button (**🎤**) on
  the Log tab or in Big buttons: the few seconds of you spelling a call are
  recorded by the app and recognised on the device by the app's own
  offline recogniser (Vosk), on an iPhone, iPad, Mac and Android alike, so
  nothing leaves the device. (Up to build 174 an iPhone, iPad or Mac used
  Apple's Speech framework, which may send the recording to Apple's speech
  service.) The app keeps neither the recording nor what was heard, beyond
  the call it puts into the field.
- **POTA (pota.app)**, only when you tap **Self-spot** on the Log tab and
  confirm: a spot of your own activation (your callsign, the park
  reference, the frequency, the mode and the comment shown to you) is sent
  to api.pota.app, which publishes it on pota.app. Nothing is sent
  otherwise.
- **POTA and WWFF park spots (pota.app, wwff.co)**, only if you turn on
  *POTA* or *WWFF* under Park spots on the View tab (off by default): the
  app reads their public lists of activators once a minute while a radio
  is connected. Only the request goes out (the app's name and version);
  no callsign or other data of yours is sent.
- **PSK Reporter**, only if you turn on *Report to PSK Reporter* on the
  FTx tab (off by default): the callsigns, locators, frequencies, SNR and
  times of the FT8 / FT4 stations this device decodes are sent to
  report.pskreporter.info with your callsign, your grid, the app's name
  and version, your radio's model (e.g. *FlexRadio FLEX-6600M*) and the
  antenna you type in Setup › FTx, if any, and are published there, as
  WSJT-X does.
- **A time server**, while FT8 / FT4 decoding runs: when it starts and
  every 30 minutes, the app asks the time (a standard NTP request, nothing
  about you is sent) from time.cloudflare.com, or when that does not answer
  from pool.ntp.org or time.google.com, and runs FT8 / FT4 on it, as an app
  cannot set the device's clock.
- **FreeDV Reporter** (qso.freedv.org): while the FreeDV tab is open the
  app fetches the list of stations on it (nothing about you is sent). Only
  if you turn on *Report to FreeDV Reporter* (off by default), while RADE
  is on, your callsign, your grid, the app's name and version, the
  frequency, when you transmit, the message you type there and the
  callsigns and SNR of the stations RADE hears are sent to qso.freedv.org
  and shown publicly there, as FreeDV does. When you tap *Request QSY*, your
  frequency and sideband go through the same server to the station you
  asked, with your callsign.
- **Wavelog or Cloudlog**, only if you enter your logbook's address and API
  key in Radio Setup › Logging: each QSO you log is sent to that logbook (your own
  server, or the one you use) with its ADIF fields. When you save, the app
  checks the key and reads the key's station locations from that logbook
  (their number, name and callsign) to check the station ID; they are only
  shown in Radio Setup and not kept. QSOs that could not be
  sent wait on the device until they can. With *Worked before from the
  logbook* on, the app also reads your QSOs back from that Wavelog
  logbook (its station locations and each QSO's call, band, mode, date,
  time and CQ zone) and keeps them on the device for worked-before;
  turning it off deletes them from the device.
- **QRZ.com Logbook**, only if you enter your logbook's API key in Radio
  Setup › Logging: each QSO you log is sent to your QRZ.com logbook (logbook.qrz.com)
  with its ADIF fields, and with *Worked before from the logbook* on, the
  app reads your logbook's QSOs back from it (each QSO's call, band, mode,
  date, time and CQ zone are kept on the device for worked-before).
  *Remove* deletes the key and those QSOs from the device.
- **A shared ADIF file**, only if you choose one in Radio Setup › Logging: the app
  reads the file you picked (in iCloud Drive, Google Drive, OneDrive or
  another storage you chose; it goes wherever that storage sends it) and
  adds each QSO you log to its end. The device keeps the system's
  permission to reach that one file and a copy of each QSO's call, band,
  mode, date, time and CQ zone from it; *Remove* deletes both.
- **Logger32**, only if you enter your PC's address in Radio Setup › Logging: each QSO
  you log is sent with its ADIF fields to Logger32 on that PC (your own
  computer, on your network or through your VPN). QSOs that could not be
  sent wait on the device until they can.
- **A logging program on your network** (WSJT-X UDP), only if you enter its
  computer's address in Radio Setup › Logging: each QSO you log is sent
  over UDP, as WSJT-X sends one, to that computer (your own, on your network
  or through your VPN), for a logger such as RUMlogNG or Log4OM.
- **An amplifier** (RF-KIT RF2K-S), only if you enter its address in Radio
  Setup › Amp: while the app is on screen and connected to a radio it reads
  the amplifier's state and meters from that address (your own device, on
  your network or through your VPN), and for up to 20 s in the background
  during a Tune you started. With Control the amplifier on, it also sends
  the changes you confirm there (Operate / Standby, the antenna, an error
  reset, and Standby before a Tune), and on its own Standby at your
  Disconnect when Standby at Disconnect is on (since build 254) and when
  the club drive limit stops a transmission (since build 256); nothing
  else is sent to it.
- **An Elecraft KPA1500**, only if you enter its address in Radio Setup ›
  Amp: while the app is on screen and connected to a radio it asks the
  amplifier for its readings and state over the amplifier's UDP server at
  that address (your own device, on your network or through your VPN).
  With Control the amplifier on, it also sends the changes you confirm
  there (Operate / Standby, the antenna, the ATU, its tune and the fault
  clear) over the amplifier's TCP connection, and on its own Standby at
  your Disconnect or from the club drive limit, as for the RF2K-S;
  nothing else is sent to it.
- **A KM3KM Mercury LUX** (Linux and Windows), only if you
  choose its serial port in Radio Setup › Amp: while the app is connected
  to a radio it reads the amplifier's state and meters over that USB
  serial port of your computer; nothing goes over a network. With Control
  the amplifier on, it also sends the changes you confirm there (Operate /
  Standby and the antenna); nothing else is sent to it.
- **A FlexControl knob** (Linux and Windows), only if you choose its
  serial port in Radio Setup › MIDI/Keys › FlexControl: the app reads its
  turns and button presses over that USB serial port of your computer and
  sends it nothing; what it learned stays in the app's settings on this
  device.
- **A 4O3A Power Genius XL or Tuner Genius XL** connected to your radio:
  while the app is connected to the radio it reads the device's status
  directly at the address the radio reports (or one you set in Radio Setup
  › Amp), on your own network or through your VPN. With Control on, it
  sends the changes you confirm on the Amp tab. A remote code the device
  asks for is kept only in this device's secure store (iOS Keychain,
  Android Keystore, the desktop's keyring on Linux, the Credential Manager
  on Windows) once the device has
  accepted it.
- **An antenna rotator** (since build 279), only if you set one up in Setup
  › Amp › Rotator: the app reads its heading from the address you gave,
  on your own network or through your VPN, while a radio is connected and
  the app is on the screen, and sends it a heading or a stop when you press
  the button. Nothing of it comes to the developer.
- **Station buttons** (since build 276), only if you make one for a radio on
  the start page: when you press it, the app opens the web address you gave
  it (HTTPS, or plain HTTP inside your own network or VPN only).
  That server sees your device's address and the name "OksaSDR", as with any
  web page; nothing of it comes to the developer. The app sends nothing
  unless you press the button, and does not follow the server to another
  host.
- **GitHub, for new versions** (the Android app from GitHub and, since
  build 236, the Linux AppImage, and since build 257 the Windows zip),
  unless turned off in Setup › App › New
  versions: at start and about once a
  day the app reads the latest release from GitHub's public API, to offer a
  newer beta; and, also with that setting off, whenever you ask for it
  (Check now there, or pulling the radio list down; since build 255). GitHub sees your device's address and the name "OksaSDR",
  nothing else. Download opens the release in your browser. The iPhone,
  iPad and Mac app does not do this (TestFlight and the App Store update
  it), nor does the app installed from Google Play (Play updates it).
  The Microsoft Store updates its own copy: that one asks GitHub nothing,
  and *Check now* opens its page in the Store.
- **GitHub, for the live translation's languages** (since 1.1 (285)), only
  when you press **Download** beside a language in Radio Setup › Audio: the
  app fetches that language's files from OksaSDR's own release on GitHub.
  GitHub sees your device's address and which files are fetched, nothing
  else. The translation itself uses no network.
- **Developer link** (hidden on the Log page, under a press and hold on its
  title), off unless turned on: for the developer's
  own devices; it sends the app's log, and screenshots when asked, to the
  address set there, and runs the test plans sent from there (taps,
  drags and readings of the screen; the app blocks transmitting while one
  runs, and keeps none of its screenshots).

The app contains no analytics, advertising, tracking or crash-reporting SDKs,
and it makes no other internet connections. FT8 / FT4 decoding and RADE run
on the device.

## Microphone

The microphone is used only to transmit through your radio (voice, RADE
digital voice) and to record voice keyer messages you choose to record. It
is open the whole time the app is connected to a radio, with this device's
microphone as the radio's input, and in front, once you have allowed it (on
an iPhone, an iPad and a Mac since build 221, on Android and Linux since
Android beta 123, on Windows from its first build, 257), so that PTT starts at once and the microphone's level
and audio chain can be set without transmitting. Since build 240 / Android
beta 135 its audio goes to your radio only while the radio transmits, and
the whole time while the radio's VOX is on (VOX listens to it); in receive it
stays on the device: measured for a Mic meter that is shown, otherwise
dropped unprocessed. In the builds before that it streamed to your radio
the whole time; the radio transmits only at PTT or by its VOX. iOS and
Android show their microphone indicators
for as long as it is open. In the background the microphone is closed unless the radio's
VOX is on, and on Android it is not held during a phone call. With a
Bluetooth headset as the app's hands-free set (Audio output *Auto*) it is
the headset's microphone, else the device's own. Before those builds the
microphone was open only while you held PTT or recorded, while the TX or
eSSB tab was shown, with VOX on, and on Android with a Bluetooth headset.
Transmitting from the device requires the radio's mic input to be set to
this device ("Use this device's microphone"). The audio goes only to your
radio and is not recorded or stored, except the voice keyer messages you
record yourself and the eSSB Recordings A–D (since build 258), which stay
on the device. iOS and Android ask for
microphone permission first.

OksaSDR on a watch: with Setup › App › **Watch** on, the phone's app sends the
frequency, the band, the mode, the meters and the radio's name to the OksaSDR
on the watch it is paired with, straight over Bluetooth (on an Apple Watch
through Apple's own connection between the iPhone and the watch). With **Talk
into** *Watch*, the watch's microphone is open only while you transmit with
PTT on the watch (while you hold it, or from the tap that turns it on to the
one that turns it off, also with the watch's screen dimmed), and for a
fraction of a second after it so that the last word is not cut; its audio goes
to the phone and from there to your radio. The watch stores none of it, and
nothing goes to anyone else. The watch asks for the microphone permission
first.

Receive recordings (since build 267): while the info row's record dot
records in the radio and *Keep a copy here* is on, the app writes the
receive audio it plays to a WAV file on this device. The files stay on the
device until you delete them; one leaves it only when you choose **Send**,
to the app you pick in the share sheet.

Live translation (since 1.1 (285), off unless you turn it on): the received
audio is turned into text and the text into English on this device, in the
app's memory. The audio, the words and the translation are not saved, not
written into the log and not sent anywhere; the lines are gone within two
minutes, or when you tune away. It reads received audio only, never your
microphone.

## Bluetooth

On an iPhone or iPad the app uses Bluetooth only when you pair a Bluetooth
MIDI controller (Radio Setup › MIDI/Keys › Pair a Bluetooth MIDI controller…),
through iOS's own pairing sheet; iOS asks for Bluetooth permission first.
On Android the same button makes the app search for Bluetooth MIDI
controllers for 15 seconds (Android has no pairing screen of its own for
them): Android asks for the *Nearby devices* permission first (on Android
11 and older *Location*, which Android requires for any Bluetooth search;
the app reads no location). The search looks only for devices offering
the Bluetooth MIDI service, and the app keeps the name and Bluetooth
address of a controller you use, so it can open it again by itself. The
controller's knob and button messages are read on the device and never
leave it. The controller's functions and its name are kept in the app's own
storage on your device.

## Camera and pictures

The camera is used only when you choose **Camera…** for an SSTV Send slot
(Digi tab › SSTV, a slot's press and hold), and only after you allow it
(on Android the phone's own camera app takes the picture and gives it to
the app; the app never runs the camera itself): the picture you take is kept in
the app's own storage on your device for that slot and leaves it only as
the SSTV signal you send over the radio. **Picture…** opens the system's
photo picker (on an iPhone or iPad Apple's, which gives the app only the
picture you choose, without access to your library) or file picker. The
app does not read your photo library and does not save into it.
**Background picture** (Controls › View, since build 275) opens the same
picker; the app keeps a copy of the picture you choose in its own storage,
shows it behind the spectrum and sends it nowhere. **Remove** deletes the
copy.

## Data stored on your device

The app keeps its settings in its own storage on your device. These are the
last radio address you entered, mic gain and similar operating preferences,
your own screen layouts (where each part of the screen goes), and an
identifier the radio uses to recognise this client. They never leave
your device, except as part of the normal connection to your radio.

- **The usage summary** (Setup › App › Usage summary, off by default):
  while you have it On, the app counts on the device when the summary
  began, app starts, connections (home network or SmartLink), minutes
  connected, in each mode and with FT8 / FT4 decoding or RADE, QSOs
  logged per mode, and the radio's model; it never holds your call,
  frequencies, the radio's serial or any address. You see it in full
  under the switch. The app never sends it: **Send to the developer**
  opens your mail app with it, and you send the mail or not. **Clear**
  empties it, and Off stops the counting.
- **Your QSO log** (the Log tab and FT8 / FT4 contacts) is an ADIF file on
  the device: in the app's folder in Files on iPhone and iPad, in
  Documents › OksaSDR on Android and on a computer. It leaves the device
  only when you share or move it yourself. The logs that **New log…**
  files away are ADIF files in a Logs folder beside it (on Android in the
  app's own storage), kept the same way until you delete them. **Delete
  all…** (since build 256) empties the log; the emptied log is kept out of
  sight in that Logs folder's .deleted folder, the last one only, until the
  next Delete all, and goes nowhere.
- **The drive limit** (Radio Setup › Amp, since build 256): the limits and
  the admin PIN, the PIN only as a salted hash (SHA-256), kept with the
  app's settings; and while the limit holds the radio, the radio's Max
  power and each band's power from before it, to put them back.
- **eSSB Recordings A–D** (the eSSB tab, since build 258): up to 30 s in
  each of four slots, both what the microphone heard and what the chain
  sent, kept as files in the app's own storage (an essb folder), with each
  slot's name and the settings it was made with in the app's settings.
  They never leave the device; Clear on a slot deletes it.
- **Your KiwiSDR receivers and other FLEX radios** (Radio Setup › RX): the
  names and addresses you save (for a SmartLink radio its serial number),
  kept with the app's settings.
- **The live translation's languages** (Radio Setup › Audio): the files of
  the languages you downloaded, in the app's own folder, on a phone or tablet
  outside its backup. **Remove** there deletes them. With the app's settings are
  kept the language in use, the number of lines, the text colours and the two
  choices beside them.
- **SSTV pictures** (Digi tab › SSTV): the pictures received and sent,
  kept as PNG files in an SSTV folder beside the log (the newest 100; in
  the app's folder in Files on an iPhone or iPad), and the Send slots'
  pictures. They leave the device only when you share one or send it over
  the radio.
- **Background picture** (Controls › View): a copy of the picture you
  chose, in the app's own storage; it never leaves the device, and Remove
  deletes it.
- **Sign-ins**: the SmartLink sign-in (one per account signed in), the
  QRZ.com password and the Wavelog / Cloudlog API key are kept in
  the device's secure store (Keychain on Apple devices, the desktop's
  keyring on Linux, the Credential Manager on Windows); a SmartLink
  password is never stored. The SmartLink accounts' e-mail addresses and
  names (as SmartLink gives them) and your favourite SmartLink radios are
  kept in the app's own storage, for the Connect page. So is the radio you
  connected to last (the way it was reached, its serial number or address
  and its name), for *At start › Last radio*; it stays on this device and
  an App setup does not carry it. The same holds for where your slice was
  when the last session ended (frequency, mode, filter, the radio's serial
  number or address, and the time), which puts the slice back at the next
  connect to that radio within two hours. And the radio's microphone input
  the app found at the connect (with the radio's serial number or address),
  which the app puts back when you disconnect; it is cleared once put back.
  pota.app's Hunter Log, when you paste it under Setup › Spots › Park
  spots (since build 236): the app reads the clipboard only on that tap
  and keeps the rows it reads (date, time, call, band, mode, park) in its
  own storage, to know the parks you have hunted; **Forget** deletes them.
  **Share ADIF** (Park numbers for Wavelog, since build 237) writes
  those rows into a file in the app's own storage and opens the system's
  share sheet on that tap only; the app sends it nowhere itself, where it
  goes is your choice there. pota.app's My Hunted Parks file, when you
  import it under Setup › Spots › Park spots (since build 237): the app
  reads only the file you choose, on that tap, and keeps its park
  references (nothing else of it) in its own storage, to know the parks
  you have hunted; **Forget** deletes them.
  LoTW confirmations (since build 238), when you save your LoTW user name
  and password under Setup › Logging: the user name is kept in the app's
  settings and the password in the platform's secure store (the iOS
  Keychain, Android's Keystore, the desktop's Secret Service, the Windows
  Credential Manager), and both
  go only to ARRL's LoTW (lotw.arrl.org) over HTTPS, in its report query,
  once a day and when you tap Read now. LoTW's answer (your confirmed
  QSOs: call, band, mode, date and time) is kept in the app's own storage,
  to know which DXCC are confirmed; **Remove** deletes the account and
  the confirmations.
- The in-app diagnostic log (what the app did: connections, commands sent
  to the radio, errors) is also written to a file in the app's own
  storage as it runs, so that after a crash the next start can show the
  run that crashed (Log says the previous run ended in a crash); each
  start replaces the run before the last. It stays on the device and is
  shared only if you copy or share it yourself, or tap Log › Send to the
  developer: that opens a mail in your own mail app, addressed to
  oh6oksa@gmail.com with the log (this run's and the previous run's)
  attached as a text file, and nothing
  is sent until you send that mail. The attached file stays in the app's
  own storage until the next Send to the developer replaces it (on Linux
  and Windows it is saved in your Documents folder as
  OksaSDR-log-….txt, to attach yourself).
- **Station buttons** (since build 276): the buttons' names and their
  addresses' host names are kept in the app's settings, the whole addresses,
  which can hold a key, only in the device's secure store (the iOS Keychain,
  Android's Keystore, the desktop's Secret Service, the Windows Credential
  Manager). They are in no log, report, app setup or layout file. Removing a
  button, or its radio from the list, deletes its address.
- **App setups** (Prof tab): a setup you save is a copy of the app's
  settings in the app's own storage; the passwords and keys it holds
  (QRZ.com, the logbooks' API keys, the 4O3A devices' codes) stay in the
  device's secure store under the setup's name. Not the SmartLink sign-in
  and not the voice keyer's recordings. **Export** writes the setup to a
  file and opens the share sheet: that file holds those passwords and keys
  as plain text, the app says so before it is made, and it goes only where
  you send it. **Import** reads a setup file you choose. Delete removes a
  setup and its keys.

Deleting the app deletes all of this data (on Android the copy of the log
in Documents › OksaSDR stays until you delete it). On Windows the app is a
folder you unpacked: its settings are in `%LOCALAPPDATA%\OksaSDR`, its run
log in the app's folder under `%APPDATA%`, and its secrets in the
Credential Manager; delete those to remove them with the folder.

## TestFlight

Apple's TestFlight service may collect usage information, crash reports and
any feedback you choose to send, as described in Apple's TestFlight terms and
privacy policy. If you send feedback, the developer receives it through App
Store Connect. That information is used only to fix problems in the app.

## Children

The app is a tool for licensed radio amateurs and is not directed at
children.

## Contact

Questions about this policy: oh6oksa@gmail.com

Last updated: 2027-01-02 (1.1 (285): the live translation and its languages; build 277: another FlexRadio of yours as a receive antenna; build 275: the background picture kept on the device; build 274: the app from Google Play gets its versions from Play, not GitHub; this policy opens in the app; build 258: eSSB Recordings A–D kept on the device; the PSK Reporter spot feed and Heard me listed; the amplifier's Standby at Disconnect and from the drive limit; build 256: Delete all keeps the last emptied log on the device; the drive limit's PIN as a salted hash; 2026-12-15: a check for a new version when you ask for one; 2026-12-07: SSTV: the camera and the photo picker for its Send slots, its pictures kept on the device; a KiwiSDR receiver as a slice's receive antenna; 2026-12-05: the open microphone's audio no longer sent to the radio in receive, only while the radio transmits or with VOX on; 2026-11-26: the microphone open the whole time the app is connected and in front, on every device; Android: the microphone held open for a Bluetooth headset while the app is in front; earlier: Forgot password? on the SmartLink sign-in; the radio used last, kept for At start › Last radio; Android: GitHub for new versions; the microphone with VOX and for the TX tab's meter, speech recognition on the device everywhere, SmartLink accounts and favourites, Bluetooth MIDI search on Android; the Elecraft KPA1500, Bluetooth MIDI controllers, App setups)
