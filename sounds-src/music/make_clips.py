"""Cut the excerpts for the garage's tracks and bring them to one level (the reference below: about -35 LUFS, peak
at most about -19 dBFS). Loudness is matched to the reference, and the peak is never allowed above it. Output: ../../sounds/t_<key>.mp3 (mono 44.1 kHz, 80 kbit/s) and wav/<key>.wav (mono 22.05 kHz,
for the show maker). Run: python make_clips.py
"""
import json, re, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
OUT = HERE.parent.parent / "sounds"; WAV = HERE / "wav"; WAV.mkdir(exist_ok=True)
# key: (source, start s, length s, fade in s, fade out s)
CLIPS = {
    "william_tell": ("orig/william_tell.ogg", 452.5, 44.0, 0.3, 0.6),     # finale: trumpet call, then the gallop
    "mountain_king": ("orig/mountain_king.ogg", 100.0, 52.6, 0.8, 0.3),   # the fast last part, to the final chord
    "can_can": ("orig/can_can.ogg", 60.5, 46.3, 0.6, 0.2),                # build-up and the galop, to the end
    "bumblebee": ("orig/bumblebee.oga", 0.0, 36.0, 0.05, 2.0),
    "radetzky": ("orig/radetzky.mp3", 0.6, 41.6, 0.05, 0.5),              # from the opening call to the first pause
    "lullaby": ("orig/lullaby.ogg", 0.0, 42.0, 0.3, 3.0),                 # wind-up music box
    "wheels": ("synth/wheels.wav", 0.0, 0.0, 0.0, 0.0),                   # own arrangements (see synth/)
    "twinkle": ("synth/twinkle.wav", 0.0, 0.0, 0.0, 0.0),
    "macdonald": ("synth/macdonald.wav", 0.0, 0.0, 0.0, 0.0),
    # Christmas carols: real recordings, public domain (United States Air Force Band and its Singing Sergeants) except
    # Jingle bells and We wish you, which are by Kevin MacLeod (incompetech.com), CC BY 3.0: see sources_carols.json
    # and THIRD_PARTY.md. The synthesised arrangements stay in synth/ but are not used.
    "jingle": ("orig_carols/jingle_b.mp3", 0.0, 40.0, 0.05, 2.5),
    "wish": ("orig_carols/wish_b.mp3", 0.0, 40.0, 0.05, 2.5),
    "deck": ("orig_carols/deck_b.ogg", 0.8, 32.0, 0.05, 2.5),            # Air Force concert band and choir
    "silent": ("orig_carols/silent_b.mp3", 0.0, 45.0, 0.05, 2.5),        # the Air Force band's lively 2020 version
    "tannenbaum": ("orig_carols/tannenbaum_a.mp3", 0.0, 46.6, 0.2, 0.5), # choir, the whole piece
}
def measure(args):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", *args, "-af", "ebur128=peak=true", "-f", "null", "-"], capture_output=True, text=True).stderr
    tail = r[r.rfind("Summary:"):]
    return float(re.search(r"I:\s+(-?[\d.]+) LUFS", tail).group(1)), float(re.search(r"Peak:\s+(-?[\d.]+) dBFS", tail).group(1))
# The reference level, chosen by ear on Parker's amplifier and speaker: -40.2 LUFS, peak -23.9 dBFS; every track is 5 dB above that
# (the test beeps stay where they were).
ref_i, ref_p = -40.2 + 5.0, -23.9 + 5.0
print(f"target: {ref_i:.1f} LUFS, peak at most {ref_p:.1f} dBFS")
report = {"reference": {"lufs": ref_i, "peak": ref_p}}
for key, (src, a, d, fi, fo) in CLIPS.items():
    if len(sys.argv) > 1 and key not in sys.argv[1:]: continue
    if not (HERE / src).exists(): print(key, "source missing, skipped"); continue
    if src.startswith("synth/"):                     # FluidSynth leaves seconds of silence after the last note: cut at the tune's own length
        d = json.load(open(HERE / src.replace(".wav", ".json")))["seconds"] + 0.6; fo = 0.6
    cut = (["-ss", str(a), "-t", str(d)] if d else []) + ["-i", str(HERE / src)]
    chain = "aresample=44100,pan=mono|c0=0.5*c0+0.5*c1" if False else "aresample=44100"
    fades = (f",afade=t=in:d={fi}" if fi else "") + (f",afade=t=out:st={d - fo}:d={fo}" if fo else "")
    # gentle levelling so quiet passages can be heard on a small speaker, crescendos stay crescendos
    comp = ",acompressor=threshold=-30dB:ratio=2:attack=30:release=500:knee=6"
    if key == "lullaby":      # a music box is all sharp peaks: at the shared peak cap it came out 10 dB quieter than the rest
        comp = ",acompressor=threshold=-34dB:ratio=6:attack=1:release=150:knee=4,alimiter=level_in=2:limit=0.35:attack=1:release=80:level=disabled"
    tmp = WAV / f"_{key}_pre.wav"
    subprocess.run(["ffmpeg", "-v", "error", "-y", *cut, "-ac", "1", "-af", chain + comp + fades, str(tmp)], check=True)
    i, p = measure(["-i", str(tmp)])
    # match loudness, but never a higher peak than the reference; the lullaby sits a little under the rest
    gain = min(ref_i - i, ref_p - p) - (4.0 if key == "lullaby" else 0.0)
    dst = OUT / f"t_{key}.mp3"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(tmp), "-af", f"volume={gain:.2f}dB", "-ac", "1", "-ar", "44100",
                    "-c:a", "libmp3lame", "-b:a", "80k", "-map_metadata", "-1", "-id3v2_version", "0", "-write_xing", "0", str(dst)], check=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(dst), "-ac", "1", "-ar", "22050", str(WAV / f"{key}.wav")], check=True)
    # The volume boost: every stored sound is 9 dB louder than the level worked out above, and the volume
    # scale in the firmware is shifted by the same 9 dB (sound_volume.h, volume_for). Done without re-encoding, by
    # rewriting the MP3's own gain numbers: 6 steps of 1.5 dB (container parker-audio:local, see audio_tools/).
    subprocess.run(["docker", "run", "--rm", "-u", f"{__import__('os').getuid()}:{__import__('os').getgid()}", "-v", f"{OUT}:/s", "parker-audio:local",
                    "mp3gain", "-q", "-s", "s", "-g", "6", f"/s/{dst.name}"], check=True, capture_output=True)
    oi, op = measure(["-i", str(dst)])
    dur = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(dst)], capture_output=True, text=True).stdout)
    report[key] = dict(lufs=oi, peak=op, seconds=round(dur, 2), bytes=dst.stat().st_size, gain_db=round(gain, 2))
    print(f"{key:14s} {dur:5.1f} s  {oi:6.1f} LUFS  peak {op:6.1f} dBFS  {dst.stat().st_size // 1000} kB  (gain {gain:+.1f} dB)")
prev = json.load(open(HERE / "clips.json")) if (HERE / "clips.json").exists() else {}
prev.update(report); json.dump(prev, open(HERE / "clips.json", "w"), indent=1)
