"""Picture sheets of what the games paint on the 22 lights (from ./games_lights): one image per scenario, time runs
downwards (25 rows a second), the roof's 12 lights on the left, the star bay's 4 and the small bays' 6 on the right.
Run: ./games_lights > /dev/shm/gl.txt is NOT used; this script runs the tool itself and writes tools/games_lights/*.png (or: games_lights.py <program> <folder>)"""
import subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw
HERE = Path(__file__).resolve().parent
BIN = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "games_lights_bin"
out = Path(sys.argv[2]) if len(sys.argv) > 2 else HERE / "games_lights"; out.mkdir(exist_ok=True)
rows = {}
for line in subprocess.run([str(BIN)], capture_output=True, text=True, check=True).stdout.splitlines():
    f = line.split()
    rows.setdefault(f[0], []).append((int(f[1]), [tuple(int(v) for v in f[2 + 3 * i:5 + 3 * i]) for i in range(22)]))
CELL, ROW = 22, 5
for name, fr in rows.items():
    w = 60 + 22 * CELL + 2 * 16; h = 26 + len(fr) * ROW
    im = Image.new("RGB", (w, h), (18, 18, 20)); d = ImageDraw.Draw(im)
    d.text((60, 4), "roof: star wing far end .. corner .. back wall far end", fill=(160, 160, 160))
    d.text((60 + 12 * CELL + 16, 4), "star bay", fill=(160, 160, 160)); d.text((60 + 16 * CELL + 32, 4), "bays 1 2 3 3 4 5", fill=(160, 160, 160))
    for r, (ms, px) in enumerate(fr):
        y = 26 + r * ROW
        if r % 25 == 0: d.text((4, y - 2), f"{ms / 1000:.0f} s", fill=(200, 200, 200))
        for i, c in enumerate(px):
            x = 60 + i * CELL + (16 if i >= 12 else 0) + (16 if i >= 16 else 0)
            g = tuple(min(255, int((v / 255) ** 0.6 * 255)) for v in c)          # lifted so dim lights can be seen on a monitor
            d.rectangle([x, y, x + CELL - 3, y + ROW - 1], fill=g)
    im.save(out / f"{name}.png")
print(len(rows), "sheets in", out)
