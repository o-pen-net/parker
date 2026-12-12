"""Build the garage's song pack: the file that fills the "sounds" area of the board (see include/sound_pack.h).

  python3 tools/make_pack.py            -> dist/songs.pack          every track of sounds-src/music/shows/index.json
  python3 tools/make_pack.py --public   -> dist/songs_public.pack   without the tracks marked "exclude" in the list
  --index <file> reads another track list, --out <folder> writes elsewhere (tools/test.sh uses both)

A pack holds the song files themselves: share one only if every song in it may be shared (see THIRD_PARTY.md).
Layout: 4096 bytes of index ("MGSP", version 2, count, total length, a SHA-256, then per song: key[16], offset,
length, CRC-32 of the file, kind 1 = MP3 / 2 = WAV), then the files, each starting on a 4-byte boundary. The SHA-256
covers the first 12 bytes of the index, the entries and all the files.
The list of what went in is written next to the pack as <name>.json. The pack must fit the area (8.5 MiB)."""
import hashlib, json, struct, sys, zlib
from pathlib import Path
HERE = Path(__file__).resolve().parent
FW = HERE.parent
AREA = 0x880000                     # the "sounds" partition (partitions/parker.csv)
INDEX, KEY_LEN, MAX_SONGS = 4096, 16, 32

def build(public, index=FW / "sounds-src" / "music" / "shows" / "index.json", out=FW / "dist"):
    tracks = json.load(open(index))["tracks"]
    if public:
        tracks = [t for t in tracks if not t.get("exclude")]
    assert len(tracks) <= MAX_SONGS
    body = b""; entries = []; listing = []
    for t in tracks:
        f = FW / t["file"]
        data = f.read_bytes()
        assert len(data) == t["bytes"], f"{f} changed since make_shows.py ran: run make_shows.py again"
        key = t["key"].encode()
        assert 0 < len(key) < KEY_LEN
        body += b"\0" * (-len(body) % 4)
        off = INDEX + len(body)
        kind = 2 if f.suffix == ".wav" else 1
        crc = zlib.crc32(data) & 0xFFFFFFFF
        assert crc == t["crc32"], f"{f} changed since make_shows.py ran: run make_shows.py again"
        entries.append(struct.pack("<16sIIIB3x", key, off, len(data), crc, kind))
        listing.append(dict(key=t["key"], title=t["title"], bytes=len(data), crc32=crc, offset=off, exclude=bool(t.get("exclude"))))
        body += data
    total = INDEX + len(body)
    assert total <= AREA, f"pack is {total} bytes, the songs area holds {AREA}"
    first = struct.pack("<IHHI", 0x5053474D, 2, len(entries), total)
    sha = hashlib.sha256(first + b"".join(entries) + body)
    head = first + sha.digest() + b"".join(entries)
    head += b"\xff" * (INDEX - len(head))
    out = Path(out); out.mkdir(exist_ok=True)
    name = "songs_public" if public else "songs"
    (out / f"{name}.pack").write_bytes(head + body)
    (out / f"{name}.pack").chmod(0o600)
    (out / f"{name}.json").write_text(json.dumps(dict(total=total, area=AREA, free=AREA - total, sha256=sha.hexdigest(), songs=listing), indent=1))
    excluded = [s["key"] for s in listing if s["exclude"]]
    print(f"{name}.pack: {len(entries)} songs, {total} bytes ({total / 1e6:.2f} MB) of {AREA / 1e6:.2f} MB, free {(AREA - total) / 1e6:.2f} MB"
          + (f"; marked \"exclude\": {', '.join(excluded)} (--public leaves them out)" if excluded else ""))

if __name__ == "__main__":
    opt = lambda k: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else None
    build("--public" in sys.argv, **{k: v for k, v in (("index", opt("--index")), ("out", opt("--out"))) if v})
