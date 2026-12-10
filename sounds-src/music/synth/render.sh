#!/bin/sh
# Render the three tunes to wav with FluidSynth inside docker (nothing is installed on the host).
cd "$(dirname "$0")"
for k in ${@:-wheels twinkle macdonald jingle wish deck silent}; do
  docker run --rm -v "$PWD":/work parker-synth:local fluidsynth -ni -g 0.7 -r 44100 -F /work/$k.wav /usr/share/sounds/sf2/FluidR3_GM.sf2 /work/$k.mid >/dev/null 2>&1
  ls -la $k.wav
done
