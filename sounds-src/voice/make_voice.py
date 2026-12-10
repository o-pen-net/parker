"""Spoken clips for the games (deliveries, count, weather, good night, the names of the animals and fruits).

Step 1 (`candidates`): every line in a few voices -> candidates/<voice>/en_<key>.wav, each checked by reading it back
with the speech recogniser, and a report. Step 2 (`page`): a listening page of the candidates.
Step 3 (`build <voice>`): the chosen voice -> ../../sounds/v_en_<key>.mp3 at the level of Parker's other sounds (peak
-9.9 dBFS), mono, 40 kbit/s, at 44.1 kHz like every sound on Parker: the player does not convert rates and the
amplifier does not accept 22.05 kHz. The shipped clips are kokoro_heart (chosen.json).

Needs a Python with sherpa-onnx and numpy, ffmpeg, and the speech models in the folder named by the environment
variable PARKER_TTS_MODELS: python make_voice.py candidates"""
import json, re, subprocess, sys, wave
from pathlib import Path
import numpy as np
import sherpa_onnx as so

HERE = Path(__file__).resolve().parent
M = Path(__import__("os").environ.get("PARKER_TTS_MODELS", "models"))
LINES = {  # key: the line
    "d1": "Flour for the baker!",
    "d2": "An apple for the market!",
    "d3": "A ball for the park!",
    "d4": "Duck wants a swim!",
    "d5": "A suitcase for the train!",
    "n1": "One.", "n2": "Two.", "n3": "Three.", "n4": "Four.", "n5": "Five.",
    "w0": "Clear skies!", "w1": "Peekaboo!", "w2": "Clouds!", "w3": "Fog!",
    "w4": "A few drops!", "w5": "It's raining!", "w6": "Snowflakes!", "w7": "Lightning!",
    "sleep": "Sleep tight.",
    # the animals' names, in the order of games::ANIMAL_KEY
    "a0": "The cow.", "a1": "The chicken.", "a2": "The pig.", "a3": "The dinosaur.",
    "a4": "The dog.", "a5": "The cat.", "a6": "The duck.", "a7": "The horse.",
    "a8": "The sheep.", "a9": "The rabbit.", "a10": "The goat.", "a11": "The frog.",
    # the twelve fruits, after the animals in games::ANIMAL_KEY
    "f0": "The apple.", "f1": "The banana.", "f2": "The orange.", "f3": "The strawberry.",
    "f4": "The grapes.", "f5": "The pear.", "f6": "The watermelon.", "f7": "The lemon.",
    "f8": "The cherry.", "f9": "The pineapple.", "f10": "The blueberry.", "f11": "The kiwi.",
    # six more animals and six more fruits
    "a12": "The lion.", "a13": "The elephant.", "a14": "The monkey.", "a15": "The bee.", "a16": "The owl.", "a17": "The fish.",
    "f12": "The peach.", "f13": "The plum.", "f14": "The raspberry.", "f15": "The mango.", "f16": "The coconut.", "f17": "The avocado.",
}

def cfg(**kw):
    return so.OfflineTtsConfig(model=so.OfflineTtsModelConfig(provider="cpu", num_threads=6, **kw), max_num_sentences=1)

_tts = None
def kokoro():
    global _tts
    if _tts is None:
        k = M / "kokoro-multi-lang-v1_0"
        _tts = so.OfflineTts(cfg(kokoro=so.OfflineTtsKokoroModelConfig(
            model=str(k / "model.onnx"), voices=str(k / "voices.bin"), tokens=str(k / "tokens.txt"), data_dir=str(k / "espeak-ng-data"),
            dict_dir=str(k / "dict"), lexicon=f"{k / 'lexicon-us-en.txt'},{k / 'lexicon-zh.txt'}")))
    return _tts

# name: generation options (Kokoro v1.0 speaker ids)
VOICES = {
    "kokoro_heart": dict(sid=3, speed=0.92),
    "kokoro_george": dict(sid=26, speed=0.92),
    "kokoro_emma": dict(sid=21, speed=0.92),
}

def say(voice, text):
    g = so.GenerationConfig()
    for k, v in VOICES[voice].items():
        setattr(g, k, v)
    a = kokoro().generate(text, g)
    return np.asarray(a.samples, dtype=np.float32), a.sample_rate

def trim(x, sr):
    """Cut the silence at both ends, keep 40 ms before and 100 ms after, fade the ends."""
    if not len(x):
        return x
    env = np.abs(x)
    thr = max(0.02 * float(env.max()), 1e-4)
    idx = np.nonzero(env > thr)[0]
    if not len(idx):
        return x
    a = max(0, idx[0] - int(0.04 * sr)); b = min(len(x), idx[-1] + int(0.10 * sr))
    y = x[a:b].copy()
    f = int(0.008 * sr)
    y[:f] *= np.linspace(0, 1, f); y[-f:] *= np.linspace(1, 0, f)
    return y

