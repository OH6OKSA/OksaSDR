# OksaSDR in Google Play

The store listing's texts (en-US) and the answers Play Console asks for, kept
here so every release uses the same ones (roadmaps 333, 523, 548). Package
`fi.oh6oksa.oksasdr`, a free app of Oksa Consulting Oy's organization account.

| File | Play Console field | Limit |
|---|---|---|
| `en-US/title.txt` | App name | 30 |
| `en-US/short_description.txt` | Short description | 80 |
| `en-US/full_description.txt` | Full description | 4000 |

Pictures: the icon 512 x 512, the feature graphic 1024 x 500, phone pictures
9:16 (1080 x 1920) and tablet pictures 16:9 (2560 x 1440), rendered from the
build that is submitted, with nothing private in them.

Store settings: category **Tools**, no tags for games; contact e-mail the
OksaSDR mailbox, the web site and the privacy policy as in the App Store
(`mobile/appstore/en-US/support_url.txt`, `privacy_url.txt`).

## App content

| Form | Answer | Why |
|---|---|---|
| Privacy policy | `mobile/PRIVACY.md` on GitHub | public, names every service |
| App access | All of it is open without signing in | the built-in demo radio; SmartLink and the logbooks are the user's own accounts with others |
| Ads | No | there are none |
| Target audience | 13 and over | not made for children; transmitting needs a licence |
| Government, financial, health, news app | No | |
| Trader | Yes, Oksa Consulting Oy | the EU's Digital Services Act, as in the App Store |

**Content rating:** category *Utility, productivity, communication or other*.
No violence, sexuality, language, drugs, gambling or purchases. The users can
talk and write to each other (amateur radio: voice, JS8, spots): **yes**. The
exact position is not shared; the locator the user has typed (about 5 x 7 km)
goes to the public reporters only when they are turned on.

## Data safety

Google counts everything that leaves the device as *collected*, also when it
goes to a service the user has turned on and nothing reaches the developer
(the App Store does not, so the answer there is "Data Not Collected"). So here:
**collects: yes; shares: no** (each transfer is the user's own action, which
Google does not count as sharing).

| Data type | What it is | Optional | Purpose |
|---|---|---|---|
| Approximate location | the locator, to PSK Reporter and FreeDV Reporter when turned on | yes | app functionality |
| E-mail address | the SmartLink sign-in, to FlexRadio; not kept by the developer | yes | app functionality |
| User IDs | the callsign, to the reporters, the DX cluster, POTA, a KiwiSDR; the sign-in to SmartLink, QRZ.com | yes | app functionality |
| Voice or sound recordings | the microphone, to the user's own radio (open while connected and in front, so that its level can be set); not kept | yes | app functionality |
| Device or other IDs | the address Google gives the app for notifications, to the OksaSDR alert sender when *Also when the app is closed* is on (since 1.1 (281) in Play); kept until the alerts are turned off | yes | app functionality |
| Other user-generated content | the logged contacts, to the user's own logbook; spots; the message in FreeDV Reporter | yes | app functionality |

*Encrypted in transit:* **no**, as a DX cluster, PSK Reporter and the radio on
the home network use protocols without encryption. *Deletion:* the developer
holds no data; what a service has published is that service's to delete.
No analytics, advertising or crash-reporting SDKs.

## Foreground service

Type *mediaPlayback*: the radio's receive audio goes on while the app is in the
background, with a notification that ends it. Play asks for a short video of
this.
