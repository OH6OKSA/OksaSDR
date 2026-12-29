# Joining the OksaSDR test group

OksaSDR is tested through Apple's **TestFlight** (iPhone, iPad, Mac) by a
group of amateur radio operators, and as Android, Linux and (preview)
Windows betas anyone can download (see [Android](#android),
[Linux](#linux) and [Windows](#windows)). Anyone can join the TestFlight group with its
public link: **https://testflight.apple.com/join/NevPHEWt**. OksaSDR's own
site, **[oksasdr.com](https://oksasdr.com)**, has one button for each device. This page
explains what you need, how to join and what happens after you join.

## What you need

- **An iPhone or iPad** with iOS or iPadOS 18 or newer, a **Mac** with
  Apple silicon (the iPad app runs there through TestFlight), or an
  **Android** phone or tablet (Android 9 or newer, 64-bit ARM; see
  [Android](#android)), or a [Linux](#linux) or (preview)
  [Windows](#windows) computer.
- **A FlexRadio.** The FLEX-6400, FLEX-6600, FLEX-6600M, FLEX-8600 and
  Aurora AU-510 are in use by testers; other FLEX-6000/8000 models and
  Auroras should work. If yours is one of those, say so: reports on new
  models are especially welcome.
- **A way for the device to reach the radio**, any of these:
  - the same home network (the radio is listed on the Connect page, or
    enter its IP address);
  - **SmartLink**, from anywhere (sign in with your FlexRadio account);
  - your own VPN (WireGuard, OpenVPN, Tailscale, …).
- For transmit tests, a **dummy load** or low power, at least at first.

## How to join

**The quickest way: the public link.** On your iPhone, iPad or Mac, open
**https://testflight.apple.com/join/NevPHEWt**, install the free
**TestFlight** app from the App Store if asked, then tap **Accept** and
**Install**. Nothing needs to be sent first. A short email afterwards
(callsign, radio, what you would like to test) is still welcome: it helps
to know which radios and connections are being tested.

**Or by email:** send an email to **oh6oksa@gmail.com** with the subject
**"OksaSDR tester"** and these details, and you get an invitation by email:

1. **Your name and callsign.**
2. **The email address for the TestFlight invitation.** You can accept it
   with any Apple Account; it is easiest if it is the one you use on the
   device.
3. **Your device or devices**: model (e.g. iPhone 15, iPad Pro 12.9") and
   iOS/iPadOS version (Settings → General → About).
4. **Your radio**: model and SmartSDR firmware version (e.g. FLEX-6600M,
   4.2.18).
5. **How you will connect**: home network, SmartLink, or a VPN (which one).
6. **What you would like to test**: receive, phone (voice) transmit, CW,
   FT8 / FT4, RADE digital voice, logging, Bluetooth headset, keyboard,
   iPad and iPhone layouts, …

Template to copy:

```text
Subject: OksaSDR tester

Name and callsign:
Email for the TestFlight invitation:
Device(s) and iOS/iPadOS version:
Radio model and firmware version:
Connection (home network / SmartLink / VPN, which):
What I would like to test:
```

## What happens next

1. With the public link you are in at once. By email, you receive an
   invitation from TestFlight: install the free **TestFlight** app from the
   App Store, then open the invitation on your device and tap **Accept** and
   **Install**.
2. New builds arrive in TestFlight; it shows what is new in each one
   (*What to Test*) and updates with its **Update** button. **From 26.10.2
   to 1.x:** OksaSDR has a version number of its own since build 270 (1.0,
   then 1.1), as it is in Google Play and on its way to the App Store and, we
   hope, the Microsoft Store. 1.x is the newer one, and the old 26.10.2
   builds are closed. If TestFlight still shows 26.10.2, open OksaSDR there,
   tap **Previous Builds** › **Versions**, choose the newest 1.x and tap
   **Install**. Do not delete the app first: installed over the old one, it
   should keep your settings.
3. Each build works for 90 days, so keep updating.

The [user manual](MANUAL.md) (also the app's **Manual** button) describes
every function.

**Questions?** See [Questions and answers](FAQ.md), or ask our [AI support](https://oksasdr.oksa.fi/support), day and
night, in your own language. It answers from the user manual; an AI can be
wrong. When an answer does not fit, or you have an idea, use its **Feedback**
button.

## While testing

- **Start with receive.** Connect, check the spectrum, waterfall and audio.
- **Transmit at low power or into a dummy load first.** The app takes the
  radio's mic input to `PC` (this device's microphone) when it connects.
- **FT8 / FT4** (Controls › FTx): decode first, then answer a CQ at low
  power and check that the contact lands in the Log tab. Import your
  logbook (ADIF) on the Log tab so the colours show what is new for you.
- **RADE** (Controls › FreeDV): the station list shows who is on FreeDV
  Reporter; tap one to tune there and listen. *Report to FreeDV Reporter*
  puts you on qso.freedv.org while RADE is on.
- **Reporting a problem:** right after it happens, open **Log** in the top
  row (on an iPhone behind **⋯**) and tap **Send to the developer**: a mail to
  oh6oksa@gmail.com opens with the log attached (**Share** sends the file
  another way).
  Add the device model and what you were doing. The build number is in the
  app's top row. Screenshots or a screen recording help a lot.
- **Questions, tips and new builds:** the
  [OksaSDR Users group on Facebook](https://www.facebook.com/groups/1468327561855382)
  (for licensed radio amateurs; give your callsign when you join).
- Leave **Log → Developer link** off; it is only for the developer's own
  devices.

## Android

**From Google Play** (since 29 December 2026): open
[OksaSDR on Google Play](https://play.google.com/store/apps/details?id=fi.oh6oksa.oksasdr)
on the device and tap **Install**. No invitation is needed, and Google Play
brings the new versions by itself. Google checks each version first, so Play
can be some days behind: at the end of December 2026 it has 1.1 (274).

**The newest version as a file from GitHub:** needs no invitation either. It
installs over the one from Google Play, and keeps your settings.

1. On the phone, open
   **[github.com/OH6OKSA/OksaSDR/releases/latest](https://github.com/OH6OKSA/OksaSDR/releases/latest)**
   (always the newest version) and tap `OksaSDR-android-….apk` in the
   **Download** table at the top of the page (about 245 MB; the same file
   is under *Assets* at the foot of the page).
2. Open the downloaded file. If Chrome keeps it waiting, open ⋮ →
   *Downloads* and choose *Keep*.
3. Android asks to allow installing apps from the browser or file
   manager: allow it, then *Install*.
4. Open OksaSDR. On the first connect allow notifications and the
   microphone, so receive keeps going in the background and PTT can
   transmit; on phones that stop apps in the background, also set Setup ›
   App › Battery › Settings › Unrestricted (see the
   [manual](MANUAL.md#13-android)).

You need Android 9 or newer on a 64-bit ARM phone or tablet. A newer version
installs over the old one, and the app tells you when one is out
(*Android build N is out*, **Download**); Setup › App › New versions
shows the last check. The number in brackets after the version in the
app's top row is the build, the same on every platform from build 271 on
(before it Android, Linux and Windows showed their own beta number, the
last one 154). Report problems the same way as on the iPhone
(*Log → Send to the developer* or *Share*), and say "Android", your phone model and Android
version. An email to oh6oksa@gmail.com with what you would like to test is
welcome, but not needed to start.

## Linux

The same app for a Linux desktop (x86_64), from build 202 / beta 112 on
the same release page as the Android APK:

1. Open
   **[github.com/OH6OKSA/OksaSDR/releases/latest](https://github.com/OH6OKSA/OksaSDR/releases/latest)**
   and click `OksaSDR-linux-….AppImage` in the **Download** table at
   the top of the page (the same file is under *Assets* at its foot).
2. Allow it to run: a downloaded file is not a program until you say so,
   and without this a double-click does not start the app. In the file
   manager, right-click the file › *Properties* › *Permissions* and tick
   **Allow executing file as program** (Linux Mint; Ubuntu's Files calls
   it *Executable as Program*, KDE's Dolphin *Is executable*), or in a
   terminal: `chmod +x OksaSDR-*.AppImage`. This is needed once for each
   new version you download.
3. Start it with a double-click, or `./OksaSDR-*.AppImage` in a terminal.
4. Connect as on the other devices: the radio's address on your network,
   SmartLink, or your VPN.
5. The app tells when a newer version is out (*Linux build N
   is out*, **Download**); **Setup › App → New versions** turns the check
   off.

It runs on Ubuntu 22.04, Linux Mint 21 and newer (glibc 2.35 or later).
The SmartLink sign-in and other secrets go to the desktop's Secret
Service (GNOME Keyring or KWallet). Report problems as on the other
devices (*Log → Share*), and say "Linux" and your distribution.

## Windows

A preview for 64-bit Windows 10 and 11, from build 257 on the same
release page:

1. Open
   **[github.com/OH6OKSA/OksaSDR/releases/latest](https://github.com/OH6OKSA/OksaSDR/releases/latest)**
   and click `OksaSDR-windows-….zip` in the **Download** table (the
   same file is under *Assets* at the page's foot).
2. Unpack it: right-click the zip › *Extract All*. Nothing is installed;
   the folder is the app.
3. Start **OksaSDR.exe** in the unpacked folder. If SmartScreen says
   *Windows protected your PC*, click **More info › Run anyway**. With
   Smart App Control on (some new Windows 11 installations) Windows does
   not start it. If Windows' firewall asks, allow OksaSDR on private
   networks.
4. Connect as on the other devices: the radio's address on your network,
   SmartLink, or your VPN.
5. The app tells when a newer version is out (*Windows build N is out*,
   **Download**): unpack the new zip and start its OksaSDR.exe; your
   settings stay.

Report problems with *Log → Send to the developer*: it saves the report
in your Documents folder and copies the address; attach the file to a
mail, and say "Windows".

## Privacy

The app sends nothing about you to the developer by itself
([privacy policy](../../mobile/PRIVACY.md)). One choice of yours, off at
first, uses the developer's server: alerts *Also when closed* on an iPhone,
iPad, Mac or Android keep your alerts there, without your name or callsign,
until you turn it off (on Windows and Linux your own computer does that work
without the server). Joining
by the public link needs no email to the developer; an address sent by email
is used only to send the TestFlight invitation. As with any
TestFlight app, Apple shows the developer your name and email address, your
device model and iOS version, and the crash reports and feedback you choose
to send through TestFlight.

## Leaving the test group

Delete the app, or open TestFlight → OksaSDR → **Stop Testing**.
Send an email if you would like your address removed from the tester list.

OksaSDR is built on the AetherSDR engine. It is not affiliated with FlexRadio
and is not an official AetherSDR app. 73!
