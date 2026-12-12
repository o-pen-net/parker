# How the sounds and shows are made

The finished sounds are in [sounds/](../sounds/README.md). This folder holds what makes them: `music/` for the tracks
and their shows, `voice/` for the games' spoken lines. Where every sound comes from, and its licence, is in
[THIRD_PARTY.md](../THIRD_PARTY.md).

## The song pack

The songs are not inside the program: they live in their own area of the flash, as one file, the song pack.
`./build.sh` builds it and puts it into the full image. To build it alone (needs Python 3):

    python3 tools/make_pack.py          # writes dist/songs.pack

How it gets to the board, over USB or over Wi-Fi: [tools/](../tools/README.md).

## Changing the music or the shows

The shows are written by `music/make_shows.py` into `include/show_data.h`, the track list blocks of `parker.yaml` and
`music/shows/*.json`, from the tracks in `sounds/` and the recordings' analysis. The original recordings are not
in this repository: `music/sources.json` and `music/sources_carols.json` say where each one comes from, and
`music/make_clips.py` cuts them. A show starts only if the song pack holds exactly the file the show was made
from. After a change: run `make_shows.py`, then `tools/make_pack.py`, compile, upload the program and send the pack.

A fresh clone cannot remake the shows as it is: `make_shows.py` reads the clips in `music/wav/`, which are made by
`make_clips.py` from the original recordings (download them from the links in the two source lists into
`music/orig/` and `music/orig_carols/`) and from the three tunes rendered by `music/synth/render.sh`. Without every
clip it stops and writes nothing, so the shows in this repository stay as they are. The tracks themselves
(`sounds/t_*.mp3`) and the song pack need none of this.

## The spoken lines

The games' spoken lines (`sounds/v_en_*.mp3`) are made by `voice/make_voice.py` with a text-to-speech model, in three
steps: every line in a few voices, a listening page of them, then the chosen voice at the level of Parker's other
sounds. Its first lines say what it needs. `voice/make_yaml.py` then writes the clips into `parker.yaml`.

| | |
|---|---|
| `music/make_shows.py` | writes the shows from the music itself |
| `music/shows/` | the shows' cues and curves per track, and `index.json`, the track list the song pack is built from |
| `music/beats/` | a track's beats, found once with librosa and kept, so `make_shows.py` does not need librosa again |
| `music/make_clips.py`, `music/clips.json` | cuts and levels the tracks from the original recordings, and its last report |
| `music/sources.json`, `music/sources_carols.json` | where each recording comes from |
| `music/synth/` | Parker's own arrangements of three nursery tunes: `make_tunes.py` writes the MIDI, `render.sh` renders it with FluidSynth in Docker |
| `music/audio_tools/` | a small Docker image with mp3gain, used by `make_clips.py` |
| `voice/make_voice.py` | makes the spoken lines |
| `voice/make_yaml.py` | writes the spoken lines into `parker.yaml` |
| `voice/chosen.json` | the voice the shipped lines were made with |
