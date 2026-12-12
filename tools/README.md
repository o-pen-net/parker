# Building and tools

## Building it yourself

You need Docker and Python 3. From the top folder:

    cp secrets.yaml.example secrets.yaml     # then write your Wi-Fi name and password into it
    ./build.sh 1.0.0

`build.sh` compiles `parker.yaml` with ESPHome in Docker, builds the song pack and writes two files:

- `dist/parker-<version>.bin`: everything for a new board in one file (bootloader, partition table, program, and the
  song pack at the offset of the "sounds" partition in `partitions/parker.csv`). Write it at 0x0 over USB.
- `dist/parker-<version>-update.bin`: the program alone, for updates over Wi-Fi.

The first compile downloads the ESP-IDF tool chain and takes a while. GitHub Actions tests and builds every push to
`main` and every pull request, and a tag like `v1.0.0` makes a release with both files.

`build.sh` uses ESPHome 2026.11.0 (`ghcr.io/esphome/esphome:2026.11.0`), the version this firmware is built and tested with. To try
another one, set `ESPHOME_IMAGE`, for example `ESPHOME_IMAGE=ghcr.io/esphome/esphome:stable ./build.sh`.

`secrets.yaml` is in `.gitignore`. A program built from `parker.yaml` contains your Wi-Fi password, so do not share the
files you build. Without a `secrets.yaml`, `build.sh` makes one from the example (the release files are built this
way): the board then cannot join a network, and about 90 seconds after it starts (ESPHome's `ap_timeout`) it opens
its own open network "Parker". Join it with a phone, and the page that opens lets you choose your Wi-Fi; the board
keeps that choice and uses it from then on. While nobody is on "Parker", a board that has not reached any Wi-Fi for 15
minutes restarts and tries again.

The time zone is not part of the build: every board, the release files included, starts on UTC, and the control page
sets the zone (Workshop, "Time zone"). "From the weather place", the default, takes the offset from each weather
reply, summer time included, and keeps the last one for the next start; a fixed offset is used as it is. With no
weather place set, the clock shows UTC.

The same build by hand, without `build.sh`:

    docker run --rm -v "$PWD":/config ghcr.io/esphome/esphome:2026.11.0 config parker.yaml
    docker run --rm -v "$PWD":/config ghcr.io/esphome/esphome:2026.11.0 compile parker.yaml
    python3 tools/make_pack.py          # writes dist/songs.pack

The build lands in `.esphome/build/parker/build/`: `firmware.factory.bin` for the first install, `firmware.ota.bin`
for updates over Wi-Fi.

## First install over USB

The first install, and any change of `partitions/parker.csv`, needs the USB cable: the flash layout cannot be changed
over Wi-Fi. Connect the board's LEFT USB-C socket (the one with the USB-to-serial chip; the program also logs there).

With `build.sh`'s full image, write `dist/parker-<version>.bin` at 0x0 with any ESP32 flasher, for example
[Espressif's web flasher](https://espressif.github.io/esptool-js/). Or, after building by hand, run:

    tools/flash_usb.sh /dev/ttyUSB0 check       # reads the chip, changes nothing
    tools/flash_usb.sh /dev/ttyUSB0 all         # the program and the song pack

The port name depends on your computer. `flash_usb.sh` runs `esptool` from the ESPHome image, writes
`firmware.factory.bin` at 0x0 and the song pack at 0x710000, and leaves the settings area alone. `program` and
`songs` write only one of the two.

## Updates over Wi-Fi

Program, from a downloaded release (`parker-<version>-update.bin`) or from `build.sh` (`dist/`):

    docker run --rm --network host -v "$PWD":/config ghcr.io/esphome/esphome:2026.11.0 upload parker.yaml --device parker.local --file dist/parker-<version>-update.bin

The file must be inside this folder (it is the container's `/config`). Without `--file`, `upload` sends the last
compile in `.esphome/`. If `parker.local` does not resolve, use the address your router gave the board. After an
update, leave Parker powered for at least a minute: if the new program does not keep running, the board goes back to
the previous one by itself. The firmware date on the control page (Workshop, under Parker's computer) shows which
build runs; the reading "Program slot" (in Home Assistant or ESPHome's own page) changes with every update that took.

Song pack (the program must already run on the board):

    python3 tools/send_pack.py parker.local dist/songs.pack

Parker takes a pack only while nothing plays or moves. If the transfer breaks off, Parker has no songs until
the pack is sent again; everything else keeps working. Do not send a program update while a pack is coming in.

Neither update path has a password: anyone on your home network can send a program or a song pack. The control page
has none either. Keep Parker on a home network you trust; an `ota:` password in `parker.yaml` protects program
updates only.

## Storage map

`storage_map.py` writes the "Storage map" reading (what takes the flash space) into `parker.yaml` from a saved
compile log:

    docker run ... compile parker.yaml 2>&1 | tee compile.log; python3 tools/storage_map.py compile.log

then compile once more.

## Previews on the computer

The light code also builds on a computer (`g++`), to look at every effect, scene and show without the board. From
the top folder:

    g++ -std=gnu++17 -O2 -Itests/stubs -o tools/host tools/host.cpp            # frames of every effect, scene and show
    python3 tools/sheets.py                                                    # pictures of them (needs Pillow and numpy)
    g++ -std=gnu++17 -O1 -Itests/stubs -o tools/games_lights_bin tools/games_lights.cpp && python3 tools/games_lights.py

The tests are in [tests/](../tests/README.md).

## The tools

| | |
|---|---|
| `test.sh` | builds and runs all the tests (see [tests/](../tests/README.md)) |
| `flash_usb.sh` | first install over USB |
| `make_pack.py` | builds the song pack from `sounds-src/music/shows/index.json` and the tracks in `sounds/` |
| `send_pack.py` | sends a song pack to Parker over Wi-Fi |
| `storage_map.py` | writes the storage map reading from a compile log |
| `make_test_sounds.py` | makes the short sounds (beep, tune, silence, sync, tok) |
| `parker_state.py` | prints Parker's readings for a while, presses nothing |
| `host.cpp`, `sheets.py` | the light effects, scenes and shows on a computer, and picture sheets of them |
| `games_lights.cpp`, `games_lights.py` | what the games paint on the 22 lights, as picture sheets |
