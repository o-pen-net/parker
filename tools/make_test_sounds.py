"""Make the garage's own short sounds: beep.wav, tune.wav, silence.wav, sync.mp3 and tok.mp3.

All five are plain synthesis (sine tones), written for this project. The levels match the files in sounds/:
beep and tune peak at -15 dBFS, sync at about -29 dBFS, tok at about -10 dBFS.
Needs Python with numpy, and ffmpeg for the two mp3 files.
Run: python3 tools/make_test_sounds.py [output folder, default sounds/]"""
import subprocess, sys, tempfile, wave
from pathlib import Path
import numpy as np

SR = 44100
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "sounds"
RAISE = 10 ** (9 / 20)          # every sound on the garage was raised by 9 dB to leave room for the volume boost

def save(path, y):
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(np.round(y * 32767).astype("<i2").tobytes())

def mp3(y, path, kbps):
    with tempfile.TemporaryDirectory() as d:
        src = Path(d) / "x.wav"; save(src, y)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(src), "-ac", "1", "-ar", str(SR), "-c:a", "libmp3lame", "-b:a", f"{kbps}k",
                        "-map_metadata", "-1", "-id3v2_version", "0", "-write_xing", "0", str(path)], check=True)

def tone(f, d):
    t = np.arange(int(SR * d)) / SR; y = np.sin(2 * np.pi * f * t)
    n = int(SR * 0.006); y[:n] *= np.linspace(0, 1, n); y[-n:] *= np.linspace(1, 0, n)
    return y

def gap(d): return np.zeros(int(SR * d))

def peak_to(y, dbfs): return y / np.max(np.abs(y)) * 10 ** (dbfs / 20)

def wood(f, dur, amp):
    """one struck-wood note: a fast attack, a decay, and two quieter overtones that die sooner"""
    t = np.arange(int(SR * dur)) / SR
    env = np.exp(-t * 38) * (1 - np.exp(-t * 900))
    return amp * env * (np.sin(2 * np.pi * f * t) + 0.45 * np.sin(2 * np.pi * f * 2.76 * t) * np.exp(-t * 70)
                        + 0.2 * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t * 120))

OUT.mkdir(parents=True, exist_ok=True)
# beep: two short C6 tones (1047 Hz)
save(OUT / "beep.wav", peak_to(np.concatenate([tone(1047, 0.09), gap(0.07), tone(1047, 0.09)]), -15))
# tune: C E G C, a rest, G C
notes = [523, 659, 784, 1047, 0, 784, 1047]; durs = [0.12, 0.12, 0.12, 0.22, 0.08, 0.12, 0.35]
save(OUT / "tune.wav", peak_to(np.concatenate([tone(f, d) if f else gap(d) for f, d in zip(notes, durs)]), -15))
# silence: 0.15 s, played once at start-up so the amplifier's lines are driven from the start
save(OUT / "silence.wav", gap(0.15))
# sync: a 0.12 s 1 kHz tone that the garage plays and listens for with its own microphone (sound delay measurement)
t = np.arange(int(SR * 0.12)) / SR
mp3(np.sin(2 * np.pi * 1000 * t) * 0.125 * 10 ** (-20 / 20) * RAISE, OUT / "sync.mp3", 80)
# tok: two wooden notes for a delivery that has landed
x = np.concatenate([wood(620, 0.16, 1.0), gap(0.02), wood(930, 0.22, 0.9), gap(0.05)])
mp3(x / np.max(np.abs(x)) * 0.113 * RAISE, OUT / "tok.mp3", 48)
print("written to", OUT)
