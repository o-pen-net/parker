#!/bin/bash
# First install over USB: the program and the song pack, in one go. Needed once, for a new board, or after a change
# of partitions/parker.csv (the layout of the flash cannot be changed by an update over Wi-Fi).
#   tools/flash_usb.sh <port> check     only reads the chip and its flash size; changes nothing
#   tools/flash_usb.sh <port> all       program (with its partition table) at 0x0 and the song pack at 0x710000
#   tools/flash_usb.sh <port> program   the program only (songs and settings are not touched)
#   tools/flash_usb.sh <port> songs     the song pack only
# <port> is the serial port of the board's LEFT USB socket (for example /dev/ttyUSB0). Build first:
#   docker run --rm -v "$PWD":/config ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055 compile parker.yaml
#   python3 tools/make_pack.py
# The settings area (0xf90000) is not written, so settings survive. The program image contains your Wi-Fi password:
# do not share it.
set -u
IMAGE=${ESPHOME_IMAGE:-ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055}
PORT="${1:-}"; WHAT="${2:-check}"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
APP="$HERE/.esphome/build/parker/build/firmware.factory.bin"; PACK="$HERE/dist/songs.pack"
[ -c "$PORT" ] || { echo "no such port: '$PORT'. Give the serial port of the garage's board (left USB socket)."; exit 2; }
tool() { docker run --rm --device "$PORT" -v "$HERE":/fw:ro --entrypoint esptool "$IMAGE" --chip esp32s3 --port "$PORT" "$@"; }
need() { [ -f "$1" ] || { echo "missing: $1 ($2)"; exit 2; }; }
case "$WHAT" in
  check)
    OUTP=$(tool --baud 115200 flash-id 2>&1); RC=$?
    printf '%s\n' "$OUTP" | grep -i -E "chip|MAC|flash size|error|fatal"
    [ "$RC" -eq 0 ] || { echo "FAILED: the chip could not be read (esptool exit $RC). Nothing was changed."; exit 4; }
    echo "Chip read. Nothing was changed." ;;
  all)
    need "$APP" "compile parker.yaml first"; need "$PACK" "run tools/make_pack.py first"
    tool --baud 460800 write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 /fw/.esphome/build/parker/build/firmware.factory.bin 0x710000 /fw/dist/songs.pack || { echo "FAILED. Run it again."; exit 4; }
    echo "DONE: program and song pack written and verified. The board restarts." ;;
  program)
    need "$APP" "compile parker.yaml first"
    tool --baud 460800 write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 /fw/.esphome/build/parker/build/firmware.factory.bin || { echo "FAILED. Run it again."; exit 4; }
    echo "DONE: program written and verified. The board restarts." ;;
  songs)
    need "$PACK" "run tools/make_pack.py first"
    tool --baud 460800 write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x710000 /fw/dist/songs.pack || { echo "FAILED. Run it again."; exit 4; }
    echo "DONE: song pack written and verified." ;;
  *) echo "use: check | all | program | songs"; exit 2 ;;
esac
