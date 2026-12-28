// The second FlexRadio as a receive antenna (roadmap 413 d) must never be able
// to transmit, whatever a later change asks of it.
#include "../src/ReceiveOnlyCommands.h"

#include <cstdio>

int main()
{
    using AetherSDR::mobile::receiveOnlyCommand;
    const char* yes[] = {
        "client ip", "client program OksaSDR", "client gui", "client udpport 53802", "keepalive enable", "ping",
        "client set enforce_network_mtu=1 network_mtu=1450", "sub slice all", "sub pan all", "sub meter all",
        "display panafall create x=100 y=100", "display panafall set 0x42000001 line_duration=1", "display pan set 0x40000001 center=7.1 bandwidth=0.2",
        "display pan remove 0x40000001", "slice create pan=0x40000001 freq=7.100000", "slice remove 2",
        "slice tune 1 7.100000 autopan=0", "slice set 1 tx=0", "slice set 1 mode=LSB", "filt 1 -2800 -100",
        "stream create type=remote_audio_rx compression=OPUS",
    };
    const char* no[] = {
        "xmit 1", "xmit 0", "transmit tune 1", "transmit set rfpower=100", "slice set 1 tx=1", "slice set 1 tx=1 mode=LSB",
        "slice set 1 mode=LSB tx=1", "slice set 1 rfgain=8", "slice create pan=0x40000001 freq=7.1 tx=1",
        "stream create type=remote_audio_tx", "stream create type=dax_tx", "stream create type=netcw", "stream create netcw",
        "cw key 1", "cw ptt 1", "cwx send \"CQ\"", "atu start", "amplifier set 0x1 operate=1", "interlock create type=ACC",
        "client disconnect 0x1", "client gui 0x1", "client bind client_id=1", "radio reboot", "radio set callsign=X", "profile global load X",
        "memory apply 1", "tnf create freq=7.1", "sub tx all", "", " ", "slice set 1 mode=LSB\nxmit 1", "sub pan all\rxmit 1",
        "display pan set 0x40000001 center=7.1\nxmit 1",
    };
    int bad = 0;
    for (const char* c : yes) {
        if (!receiveOnlyCommand(QString::fromLatin1(c))) { std::printf("FAIL refused: %s\n", c); ++bad; }
    }
    for (const char* c : no) {
        if (receiveOnlyCommand(QString::fromLatin1(c))) { std::printf("FAIL let through: %s\n", c); ++bad; }
    }
    std::printf("receive only: %zu commands, %d failures\n", sizeof(yes) / sizeof(*yes) + sizeof(no) / sizeof(*no), bad);
    return bad ? 1 : 0;
}
