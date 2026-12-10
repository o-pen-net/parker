# Small container with mp3gain: changes the loudness of an MP3 without re-encoding it (it only rewrites the gain
# number in every frame, in steps of 1.5 dB). Built once: docker build -t parker-audio:local sounds-src/music/audio_tools
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends mp3gain && rm -rf /var/lib/apt/lists/*
