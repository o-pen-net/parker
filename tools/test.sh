#!/bin/bash
# All of Parker's tests on the computer:   tools/test.sh
# Builds the song packs, the tests in tests/ and the previews in tools/, runs them, and ends with a summary.
# Exit status 0 only if every step passed. Needs g++, OpenSSL's development files, python3 and Pillow
# (Debian or Ubuntu: sudo apt install g++ libssl-dev python3-pil). Run from anywhere; takes about a minute.
set -u -o pipefail
cd "$(dirname "$0")/.."
OUT=$(mktemp -d "${TMPDIR:-/tmp}/parker-tests.XXXXXXXX") || exit 1
pass=0; fail=0
run() { echo "== $*"; if "$@"; then echo "-> PASS"; pass=$((pass+1)); else echo "-> FAIL (exit $?)"; fail=$((fail+1)); fi; }
# two song packs: the full one, and a shorter one (the first three tracks left out) for the upload test
python3 tools/make_pack.py --out "$OUT" || { echo "FAIL: tools/make_pack.py"; exit 1; }
python3 - "$OUT" <<'PY' || { echo "FAIL: the short track list"; exit 1; }
import json, sys
d = json.load(open("sounds-src/music/shows/index.json"))
for t in d["tracks"][:3]: t["exclude"] = True
json.dump(d, open(sys.argv[1] + "/index_short.json", "w"))
PY
python3 tools/make_pack.py --public --index "$OUT/index_short.json" --out "$OUT" || { echo "FAIL: the short pack"; exit 1; }
CXX="g++ -std=gnu++17 -Wall -Wextra -O1 -Itests/stubs"
for t in test_games test_engine test_weather test_volume test_workshop test_network test_settings test_pack test_clock_zone; do run $CXX -o "$OUT/$t" tests/$t.cpp; done
run $CXX -DSTUB_REAL_TASKS -o "$OUT/test_pack_upload" tests/test_pack_upload.cpp -lcrypto -lpthread
run $CXX -o "$OUT/host" tools/host.cpp
run $CXX -o "$OUT/games_lights_bin" tools/games_lights.cpp
for t in test_games test_engine test_weather test_volume test_workshop test_network test_settings; do run sh -c "cd '$OUT' && ./$t"; done
if command -v node > /dev/null; then run node tests/test_panel.js; else echo "Skipping the control page test (needs Node.js)."; fi
run "$OUT/test_clock_zone" parker.yaml
run "$OUT/test_pack" "$OUT/songs.pack" "$OUT/songs_public.pack"
run "$OUT/test_pack_upload" "$OUT/songs.pack" "$OUT/songs_public.pack"
run bash -c "'$OUT/host' effects 2 > '$OUT/effects.raw' && head -n 1 '$OUT/effects.raw'"
for i in 0 1 2 3 4 5 6 7 8; do run bash -c "'$OUT/host' show $i /dev/null > '$OUT/show_$i.raw' && test -s '$OUT/show_$i.raw' && wc -c < '$OUT/show_$i.raw'"; done
run python3 tools/games_lights.py "$OUT/games_lights_bin" "$OUT/games_lights"
echo "SUMMARY pass=$pass fail=$fail"
[ "$fail" -eq 0 ]
