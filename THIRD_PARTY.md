# Third-party notices

Every sound and picture in this repository, where it comes from and under which licence. The firmware's own
code is under the MIT licence (see LICENSE).

## Music (the song pack, `sounds/t_*.mp3`)

The tracks are cut and levelled by `sounds-src/music/make_clips.py` (or rendered by `sounds-src/music/synth/`) and go to the board
in the song pack, not in the program. Source links: `sounds-src/music/sources.json` and `sounds-src/music/sources_carols.json`.

| File | What it is | Origin | Licence | Credit line |
|---|---|---|---|---|
| `t_william_tell.mp3` | Rossini: William Tell Overture, the final part | United States Marine Band, military band version (2000), transcribed by Wenzel Sedlak, director Timothy Foley. Wikimedia Commons: `File:Gioachino Rossini, William Tell Overture (military band version, 2000).ogg` | Public domain (work of the US federal government) | none required |
| `t_wheels.mp3` | The wheels on the bus | Own arrangement of the traditional tune, written as MIDI (`sounds-src/music/synth/make_tunes.py`) and rendered with the FluidR3_GM sound font | Arrangement: written for this project. Sound font: MIT (FluidR3_GM by Frank Wen) | none required |
| `t_macdonald.mp3` | Old MacDonald had a farm | as above | as above | none required |
| `t_twinkle.mp3` | Twinkle, twinkle, little star | as above | as above | none required |
| `t_jingle.mp3` | Jingle bells | Kevin MacLeod (incompetech.com), "Jingle Bells" (ISRC USUAN1100187), via Wikimedia Commons | CC BY 3.0 | "Jingle Bells" by Kevin MacLeod (incompetech.com), licensed under Creative Commons: By Attribution 3.0, http://creativecommons.org/licenses/by/3.0/ |
| `t_wish.mp3` | We wish you a merry Christmas | Kevin MacLeod (incompetech.com), "We Wish You a Merry Christmas" (ISRC USUAN1100369), via Wikimedia Commons | CC BY 3.0 | "We Wish You a Merry Christmas" by Kevin MacLeod (incompetech.com), licensed under Creative Commons: By Attribution 3.0, http://creativecommons.org/licenses/by/3.0/ |
| `t_deck.mp3` | Deck the halls | United States Air Force Band and Singing Sergeants, concert band, arranged by Peter Knight. Wikimedia Commons: `File:Deck the Halls (USAFB Concert Band).ogg` | Public domain (work of the US federal government) | none required |
| `t_silent.mp3` | Silent night | United States Air Force Band of Mid-America, Starlifter and Roots in Blue (2020). Wikimedia Commons: `File:Silent Night (2020) - Starlifter and Roots in Blue - United States Air Force Band of Mid-America.mp3` | Public domain (work of the US federal government) | none required |
| `t_tannenbaum.mp3` | O Tannenbaum | United States Air Force Band, Singing Sergeants. Wikimedia Commons: `File:O Tannenbaum - Singing Sergeants - United States Air Force Band.mp3` | Public domain (work of the US federal government) | none required |

If you publish a song pack or a video with the two Kevin MacLeod tracks, carry their credit lines with it. The
`sources.json` file also lists recordings that are not in this firmware (marked `off=True` in `sounds-src/music/make_shows.py`).

## Animal sounds (`sounds/a_*.mp3`)

Cut to about 1.6 s and levelled for the animals game. Licences as stated on each source page.

| File | Origin | Author | Licence |
|---|---|---|---|
| `a_cow.mp3` | Freesound 177253, "Cow moos", https://freesound.org/people/JosephSardin/sounds/177253/ | JosephSardin | CC0 1.0 |
| `a_chicken.mp3` | Wikimedia Commons, `File:Chickens demanding food.ogg` | alys | Public domain |
| `a_pig.mp3` | Freesound 233177, "Pig - Grunt and Squeal 4", https://freesound.org/people/JarredGibb/sounds/233177/ | JarredGibb | CC0 1.0 |
| `a_dinosaur.mp3` | Freesound 610801, a bull's call, https://freesound.org/people/JakobGille/sounds/610801/ | JakobGille | CC0 1.0 |
| `a_dog.mp3` | Wikimedia Commons, `File:Voice Test Error.wav` (dogs barking) | Kineticsquid | CC0 |
| `a_cat.mp3` | Wikimedia Commons, `File:Socks Clinton meow.wav` | William J. Clinton Presidential Library | Public domain |
| `a_duck.mp3` | Wikimedia Commons, `File:Ducks snatching.ogg` | Bert76 | CC0 |
| `a_horse.mp3` | Wikimedia Commons, `File:Horse sound effect.wav`, https://commons.wikimedia.org/wiki/File:Horse_sound_effect.wav | Zagzav12 ("Own work") | CC0 |
| `a_sheep.mp3` | Wikimedia Commons, `File:Corner of a sheep field in summer.ogg` | earthcalling | Public domain |
| `a_goat.mp3` | Wikimedia Commons, `File:Herd of goats bleating.ogg` | stephan | Public domain |
| `a_frog.mp3` | Freesound 573584, "Croaking Frogs", https://freesound.org/people/Breviceps/sounds/573584/ | Breviceps | CC0 1.0 |
| `a_lion.mp3` | Freesound 675442, "Lion snarls & roars 3", https://freesound.org/people/craigsmith/sounds/675442/ | craigsmith | CC0 1.0 |
| `a_elephant.mp3` | Freesound 527845, "Elephant Trumpets Growls", https://freesound.org/people/D.jones/sounds/527845/ | D.jones | CC0 1.0 |
| `a_monkey.mp3` | Freesound 67361, "Affen schreit", https://freesound.org/people/Bidone/sounds/67361/ | Bidone | CC0 1.0 |
| `a_bee.mp3` | Freesound 512663, "BUMBLEBEE", https://freesound.org/people/Robak1974/sounds/512663/ | Robak1974 | CC0 1.0 |
| `a_owl.mp3` | Freesound 763652, "Owl Recording", https://freesound.org/people/smllfrey84/sounds/763652/ | smllfrey84 | CC0 1.0 |
| `a_fish.mp3` | Freesound 464187, "burbujas_bubbles", https://freesound.org/people/JavierSerrat/sounds/464187/ | JavierSerrat | CC0 1.0 |
| `a_rabbit.mp3` | A short silence: the rabbit has no sound | written for this project | none needed |

