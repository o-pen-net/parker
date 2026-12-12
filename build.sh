#!/bin/bash
# Build Parker:   ./build.sh [version]
# Writes dist/parker-<version>.bin (write it at address 0x0 over USB: bootloader, partition table, program and the
# song pack) and dist/parker-<version>-update.bin (the program alone, for updates over Wi-Fi).
# Needs Docker (ESPHome and esptool run in the ESPHome image) and python3. See tools/README.md.
set -eu
cd "$(dirname "$0")"
VER=${1:-dev}
IMAGE=${ESPHOME_IMAGE:-ghcr.io/esphome/esphome:2026.11.0@sha256:6351ae811202064bb3eb49dde982609b47acd523103a66d7b9c5c1431beea055}
CSV=partitions/parker.csv
if [ ! -f secrets.yaml ]; then
  cp secrets.yaml.example secrets.yaml
  echo "note: no secrets.yaml, so it was made from secrets.yaml.example. This build does not know your Wi-Fi:"
  echo "      the board opens its own network \"Parker\" with a password on the eye screens (see tools/README.md)."
fi
# where the song pack goes, from the partition table
part() { awk -F, -v n="$1" -v c="$2" '$1 ~ "^"n"[ \t]*$" { gsub(/[ \t]/, "", $c); print $c }' $CSV; }
SONGS_AT=$(part sounds 4); SONGS_SIZE=$(( $(part sounds 5) )); SLOT=$(( $(part app0 5) ))
[ -n "$SONGS_AT" ] || { echo "no \"sounds\" partition in $CSV"; exit 1; }
mkdir -p dist
docker run --rm -v "$PWD":/config "$IMAGE" compile parker.yaml
python3 tools/make_pack.py
P=$(( $(wc -c < dist/songs.pack) ))
[ "$P" -le "$SONGS_SIZE" ] || { echo "dist/songs.pack ($P bytes) is bigger than the songs area ($SONGS_SIZE)"; exit 1; }
B=.esphome/build/parker/build
# firmware.factory.bin is bootloader, partition table and program from 0x0; the pack goes at its partition's offset
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD":/config -w /config --entrypoint esptool "$IMAGE" --chip esp32s3 \
  merge-bin -o "dist/parker-$VER.bin" --flash-mode keep --flash-freq keep --flash-size keep \
  0x0 "$B/firmware.factory.bin" "$SONGS_AT" dist/songs.pack > /dev/null
cp "$B/firmware.ota.bin" "dist/parker-$VER-update.bin"
U=$(( $(wc -c < "dist/parker-$VER-update.bin") ))
echo "dist/parker-$VER.bin and dist/parker-$VER-update.bin; program $U of $SLOT bytes, $((SLOT - U)) free; song pack $P of $SONGS_SIZE bytes at $SONGS_AT"
