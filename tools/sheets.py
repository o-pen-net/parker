"""Pictures of every effect and scene over time (time runs left to right, one row per LED), from the PC build."""
import subprocess, sys, numpy as np
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
HERE = Path(__file__).resolve().parent
EFFECTS = ["Door colours", "Running light", "Breathe", "Party", "Traffic light", "Comet", "Police", "Ocean", "Fire", "Sparkle",
           "Heartbeat", "Colour fade", "Theatre", "Bounce", "Aurora", "Race start"]
SCENES = ["Off", "Round and round", "Rainbow river", "Ping pong", "Fill up", "One by one", "Up and down", "Police", "Fireworks",
          "Heartbeat", "Ocean", "Fire", "Sunrise", "Disco", "Sparkle", "Race start", "Music meter", "Shuffle",
          "(show) solid", "(show) theme round", "(show) theme sparkle", "(show) theme wave", "(show) black",
          "(update) progress bar", "(update) done", "(update) failed", "(show) scored", "(game) painted by a game"]
STRIPS = ["bays", "star", "roof star", "roof back"]
font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 13)
def gamma(a): return (255 * (a / 255.0) ** 0.6).astype(np.uint8)       # LEDs look brighter than a screen shows them
def run(args):
    raw = subprocess.run([str(HERE / "host"), *args], capture_output=True, check=True).stdout
    head, body = raw.split(b"\n", 1)
    return head.decode().split(), np.frombuffer(body, np.uint8)
CELL = 9
h, b = run(["effects", "10"]); ne, ns, nf = int(h[1]), int(h[2]), int(h[3])
a = b.reshape(ne, ns, nf, 6, 3)
W = 150 + ns * (nf * 2 + 16); H = ne * (6 * CELL + 14) + 30
img = Image.new("RGB", (W, H), (24, 24, 28)); d = ImageDraw.Draw(img)
for s in range(ns): d.text((150 + s * (nf * 2 + 16), 6), STRIPS[s] + " (10 s)", fill=(200, 200, 200), font=font)
for e in range(ne):
    y = 30 + e * (6 * CELL + 14); d.text((6, y + 18), EFFECTS[e], fill=(230, 230, 230), font=font)
    for s in range(ns):
        blk = gamma(a[e, s].transpose(1, 0, 2))            # LED, frame, rgb
        blk = np.repeat(np.repeat(blk, CELL, 0), 2, 1)
        img.paste(Image.fromarray(blk), (150 + s * (nf * 2 + 16), y))
img.save(HERE / "effects_sheet.png")
h, b = run(["scenes", "12"]); nsc, ring, nf = int(h[1]), int(h[2]), int(h[3])
a = b.reshape(nsc, nf, ring, 3)
half = (nsc + 1) // 2; colw = 170 + nf * 2 + 20
img = Image.new("RGB", (colw * 2, half * (ring * 5 + 14) + 30), (24, 24, 28)); d = ImageDraw.Draw(img)
d.text((6, 6), "scenes, 12 s each; rows from the top: bays (far end first), star garage, roof star wing, roof back wall", fill=(200, 200, 200), font=font)
assert len(SCENES) == nsc, f"{len(SCENES)} scene labels for {nsc} scenes: update SCENES (lights_fx.h, enum Scene)"
for k in range(nsc):
    x0 = (k // half) * colw; y = 30 + (k % half) * (ring * 5 + 14)
    d.text((x0 + 6, y + 40), SCENES[k], fill=(230, 230, 230), font=font)
    blk = np.repeat(np.repeat(gamma(a[k].transpose(1, 0, 2)), 5, 0), 2, 1)
    img.paste(Image.fromarray(blk), (x0 + 170, y))
    for g in (6, 10, 16): d.line((x0 + 170, y + g * 5, x0 + 170 + nf * 2, y + g * 5), fill=(70, 70, 70))
img.save(HERE / "scenes_sheet.png")
print("ok", img.size)
