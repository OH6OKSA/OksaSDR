# The sender of OksaSDR Alert. Built from the repository's root:
#   docker build -f mobile/alertd/Dockerfile -t oksasdr-alertd .
FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates cmake g++ ninja-build qt6-base-dev libssl-dev libsqlite3-dev
COPY . /src
RUN cmake -S /src/mobile/alertd -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /build && strip /build/oksasdr-alertd

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates iptables tzdata libqt6core6t64 libqt6network6 libssl3t64 libsqlite3-0 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --uid 10063 --no-create-home --shell /usr/sbin/nologin alert \
    && install -d -o alert -g alert -m 700 /data
COPY --from=build /build/oksasdr-alertd /usr/local/bin/
COPY mobile/alertd/entrypoint.sh /usr/local/bin/entrypoint.sh
# The settings files the shared code may write go beside the data.
ENV HOME=/data XDG_CONFIG_HOME=/data/config XDG_DATA_HOME=/data/share XDG_CACHE_HOME=/data/cache LANG=C.UTF-8
VOLUME /data
EXPOSE 8080
# Starts as root only to put the fence up, then gives everything away.
ENTRYPOINT ["entrypoint.sh"]
