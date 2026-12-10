"""Write the "Storage map" text into parker.yaml: what takes the space on the board, in bytes, for the control page's
pie chart. There are two pools: the program slot (3.5 MiB; program, page, voice
words, test sounds, the games' voices) and the songs area (8.5 MiB, the song pack). The program slot's parts are
measured here; "Program" is what is left of the last build's size, read from a saved compile log, so run this after
a compile and compile once more. The songs are read from the song pack by the garage itself when it builds the text, so the
chart shows what is really on it.
Run: docker run ... compile parker.yaml 2>&1 | tee compile.log; python3 tools/storage_map.py compile.log
"""
import gzip, json, re, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent       # the top folder
log = open(sys.argv[1] if len(sys.argv) > 1 else HERE / "compile.log", errors="ignore").read()
m = re.search(r"Flash:.*used (\d+) bytes from (\d+) bytes", log)
used = int(m.group(1)) if m else 0; total = int(m.group(2)) if m else 0x380000
tracks = json.load(open(HERE / "sounds-src" / "music" / "shows" / "index.json"))["tracks"]
test = sum((HERE / "sounds" / n).stat().st_size for n in ("beep.wav", "tune.wav", "voice.mp3", "sync.mp3", "silence.wav") if (HERE / "sounds" / n).exists())
page = sum(len(gzip.compress((HERE / "web" / n).read_bytes(), 9)) for n in ("app.js", "app.css"))
words = sum(p.stat().st_size for p in (HERE / "voice_models").glob("*.tflite"))
game = sum(p.stat().st_size for p in (HERE / "sounds").glob("v_*.mp3")) + sum(p.stat().st_size for p in (HERE / "sounds").glob("a_*.mp3")) + ((HERE / "sounds" / "tok.mp3").stat().st_size if (HERE / "sounds" / "tok.mp3").exists() else 0)
program = max(0, used - test - page - words - game)
fixed = f"Program={program};Page={page};Voice words={words};Test sounds={test};Game voices={game}"
titles = ", ".join(json.dumps(t["title"], ensure_ascii=False) for t in tracks)
assert "\\" not in fixed + titles and "'" not in titles
lines = [
    "    lambda: |-",
    "      // the program slot's parts are measured at build time; the songs are what the song pack holds right now",
    f"      static const char *const TITLE[] = {{{titles}}};",
    f"      const uint32_t slot = {total}, slot_used = {used};",
    "      char b[48];",
    '      snprintf(b, sizeof(b), "total=%u;used=%u;", (unsigned) (slot + pack::area()), (unsigned) (slot_used + pack::used()));',
    f'      std::string s = std::string(b) + "{fixed}";',
    "      for (int i = 0; i < shows::N_SHOWS; i++) {",
    "        const uint32_t n = pack::length(shows::TRACK_KEY[i]);",
    '        if (n) { snprintf(b, sizeof(b), "=%u", (unsigned) n); s += std::string(";Track: ") + TITLE[i] + b; }',
    "      }",
    "      return s;",
]
g = (HERE / "parker.yaml").read_text()
a = g.index("# >>> storage map"); a = g.index("\n", a) + 1; b = g.rindex("\n", 0, g.index("# <<< storage map")) + 1
g = g[:a] + "\n".join(lines) + "\n" + g[b:]
(HERE / "parker.yaml").write_text(g)
print(f"program slot: used {used} of {total} ({used * 100 / total:.1f} %): program {program}, page {page}, voice words {words}, test sounds {test}, game voices {game}, free {total - used}")
