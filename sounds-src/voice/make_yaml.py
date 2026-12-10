"""Writes the games' spoken clips into ../../parker.yaml: the file list of the player and the table in the script
say_clip (between their marker lines). Run after make_voice.py build: python3 make_yaml.py"""
from pathlib import Path
HERE = Path(__file__).resolve().parent
KEYS = ["d1", "d2", "d3", "d4", "d5", "n1", "n2", "n3", "n4", "n5", "w0", "w1", "w2", "w3", "w4", "w5", "w6", "w7", "sleep"] + [f"a{i}" for i in range(12)] + [f"f{i}" for i in range(12)] + [f"a{i}" for i in range(12, 18)] + [f"f{i}" for i in range(12, 18)]   # the order of games::Clip (C_A0 + thing)
y = HERE.parent.parent / "parker.yaml"; t = y.read_text()
def between(t, name, body):
    a = t.index(f">>> voice clips: {name}"); a = t.index("\n", a) + 1
    b = t.rindex("\n", 0, t.index(f"<<< voice clips: {name}")) + 1
    return t[:a] + body + t[b:]
files = ""
for k in KEYS:
    f = HERE.parent.parent / "sounds" / f"v_en_{k}.mp3"
    assert f.exists(), f
    files += f"      - id: v_en_{k}\n        file: sounds/{f.name}\n"
t = between(t, "files", files)
row = ", ".join(f"id(v_en_{k})" for k in KEYS)
t = between(t, "table", f"          static const audio::AudioFile *const V[{len(KEYS)}] = {{\n            {row}}};\n")
y.write_text(t)
total = sum((HERE.parent.parent / "sounds" / f"v_en_{k}.mp3").stat().st_size for k in KEYS)
print(f"{len(KEYS)} clips written into parker.yaml, {total / 1000:.0f} kB")
