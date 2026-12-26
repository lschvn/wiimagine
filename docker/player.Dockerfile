# Dolphin without a screen: plays each new game before it reaches the Wii.
FROM debian:trixie-slim
RUN apt-get update \
 && apt-get install -y --no-install-recommends dolphin-emu libgl1-mesa-dri libegl1 mtools xvfb xauth \
 && rm -rf /var/lib/apt/lists/*
RUN useradd -m player
COPY play.sh /usr/local/bin/play
USER player
WORKDIR /home/player
ENTRYPOINT ["/usr/local/bin/play"]
