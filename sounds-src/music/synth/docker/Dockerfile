# FluidSynth and the free FluidR3 General MIDI sound set, to render the garage's own nursery-tune arrangements.
FROM python:3.12-slim
RUN apt-get update && apt-get install -y --no-install-recommends fluidsynth fluid-soundfont-gm && rm -rf /var/lib/apt/lists/*
WORKDIR /work
