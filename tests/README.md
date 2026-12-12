# Tests

`tools/test.sh` builds the song packs, builds every test here and the previews in `tools/`, runs them, and ends with
a summary line; it exits with a failure if any step failed. It needs g++, OpenSSL's development files, Python 3 and
Pillow (Debian or Ubuntu: `sudo apt install g++ libssl-dev python3-pil`) and takes about a minute. GitHub runs it on
every push to `main`, every pull request and every release tag, before building the firmware.
The control page test runs when Node.js is installed. It needs no extra packages.

The tests build the firmware's own headers from `include/` for a computer, with the stand-ins in `stubs/` for the
board's parts:

| | |
|---|---|
| `test_games.cpp` | every game played through on a made-up clock: what the games ask of doors, gate and spoken lines, when, and what the lights show |
| `test_engine.cpp` | "Borrow my engine": a made-up recording must be cut, levelled and played back at three speeds; a silent one is refused |
| `test_weather.cpp` | reading open-meteo's answer (a real one; weather data by Open-Meteo.com, CC BY 4.0), the eight kinds of weather, answers that must be refused, when to ask again |
| `test_clock_zone.cpp` | the clock's time zone: offsets and zone names from real replies (negative, half and three-quarter hours), replies without a usable offset, the 41 choices (the same in `parker.yaml`), the kept offset after a restart, place or fixed, a cleared place |
| `test_volume.cpp` | the volume scale: each setting up to 100 % at the level it was made for, 120 % 9 dB louder |
| `test_workshop.cpp` | taps, repeated holds, the ten-minute timer across clock rollover, microphone starts and stops, and the update code beside the setup details on each eye |
| `test_settings.cpp` | restoring valid travel settings and refusing locked or out-of-range changes |
| `test_panel.js` | the control page's lock messages, microphone and song switches, clear location and the token on each command |
| `test_network.cpp` | both password lengths and their alphabet, fresh boot keys, saved setup passwords, delayed radio startup, changing and withdrawing update codes, allowed hosts, control and setup requests, and quoting network names |
| `test_pack.cpp` | the song pack's index check, against real packs and damaged ones |
| `test_pack_upload.cpp` | the real sender and receiver on a simulated flash area, including refusal while locked, a broken transfer, bad checksum, memory shortage and flash faults |
| `send_pack_local.py` | runs `tools/send_pack.py` through two local pipes for `test_pack_upload.cpp`, without opening a network port |
| `stubs/` | stand-ins for ESP-IDF, FreeRTOS, mbedTLS and ESPHome parts, and for the screens (`stage.h`, `zoo.h`) |

The build line of each is in `tools/test.sh`; for example, from the top folder:
`g++ -std=gnu++17 -Wall -Wextra -O1 -Itests/stubs -o test_games tests/test_games.cpp && ./test_games`.
`test_pack` takes the packs to check as arguments, `test_clock_zone` optionally `parker.yaml` (to check its options), and `test_pack_upload` a pack and a second pack with fewer songs;
run `test_pack_upload` from the top folder so it can find `tests/send_pack_local.py`.
