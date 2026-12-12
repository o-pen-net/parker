# Building and tools

## Building it yourself

You need Docker and Python 3. For a public build, start in a clean checkout without a `secrets.yaml`.

    ./build.sh 1.0.0

`build.sh` compiles `parker.yaml` with ESPHome in Docker, builds the song pack and writes two files:

- `dist/parker-<version>.bin`: everything for a new board in one file (bootloader, partition table, program, and the
  song pack at the offset of the "sounds" partition in `partitions/parker.csv`). Write it at 0x0 over USB.
- `dist/parker-<version>-update.bin`: the program alone, for updates over Wi-Fi.

The first compile downloads the ESP-IDF tool chain and takes a while. GitHub Actions tests and builds pushes to
`main`, pull requests and version tags with read-only permissions. Only pushing a tag like `v1.0.0` runs the
release job. It publishes these same two files with their SHA-256 in the notes and in `SHA256SUMS`. To check both
downloads, put them beside `SHA256SUMS` and run `sha256sum -c SHA256SUMS` there.

`build.sh` and `tools/flash_usb.sh` use ESPHome 2026.11.0. Use the same image for the commands below.

    IMAGE=ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055

You can override `ESPHOME_IMAGE` for a local build. If there is no `secrets.yaml`, `build.sh` copies
`secrets.yaml.example` as for a release. For a personal build you can put your own Wi-Fi details in
`secrets.yaml`. Keep that file and both binaries private. They contain your password.

After about 90 seconds without your Wi-Fi, Parker opens its own network **Parker**. Its 12-character password
is random for each board. The eyes show it while that network is up. On a bare board, open a USB serial
monitor on the left socket at 115200 baud. The network name and password print when setup starts.
If you missed them, tap RESET with the monitor open and wait for setup again. Keep the serial log private.

Join Parker with a phone and choose your home Wi-Fi on the setup page (`http://192.168.4.1/`). Enter your
home password there. If Parker has no connection and nobody is on the setup network for 15 minutes, it
restarts and tries again. On your home Wi-Fi, open the control page at `http://parker.local/` or the
board's IP address. Parker refuses other names such as `parker.lan` with HTTP 403.

The time zone is not part of the build: every board, the release files included, starts on UTC, and the control page
sets the zone (Workshop, "Time zone"). "From the weather place", the default, takes the offset from each weather
reply, summer time included, and keeps the last one for the next start; a fixed offset is used as it is. With no
weather place set, the clock shows UTC.

To build by hand, start with a copy of `secrets.yaml.example` named `secrets.yaml`. Then run

    docker run --rm -v "$PWD":/config "$IMAGE" config parker.yaml
    docker run --rm -v "$PWD":/config "$IMAGE" compile parker.yaml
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

A normal reinstall keeps Wi-Fi, the setup password, microphone choice and weather place. Before handing Parker
on, choose **Erase everything first** in the [Parker installer](https://o-pen.net/parker/install/) and install
the public version. A personal build still contains your credentials after an erase.

If upgrading from an earlier development build, you may need to set up Wi-Fi once more. This version
remembers the network you chose on the setup page across updates. It takes precedence over credentials in
a personal build.

## Updates over Wi-Fi

**Hold both pads together for 5 seconds** before sending a program or song pack. The open padlock and **OPEN**
on the eyes mean the workshop is unlocked. It locks after 10 minutes or on restart. During that time anyone
on your network can send songs or turn the microphone on. Use a network you trust. Anyone with the page can
always play and switch the microphone off.

**Firmware needs an update code too.** Each unlock gives a fresh 8-character code under **OPEN** and
prints it in the USB serial log. It works only for that unlock. Keep it private. The 12-character setup
password is only for joining Parker's network. Neither appears on the control page.
If Wi-Fi is restarting, wait for the code. Holding both pads again replaces the previous code.
Keep the command history on your computer private too.

For the first release, put `parker-1.0.0-update.bin` in `dist/`. Use the program alone for Wi-Fi updates.
Replace `CODE` with the current update code. ESPHome 2026.11.0 accepts `--ota-password` only with a
prebuilt upload. Leave out the YAML file.

    IMAGE=ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055
    docker run --rm --network host -v "$PWD":/config:ro "$IMAGE" upload --device parker.local --file /config/dist/parker-1.0.0-update.bin --ota-password CODE

Use your own version number for another build. If `parker.local` does not resolve, use the address your router
gave the board. Leave Parker powered for at least a minute after updating. A failed start can bring the old
program back. Check the firmware date on the Workshop tab. In safe mode the pads cannot unlock the workshop.
Recover over USB.

To send songs, unlock again after a restart. Stop playback and let the motors finish before running

    python3 tools/send_pack.py parker.local dist/songs.pack

The board holds the new pack in memory until it arrives in full and checks against the sender's SHA-256.
A broken transfer leaves the old songs in place. If there is too little free memory, use `tools/flash_usb.sh`
with `songs`. Once writing starts, keep power connected and let it finish before updating the program.
A failed flash write can leave the board without songs until you send the pack again. Only use packs you trust.
The checksum checks the transfer. It cannot tell who sent the pack.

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