## Spoken lines (`sounds/v_en_*.mp3`)

| File | What it is | Origin | Licence |
|---|---|---|---|
| `v_en_*.mp3` (55 files) | The games' spoken lines in English (deliveries, counting, weather, good night, the names of the animals and fruits). The texts are in `sounds-src/voice/make_voice.py`. | Made with the Kokoro-82M v1.0 text-to-speech model (voice "heart", sid 3) through sherpa-onnx, by `sounds-src/voice/make_voice.py` | Kokoro model: Apache 2.0. Courtesy credit: "English voice: Kokoro-82M (Apache 2.0)" |

## Parker's own short sounds

| File | What it is | Origin | Licence |
|---|---|---|---|
| `beep.wav` | two short tones (sound test) | synthesised, `tools/make_test_sounds.py` | written for this project |
| `tune.wav` | a short rising tune (sound test) | synthesised, `tools/make_test_sounds.py` | written for this project |
| `silence.wav` | 0.15 s of silence, played at start-up | synthesised, `tools/make_test_sounds.py` | written for this project |
| `sync.mp3` | a 1 kHz tone for the sound delay measurement | synthesised, `tools/make_test_sounds.py` | written for this project |
| `tok.mp3` | two wooden notes for a delivered parcel | synthesised, `tools/make_test_sounds.py` | written for this project |

## Pictures on the screens (`*_art.h`)

The one-bit pictures for the two screens (eyes, clock and weather scenes, animals, fruits, the William Tell story
and the picture engine's sets) were made from images generated with PixelLab (pixellab.ai), then thresholded,
cleaned and partly redrawn by hand. Some fruit shapes were drawn by hand.

## ESPHome

The firmware is built with ESPHome (https://esphome.io), version 2026.11.0, which `build.sh` fetches at build time as
its Docker image
`ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055`.
ESPHome is not included in this repository. Its licence
(its LICENSE file) puts its C++ runtime (the `.c`, `.cpp`, `.h`, `.hpp`, `.tcc` and `.ino` files) under GPL 3 and the
rest, its Python code included, under MIT. The runtime is compiled into every program file, so a compiled file (for
example `parker-<version>.bin`) is covered by GPL 3 as a whole; Parker's own code stays MIT, which GPL 3 allows.

If you hand someone a compiled file, GPL 3 asks you to make its complete corresponding source available to them (its
section 6 lists the accepted ways, for example a link next to the file to where the source is kept): this repository
at the commit the file was built from, ESPHome's source at the same version
(https://github.com/esphome/esphome/tree/2026.11.0), and the libraries that version fetches when it builds (ESP-IDF
and its components, each under its own licence, mostly Apache 2.0), with a copy of the [GPL 3 text](COPYING). Building with
another ESPHome version (`ESPHOME_IMAGE`) means pointing to that version's source instead. The releases on GitHub are
built from their tagged commit with the pinned version. The [first release](https://github.com/o-pen-net/parker/releases/tag/v1.0.0) points
to [the v1.0.0 source](https://github.com/o-pen-net/parker/tree/v1.0.0), including the build script and song sources.

## Software used to make the files

| What | Licence |
|---|---|
| ESPHome 2026.11.0 (the firmware framework, not included here; a compiled firmware contains it) | its C++ runtime GPL 3, its Python code MIT (ESPHome's LICENSE file) |
| FluidR3_GM sound font, used to render the three synth tunes | MIT |
| Kokoro-82M text-to-speech model | Apache 2.0 |
| sherpa-onnx (runs the speech models) | Apache 2.0 |
| open-meteo.com (weather data, asked by the board at run time) | data under CC BY 4.0, see below |

## Weather data

The weather on the screens, and the place's offset from UTC for the clock, come from the Open-Meteo API
(https://open-meteo.com/), asked by the board at run time. Weather data by Open-Meteo.com, licensed under
Creative Commons Attribution 4.0 International (CC BY 4.0, https://open-meteo.com/en/licence). The tests hold
real Open-Meteo replies as fixtures (`tests/test_weather.cpp`, `tests/test_clock_zone.cpp`), under the same
licence and attribution.
