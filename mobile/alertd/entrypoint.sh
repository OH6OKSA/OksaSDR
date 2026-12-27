#!/bin/sh
# Starts the sender as an ordinary user that cannot reach the private
# networks around it: only the internet, and answers to who asked. The rules
# are the container's own; they need --cap-add NET_ADMIN. ALERT_FENCE=0
# leaves them out (a machine with nothing beside it).
set -eu

if [ "$(id -u)" != 0 ]; then
    exec oksasdr-alertd
fi

if [ "${ALERT_FENCE:-1}" = 1 ]; then
    ipt=iptables
    $ipt -w -L OUTPUT -n >/dev/null 2>&1 || ipt=iptables-legacy
    $ipt -w -F OUTPUT
    $ipt -w -A OUTPUT -o lo -j ACCEPT
    $ipt -w -A OUTPUT -m conntrack --ctstate ESTABLISHED,RELATED -j ACCEPT
    for net in 0.0.0.0/8 10.0.0.0/8 100.64.0.0/10 169.254.0.0/16 172.16.0.0/12 192.168.0.0/16 224.0.0.0/3; do
        $ipt -w -A OUTPUT -d "$net" -j REJECT
    done
    # No IPv6 way around it.
    if [ -e /proc/net/if_inet6 ]; then
        ip6="ip6tables${ipt#iptables}"
        $ip6 -w -F OUTPUT && $ip6 -w -A OUTPUT -o lo -j ACCEPT \
            && $ip6 -w -A OUTPUT -m conntrack --ctstate ESTABLISHED,RELATED -j ACCEPT && $ip6 -w -A OUTPUT -j REJECT
    fi
    echo "fence: private networks are out of reach ($ipt)" >&2
fi

exec setpriv --reuid=10063 --regid=10063 --clear-groups --bounding-set=-all --inh-caps=-all --no-new-privs oksasdr-alertd