def save_wav(path, x, sr):
    peak = float(np.max(np.abs(x))) or 1.0
    y = (x * (0.7 / peak) * 32767).astype(np.int16)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes(y.tobytes())

def ears():
    p = M / "sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8"
    return so.OfflineRecognizer.from_transducer(encoder=str(p / "encoder.int8.onnx"), decoder=str(p / "decoder.int8.onnx"),
                                                joiner=str(p / "joiner.int8.onnx"), tokens=str(p / "tokens.txt"), num_threads=4, model_type="nemo_transducer")

def norm(s):
    return re.sub(r"[^a-z0-9 ]", "", s.lower()).strip()

def candidates():
    rec = ears()
    out = HERE / "candidates"; out.mkdir(exist_ok=True)
    report = {}
    for voice in VOICES:
        (out / voice).mkdir(exist_ok=True)
        total = 0.0; right = 0; rows = []
        for key, text in LINES.items():
            x, sr = say(voice, text)
            x = trim(x, sr)
            save_wav(out / voice / f"en_{key}.wav", x, sr)
            dur = len(x) / sr; total += dur
            s = rec.create_stream(); s.accept_waveform(sr, x / (float(np.max(np.abs(x))) or 1.0) * 0.9); rec.decode_stream(s)
            heard = s.result.text.strip()
            ok = norm(heard) == norm(text); right += ok
            rows.append(dict(key=key, text=text, heard=heard, ok=bool(ok), s=round(dur, 2)))
        report[voice] = dict(total_s=round(total, 1), read_back_right=right, of=len(LINES), rows=rows)
        print(f"{voice:14s}: {total:5.1f} s, read back right {right}/{len(LINES)}", flush=True)
    (out / "report.json").write_text(json.dumps(report, indent=1))

def build(voice):
    dst = HERE.parent.parent / "sounds"
    total = 0
    for key in LINES:
        src = HERE / "candidates" / voice / f"en_{key}.wav"
        out = dst / f"v_en_{key}.mp3"
        # 0.28 s of silence is added after every line: the fruit names were cut off at the end. The clips were complete and the player's log showed it running for the clip's whole length, so what
        # is lost is the last sound still on its way to the amp when the player stops; now that is silence.
        # peak to -9.9 dBFS (the candidates are saved with their peak at 0.7 = -3.1 dBFS). Parker's
        # sounds once peaked at -18.9; all of them were raised by 9 dB, to make room for the volume boost.
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(src), "-af", "highpass=f=90,volume=-6.8dB,apad=pad_dur=0.28", "-ac", "1", "-ar", "44100",
                        "-c:a", "libmp3lame", "-b:a", "40k", "-map_metadata", "-1", "-id3v2_version", "0", "-write_xing", "0", str(out)], check=True)
        total += out.stat().st_size
    (HERE / "chosen.json").write_text(json.dumps(dict(en=voice, bytes=total)))
    print(f"{len(LINES)} clips, {total / 1000:.0f} kB, voice {voice}")

def page():
    """A listening page: every line in every candidate voice."""
    web = HERE / "listen"; web.mkdir(exist_ok=True)
    rows = [f"<table><tr><th>Line</th>" + "".join(f"<th>{v}</th>" for v in VOICES) + "</tr>"]
    for key, text in LINES.items():
        cells = ""
        for v in VOICES:
            src = HERE / "candidates" / v / f"en_{key}.wav"; dst = web / f"{v}_en_{key}.mp3"
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(src), "-ac", "1", "-c:a", "libmp3lame", "-b:a", "64k", str(dst)], check=True)
            cells += f'<td><audio controls preload="none" src="{dst.name}"></audio></td>'
        rows.append(f"<tr><td>{text}</td>{cells}</tr>")
    rows.append("</table>")
    (web / "index.html").write_text("""<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Parker voices</title><style>body{font:16px system-ui;margin:1.2rem;max-width:1100px}table{border-collapse:collapse}td,th{padding:.3rem .5rem;border-bottom:1px solid #ddd;text-align:left}
audio{width:150px;height:32px}</style><h1>Voices for Parker's games</h1>
<p>Every spoken line in each candidate voice. Pick one. The clips on Parker are quieter than these.</p>
""" + "\n".join(rows))
    print("page written:", web / "index.html")

if __name__ == "__main__":
    if sys.argv[1:2] == ["candidates"]:
        candidates()
    elif sys.argv[1:2] == ["page"]:
        page()
    elif sys.argv[1:2] == ["build"] and len(sys.argv) == 3:
        build(sys.argv[2])
    else:
        print(__doc__)
