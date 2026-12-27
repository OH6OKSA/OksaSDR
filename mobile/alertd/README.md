# oksasdr-alertd: the sender of OksaSDR Alert

Reads public spots (a DX cluster with its skimmer spots, the POTA and WWFF lists) without a radio, judges them by each
device's own rules and calls the device through Apple's or Google's push service. It is a program of its own so that an
alert comes when the app is closed. The rules are the app's own code (`mobile/src/SpotRules.cpp`), so an alert means the
same in both.

## What it keeps

One file per device: the push address, the rules, the quiet hours and time zone, the countries worked per band and the
hunted parks as short marks (only for a rule that needs them), and a hash of the device's secret. No name, callsign,
e-mail or network address. Turning Alert off removes the file. A device not heard of in 180 days is removed, and so is
one whose app Apple or Google reports as gone. The alerts of the last 24 hours are in memory only.

## The door

HTTP on one port, meant to stand behind a tunnel or a proxy that does the encryption. The device chooses its id (a UUID)
and a secret of 32 to 128 characters, sent as `Authorization: Bearer SECRET`.

| Request | What it does |
|---|---|
| `PUT /v1/device/ID` | Registers or changes: `platform` (`apple`, `google`), `token`, `rules`, `quiet` {`on`, `from`, `to`} in minutes, `zone`, `offset`, `place` {`country`, `continent`}, `worked` {prefix: [bands]}, `parks` |
| `DELETE /v1/device/ID` | Removes everything of the device |
| `GET /v1/device/ID/recent` | The alerts of the last 24 hours, the quiet hours' too |
| `POST /v1/device/ID/snooze` | {`minutes`}: only to the list for a while |
| `POST /v1/device/ID/test` | One test alert |
| `GET /v1/health` | 200 while spots come in, 503 when none in 10 minutes |

A rule: `id`, `on`, `what` (`calls`, `needed`, `countries`, `newPark`, `places`) with its own list (`calls`, `countries`,
or `places`: a park or a summit, or the part before its dash or slash, such as `AU` or `VK1`), and if wanted `bands`,
`modes` (`CW`, `PHONE`, `DIGITAL` or one digital mode, such as `PSK`) and `from`. A summit is known when a cluster spot
names it: SOTA's own service takes only programs its team has approved.

Limits: 512 KB a request, 120 requests a minute and 20 new devices an hour from one address, 50 rules a device, one
alert per call and band in 30 minutes, 40 pushes an hour (the rest go to the list).

## The fence

The container's entry point puts up a firewall of its own before the program starts, and the program runs as an ordinary
user without any rights to change it: private networks are out of reach, only the internet and answers to callers are
left. It needs `--cap-add NET_ADMIN`. `ALERT_FENCE=0` leaves it out.

A name server on a private address is behind the fence too: give the container public ones, on a network of its own.

    docker network create oksasdr-alert
    docker run -d --name oksasdr-alert --network oksasdr-alert --dns 1.1.1.1 --dns 9.9.9.9 --restart unless-stopped --read-only --tmpfs /tmp \
        --cap-drop ALL --cap-add NET_ADMIN --cap-add SETUID --cap-add SETGID --cap-add SETPCAP \
        --memory 256m --pids-limit 64 -v DATA:/data -v SECRETS:/run/secrets:ro --env-file SETTINGS oksasdr-alertd

## Settings, from the environment

`ALERT_LOGIN` (the callsign and SSID for the cluster), `ALERT_CLUSTERS` (`host:port,host:port`, tried in turn),
`ALERT_AFTER_LOGIN` (`set/skimmer`), `ALERT_DATA` (`/data`), `ALERT_PORT` (8080), `ALERT_STATS_S` (600),
`ALERT_SILENT_S` (180), `APNS_KEY_FILE`, `APNS_KEY_ID`, `APNS_TEAM_ID`, `APNS_TOPIC`, `FCM_ACCOUNT_FILE`. The two key
files are mounted read only and are never part of the image or this repository.

## Figures

`/data/figures-YYYY-MM.csv`, a row every ten minutes: devices, spots by source, alerts, pushes accepted and refused, the
delay from spot to push (median and 95 %), the time taken by the rules, the longest silence of the cluster, memory and
processor time.

## Build and try

    docker build -f mobile/alertd/Dockerfile -t oksasdr-alertd .
    cmake -S mobile/alertd -B build-alertd && cmake --build build-alertd
    python3 mobile/alertd/tests/try.py build-alertd/oksasdr-alertd

The last one plays a cluster, the park lists, Apple and Google on this machine and checks the whole path.
