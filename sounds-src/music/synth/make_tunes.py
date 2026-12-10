"""The garage's own arrangements of three nursery tunes (traditional melodies, written out here as notes, so nobody's
recording is used). Writes <key>.mid and <key>.json (tempo, beat times) next to this file; render.sh turns the MIDI
into wav with FluidSynth and the free FluidR3 General MIDI sound set, inside docker (image parker-synth:local).
Run: python make_tunes.py
"""
import json, struct
from pathlib import Path
HERE = Path(__file__).resolve().parent
NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
def pitch(name):                                   # "C5", "F#4", "R" (rest)
    if name == "R": return None
    n = NOTE[name[0]] + (1 if "#" in name else 0)
    return 12 * (int(name[-1]) + 1) + n
CHORD = {"C": (0, 4, 7), "F": (5, 9, 12), "G": (7, 11, 14), "D": (2, 6, 9), "A": (9, 13, 16), "E": (4, 8, 11),
         "B": (11, 15, 18), "Em": (4, 7, 11), "Am": (9, 12, 16), "Dm": (2, 5, 9)}
PPQ = 480

class Song:
    def __init__(self, bpm):
        self.bpm = bpm; self.ev = []                # (tick, order, bytes)
        self.progs = {}
    def prog(self, ch, program, vol=100, pan=64):
        self.progs[ch] = (program, vol, pan)
    def note(self, ch, beat, dur, p, vel):
        a = int(round(beat * PPQ)); b = int(round((beat + dur) * PPQ)) - 8
        self.ev.append((a, 1, bytes([0x90 | ch, p, vel]))); self.ev.append((max(b, a + 10), 0, bytes([0x80 | ch, p, 0])))
    def save(self, path, beats_total):
        def vlq(n):
            out = [n & 0x7F]; n >>= 7
            while n: out.append((n & 0x7F) | 0x80); n >>= 7
            return bytes(reversed(out))
        data = b"\x00\xff\x51\x03" + struct.pack(">I", int(60_000_000 / self.bpm))[1:]
        for ch, (program, vol, pan) in self.progs.items():
            data += b"\x00" + bytes([0xC0 | ch, program]) + b"\x00" + bytes([0xB0 | ch, 7, vol]) + b"\x00" + bytes([0xB0 | ch, 10, pan])
            data += b"\x00" + bytes([0xB0 | ch, 91, 40])                       # a little room
        t = 0
        for tick, _, msg in sorted(self.ev, key=lambda e: (e[0], e[1])):
            data += vlq(tick - t) + msg; t = tick
        end = int(beats_total * PPQ)
        data += vlq(max(0, end - t)) + b"\xff\x2f\x00"
        Path(path).write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQ) + b"MTrk" + struct.pack(">I", len(data)) + data)

LEAD, LEAD2, CHORDS, BASS, PAD, LEAD3, FX, DRUMS = 0, 1, 2, 3, 4, 5, 6, 9
def band(s, lead=9, lead2=12):
    s.prog(LEAD, lead, 112, 54)        # 9 glockenspiel, 10 music box, 13 xylophone, 73 flute, 79 ocarina
    s.prog(LEAD2, lead2, 92, 74)       # 12 marimba
    s.prog(CHORDS, 24, 70, 40)         # nylon guitar
    s.prog(BASS, 32, 100, 64)          # acoustic bass
    s.prog(PAD, 48, 44, 84)            # strings, far back
    s.prog(DRUMS, 0, 86, 64)
    s.prog(LEAD3, 9, 112, 54)          # glockenspiel, for a second verse

def comp(s, bar_beat, root, key_oct=4, beats=4, drums=True, lively=True):
    """one bar (or part of one) of oom-pah: bass on 1 and 3, chord on 2 and 4, light drums"""
    tones = CHORD[root]; base = 12 * (key_oct + 1)
    for b in range(beats):
        t = bar_beat + b
        if b % 2 == 0:
            r = 36 + tones[0] % 12                                          # root on 1, fifth on 3
            s.note(BASS, t, 0.9, r if b == 0 else (r + 7 if r + 7 <= 47 else r - 5), 96)
            if drums: s.note(DRUMS, t, 0.2, 36, 92)
        else:
            for k, tn in enumerate(tones): s.note(CHORDS, t + 0.012 * k, 0.45, base + tn, 66)
            if drums: s.note(DRUMS, t, 0.2, 40 if lively else 37, 54 if lively else 44)
        if drums:
            s.note(DRUMS, t, 0.1, 42, 50); s.note(DRUMS, t + 0.5, 0.1, 42, 34)
            if lively: s.note(DRUMS, t + 0.5, 0.1, 54, 30)                     # tambourine on the off-beat

def lead(s, start, notes, up=0, vel=104, double=True, ch=LEAD, ch2=LEAD2):
    t = start
    for name, dur in notes:
        p = pitch(name)
        if p is not None:
            s.note(ch, t, dur * 0.92, p + up + 12, vel)                        # glockenspiel sounds an octave up
            if double: s.note(ch2, t, dur * 0.9, p + up, vel - 18)
        t += dur
    return t

def finish(s, key, name, total_beats, sections, pickup=0.0, bar=4, bar0=0):
    """bar = beats in a bar, bar0 = the beat the first full bar starts on (after a count-in or a pick-up)"""
    s.save(HERE / f"{key}.mid", total_beats + 2)
    spb = 60.0 / s.bpm
    json.dump(dict(key=key, title=name, bpm=s.bpm, bar=bar, seconds=round((total_beats + 2) * spb, 2),
                   beats=[round(b * spb, 3) for b in range(int(total_beats) + 1)],
                   bars=[round(b * spb, 3) for b in range(bar0, int(total_beats) + 1, bar)],
                   sections=[dict(t=round(b * spb, 3), name=n) for b, n in sections]), open(HERE / f"{key}.json", "w"), indent=1)
    print(f"{key}: {total_beats} beats at {s.bpm} = {(total_beats + 2) * spb:.1f} s")

def count_in(s, beats=4):
    for b in range(beats): s.note(DRUMS, b, 0.2, 37, 70 + 8 * (b == beats - 1))

# ---- The wheels on the bus (C, then up a tone to D for the second verse) ----
def wheels():
    s = Song(128); band(s, lead=13, lead2=12)       # xylophone over marimba
    s.prog(FX, 56, 80, 90)                          # trumpet: the bus's horn
    verse = [("G4", 1), ("C5", 1), ("C5", .5), ("C5", .5), ("C5", 1), ("E5", 1), ("G5", 1), ("E5", 1), ("C5", 2),
             ("D5", 1), ("B4", 1), ("G4", 2), ("G5", 1), ("E5", 1), ("C5", 1), ("G4", 1),
             ("C5", 1), ("C5", .5), ("C5", .5), ("C5", 1), ("E5", 1), ("G5", 1), ("E5", 1), ("C5", 2),
             ("D5", 2), ("G4", 1), ("G4", 1), ("C5", 3)]
    chords = ["C", "C", "G", "C", "C", "C", "G", "C"]
    count_in(s, 3)                                  # three clicks, the tune's pick-up note is the fourth beat
    sections = [(0, "intro")]
    t = 3
    for v, (up, up_ch) in enumerate([(0, {"C": "C", "G": "G"}), (2, {"C": "D", "G": "A"})]):
        sections.append((t + 1, f"verse {v + 1}"))
        lead(s, t, verse, up=up, vel=106 if v == 0 else 112, ch=LEAD if v == 0 else LEAD3)   # verse 2: glockenspiel
        for k, c in enumerate(chords): comp(s, t + 1 + 4 * k, up_ch[c], lively=True)
        if v == 1:                                  # horn answers on the long notes: beep beep
            for bar in (1, 5):
                for off in (2.0, 2.5): s.note(FX, t + 1 + 4 * bar + off + 0.5, 0.3, 67 + up, 84)
        t += 32
    for k, tn in enumerate(CHORD["D"]): s.note(CHORDS, t + 0.02 * k, 2.0, 60 + tn, 84)
    s.note(BASS, t, 2.0, 38, 100); s.note(DRUMS, t, 0.5, 49, 80); s.note(LEAD, t, 2.0, 86, 100); s.note(LEAD2, t, 2.0, 74, 90)
    sections.append((t, "end"))
    finish(s, "wheels", "The wheels on the bus", t + 2, sections)

# ---- Twinkle, twinkle, little star (C), as a music box ----
def twinkle():
    s = Song(100); band(s, lead=10, lead2=11)       # music box over vibraphone
    A = [("C5", 1), ("C5", 1), ("G5", 1), ("G5", 1), ("A5", 1), ("A5", 1), ("G5", 2)]
    B = [("F5", 1), ("F5", 1), ("E5", 1), ("E5", 1), ("D5", 1), ("D5", 1), ("C5", 2)]
    C = [("G5", 1), ("G5", 1), ("F5", 1), ("F5", 1), ("E5", 1), ("E5", 1), ("D5", 2)]
    tune = A + B + C + C + A + B
    halves = ["C", "C", "F", "C", "F", "C", "G", "C", "C", "F", "C", "G", "C", "F", "C", "G", "C", "C", "F", "C", "F", "C", "G", "C"]
    for k, p in enumerate((72, 76, 79, 84)): s.note(LEAD, k * 0.5, 1.5, p + 12, 80)          # a little run up, like winding
    t = 4; sections = [(0, "intro"), (4, "first part"), (20, "middle"), (36, "last part")]
    lead(s, t, tune, up=-12, vel=100)
    for k, c in enumerate(halves):                  # two chords a bar: bass note, then the chord broken upwards
        b = t + 2 * k; tones = CHORD[c]
        s.note(BASS, b, 1.8, 36 + tones[0] % 12, 80)
        for j, tn in enumerate(tones): s.note(CHORDS, b + 0.5 + j * 0.5, 0.9, 60 + tn, 58)
        s.note(PAD, b, 2.0, 60 + tones[0], 50); s.note(PAD, b, 2.0, 60 + tones[1], 44)
        if 16 <= 2 * k < 32: s.note(DRUMS, b + 1, 0.2, 81, 40)                             # a triangle in the middle part
    t += 48
    for k, p in enumerate((60, 64, 67, 72)): s.note(LEAD, t + k * 0.25, 3.0, p + 12, 84)
    s.note(BASS, t, 3.0, 36, 84); sections.append((t, "end"))
    finish(s, "twinkle", "Twinkle, twinkle, little star", t + 3, sections)

# ---- Old MacDonald had a farm (G) ----
def macdonald():
    s = Song(122); band(s, lead=105, lead2=71)      # banjo with a clarinet under it
    s.prog(FX, 58, 96, 90)                          # tuba: the cow
    a1 = [("G4", 1), ("G4", 1), ("G4", 1), ("D4", 1), ("E4", 1), ("E4", 1), ("D4", 2), ("B4", 1), ("B4", 1), ("A4", 1), ("A4", 1)]
    A = a1 + [("G4", 3), ("D4", 1)]
    A2 = a1 + [("G4", 3), ("D4", .5), ("D4", .5)]
    Bm = [("G4", 1), ("G4", 1), ("G4", 1), ("D4", .5), ("D4", .5), ("G4", 1), ("G4", 1), ("G4", 1), ("R", 1),
          ("G4", .5), ("G4", .5), ("G4", 1), ("G4", .5), ("G4", .5), ("G4", 1), ("G4", .5), ("G4", .5), ("G4", .5), ("G4", .5), ("G4", 1), ("G4", 1)]
    A3 = a1 + [("G4", 4)]
    chords = [["G"], ["C", "G"], ["G", "D"], ["G"]]
    count_in(s, 4)
    t = 4; sections = [(0, "intro"), (4, "verse"), (20, "verse again"), (36, "moo moo"), (52, "last line")]
    lead(s, t, A + A2 + Bm + A3, up=0, vel=108)
    plan = chords * 2 + [["G"]] * 4 + chords
    for k, bar in enumerate(plan):
        if len(bar) == 1: comp(s, t + 4 * k, bar[0], lively=True)
        else:
            comp(s, t + 4 * k, bar[0], beats=2, lively=True); comp(s, t + 4 * k + 2, bar[1], beats=2, lively=True)
    for bar, beats in ((9, (2.0,)), (10, (0.5, 2.5)), (11, (2.0, 3.0))):                    # a low brass "moo" answering
        for off in beats: s.note(FX, t + 4 * 8 + (bar - 9) * 4 + off, 0.45, 43, 96)
    t += 64
    for k, tn in enumerate(CHORD["G"]): s.note(CHORDS, t + 0.02 * k, 2.0, 55 + tn, 84)
    s.note(BASS, t, 2.0, 31, 100); s.note(DRUMS, t, 0.5, 49, 78)
    sections.append((t, "end"))
    finish(s, "macdonald", "Old MacDonald had a farm", t + 2, sections)

def comp3(s, bar_beat, root, key_oct=4, bell=True, vel=62):
    """one bar of waltz: bass on 1, chord on 2 and 3"""
    tones = CHORD[root]; base = 12 * (key_oct + 1)
    s.note(BASS, bar_beat, 0.95, 36 + tones[0] % 12, 94); s.note(DRUMS, bar_beat, 0.2, 36, 80)
    for b in (1, 2):
        for k, tn in enumerate(tones): s.note(CHORDS, bar_beat + b + 0.012 * k, 0.45, base + tn, vel)
        s.note(DRUMS, bar_beat + b, 0.1, 42, 40)
        if bell: s.note(DRUMS, bar_beat + b, 0.1, 83, 46)                      # sleigh bell

def sleigh(s, start, beats, vel=58):
    for b in range(beats): s.note(DRUMS, start + b, 0.1, 83, vel if b % 2 == 0 else vel - 14)

def flat(*bars):
    return [n for b in bars for n in b]

# ---- Jingle bells (C): verse, then the chorus ----
def jingle():
    s = Song(214); band(s, lead=9, lead2=73)        # glockenspiel with a flute under it
    s.prog(FX, 61, 78, 84)                          # brass, joining for the chorus
    v = flat([("G3", 1), ("E4", 1), ("D4", 1), ("C4", 1)], [("G3", 3), ("G3", .5), ("G3", .5)], [("G3", 1), ("E4", 1), ("D4", 1), ("C4", 1)], [("A3", 4)],
             [("A3", 1), ("F4", 1), ("E4", 1), ("D4", 1)], [("B3", 4)], [("G4", 1), ("G4", 1), ("F4", 1), ("D4", 1)], [("E4", 4)],
             [("G3", 1), ("E4", 1), ("D4", 1), ("C4", 1)], [("G3", 4)], [("G3", 1), ("E4", 1), ("D4", 1), ("C4", 1)], [("A3", 3), ("A3", 1)],
             [("A3", 1), ("F4", 1), ("E4", 1), ("D4", 1)], [("G4", 1), ("G4", 1), ("G4", 1), ("G4", 1)], [("A4", 1), ("G4", 1), ("F4", 1), ("D4", 1)], [("C4", 2), ("G4", 2)])
    c4 = flat([("E4", 1), ("E4", 1), ("E4", 2)], [("E4", 1), ("E4", 1), ("E4", 2)], [("E4", 1), ("G4", 1), ("C4", 1.5), ("D4", .5)], [("E4", 4)])
    c56 = flat([("F4", 1), ("F4", 1), ("F4", 1.5), ("F4", .5)], [("F4", 1), ("E4", 1), ("E4", 1), ("E4", .5), ("E4", .5)])
    ch = c4 + c56 + flat([("E4", 1), ("D4", 1), ("D4", 1), ("E4", 1)], [("D4", 2), ("G4", 2)]) + c4 + c56 + flat([("G4", 1), ("G4", 1), ("F4", 1), ("D4", 1)], [("C4", 4)])
    vc = ["C", "C", "C", "F", "F", "G", "G", "C", "C", "C", "C", "F", "F", "C", "G", "C"]
    cc = ["C", "C", "C", "C", "F", "C", "D", "G", "C", "C", "C", "C", "F", "C", "G", "C"]
    sleigh(s, 0, 8, 70); comp(s, 0, "C", drums=False); comp(s, 4, "G", drums=False)           # two bars of sleigh bells
    t = 8; sections = [(0, "intro"), (8, "verse 1"), (24, "verse 2"), (40, "verse 3"), (56, "verse 4"), (72, "chorus 1"), (88, "chorus 2"), (104, "chorus 3"), (120, "chorus 4")]
    lead(s, t, v, up=12, vel=104)
    for k, c in enumerate(vc): comp(s, t + 4 * k, c); sleigh(s, t + 4 * k, 4)
    t += 64
    lead(s, t, ch, up=12, vel=114); lead(s, t, ch, up=0, vel=96, double=False, ch=FX)
    for k, c in enumerate(cc): comp(s, t + 4 * k, c); sleigh(s, t + 4 * k, 4, 72)
    t += 64
    for k, tn in enumerate(CHORD["C"]): s.note(CHORDS, t + 0.02 * k, 2.0, 60 + tn, 86)
    s.note(BASS, t, 2.0, 36, 100); s.note(DRUMS, t, 0.5, 49, 80); s.note(LEAD, t, 2.0, 84, 104); s.note(DRUMS, t, 0.3, 83, 80)
    sections = [(0, "intro"), (8, "verse a"), (40, "verse b"), (72, "chorus a"), (104, "chorus b"), (t, "end")]
    finish(s, "jingle", "Jingle bells", t + 2, sections, bar=4, bar0=0)

# ---- We wish you a merry Christmas (G, in three) ----
def wish():
    s = Song(168); band(s, lead=9, lead2=61)        # glockenspiel over brass
    V = flat([("G4", 1), ("G4", .5), ("A4", .5), ("G4", .5), ("F#4", .5)], [("E4", 1), ("E4", 1), ("E4", 1)],
             [("A4", 1), ("A4", .5), ("B4", .5), ("A4", .5), ("G4", .5)], [("F#4", 1), ("D4", 1), ("D4", 1)],
             [("B4", 1), ("B4", .5), ("C5", .5), ("B4", .5), ("A4", .5)], [("G4", 1), ("E4", 1), ("D4", .5), ("D4", .5)],
             [("E4", 1), ("A4", 1), ("F#4", 1)])
    R = flat([("G4", 1), ("G4", 1), ("G4", 1)], [("F#4", 2), ("F#4", 1)], [("G4", 1), ("F#4", 1), ("E4", 1)], [("D4", 2), ("A4", 1)],
             [("B4", 1), ("A4", 1), ("G4", 1)], [("D5", 1), ("D4", 1), ("D4", .5), ("D4", .5)], [("E4", 1), ("A4", 1), ("F#4", 1)])
    tune = [("D4", 1)] + V + [("G4", 2), ("D4", 1)] + R + [("G4", 2), ("D4", 1)] + V + [("G4", 3)]
    vc = ["G", "C", "A", "D", "B", "Em", "D", "G"]; rc = ["G", "D", "Em", "D", "G", "G", "D", "G"]
    comp3(s, 0, "G"); comp3(s, 3, "D")              # two bars in, the tune's first note is the last beat of the second
    t = 5
    lead(s, t, tune, up=12, vel=108)
    for k, c in enumerate(vc + rc + vc): comp3(s, t + 1 + 3 * k, c)
    end = t + 1 + 72
    for k, tn in enumerate(CHORD["G"]): s.note(CHORDS, end + 0.02 * k, 2.0, 55 + tn, 86)
    s.note(BASS, end, 2.0, 31, 100); s.note(DRUMS, end, 0.5, 49, 78)
    sections = [(0, "intro"), (6, "we wish you"), (30, "good tidings"), (54, "we wish you again"), (end, "end")]
    finish(s, "wish", "We wish you a merry Christmas", end + 2, sections, bar=3, bar0=0)

# ---- Deck the halls (C) ----
def deck():
    s = Song(136); band(s, lead=9, lead2=6)         # glockenspiel over harpsichord
    A = flat([("G4", 1.5), ("F4", .5), ("E4", 1), ("D4", 1)], [("C4", 1), ("D4", 1), ("E4", 1), ("C4", 1)],
             [("D4", .5), ("E4", .5), ("F4", .5), ("D4", .5), ("E4", 1.5), ("D4", .5)], [("C4", 1), ("B3", 1), ("C4", 2)])
    B = flat([("D4", 1.5), ("E4", .5), ("F4", 1), ("D4", 1)], [("E4", 1.5), ("F4", .5), ("G4", 1), ("D4", 1)],
             [("E4", .5), ("F#4", .5), ("G4", 1), ("A4", .5), ("B4", .5), ("C5", 1)], [("B4", 1), ("A4", 1), ("G4", 2)])
    C = flat([("G4", 1.5), ("F4", .5), ("E4", 1), ("D4", 1)], [("C4", 1), ("D4", 1), ("E4", 1), ("C4", 1)],
             [("A4", .5), ("A4", .5), ("A4", .5), ("A4", .5), ("G4", 1.5), ("F4", .5)], [("E4", 1), ("D4", 1), ("C4", 2)])
    chords = ["C", "C", "G", "C", "C", "C", "G", "C", "G", "C", "G", "G", "C", "C", "F", "C"]
    sleigh(s, 0, 8, 66); comp(s, 0, "C", drums=False); comp(s, 4, "G", drums=False)
    t = 8
    lead(s, t, A + A + B + C, up=12, vel=108)
    for k, c in enumerate(chords): comp(s, t + 4 * k, c); sleigh(s, t + 4 * k, 4, 54)
    t += 64
    for k, tn in enumerate(CHORD["C"]): s.note(CHORDS, t + 0.02 * k, 2.0, 60 + tn, 86)
    s.note(BASS, t, 2.0, 36, 100); s.note(DRUMS, t, 0.5, 49, 78); s.note(LEAD, t, 2.0, 84, 100)
    sections = [(0, "intro"), (8, "deck the halls"), (16, "fa la la 1"), (24, "tis the season"), (32, "fa la la 2"),
                (40, "don we now"), (48, "fa la la 3"), (56, "troll the carol"), (64, "fa la la 4"), (t, "end")]
    finish(s, "deck", "Deck the halls", t + 2, sections, bar=4, bar0=0)

# ---- Silent night (C, in three, slow): a music box with strings far back ----
def silent():
    s = Song(104); band(s, lead=10, lead2=11)       # music box over vibraphone
    s.prog(CHORDS, 46, 64, 40)                      # harp for the broken chords
    a = [("G4", 1.5), ("A4", .5), ("G4", 1), ("E4", 3)]
    b = [("A4", 2), ("A4", 1), ("C5", 1.5), ("B4", .5), ("A4", 1), ("G4", 1.5), ("A4", .5), ("G4", 1), ("E4", 3)]
    tune = a + a + [("D5", 2), ("D5", 1), ("B4", 3), ("C5", 2), ("C5", 1), ("G4", 3)] + b + b + \
        [("D5", 2), ("D5", 1), ("F5", 1.5), ("D5", .5), ("B4", 1), ("C5", 3), ("E5", 3), ("C5", 1), ("G4", 1), ("E4", 1), ("G4", 1.5), ("F4", .5), ("D4", 1), ("C4", 3), ("C4", 3)]
    chords = ["C"] * 4 + ["G", "G", "C", "C"] + ["F", "F", "C", "C"] * 2 + ["G", "G", "C", "C"] + ["C", "G", "C", "C"]
    for k, p in enumerate((60, 64, 67)): s.note(CHORDS, k, 2.5, p, 60)                       # one bar of harp to start
    t = 3
    lead(s, t, tune, up=0, vel=98)
    for k, c in enumerate(chords):
        b0 = t + 3 * k; tones = CHORD[c]
        s.note(BASS, b0, 2.8, 36 + tones[0] % 12, 74)
        for j in (0, 1, 2): s.note(CHORDS, b0 + j, 1.4, 60 + tones[j], 54)
        s.note(PAD, b0, 3.0, 60 + tones[0], 46); s.note(PAD, b0, 3.0, 60 + tones[1], 40)
    end = t + 72
    for k, p in enumerate((60, 64, 67, 72)): s.note(LEAD, end + k * 0.3, 3.0, p + 12, 80)
    s.note(BASS, end, 3.0, 36, 76)
    sections = [(0, "intro"), (3, "silent night"), (15, "all is calm"), (27, "round yon virgin"), (39, "holy infant"),
                (51, "sleep in heavenly peace"), (63, "sleep in heavenly peace again"), (end, "end")]
    finish(s, "silent", "Silent night", end + 3, sections, bar=3, bar0=3)

# ---- O Tannenbaum (C, in three) ----
def tannenbaum():
    s = Song(104); band(s, lead=9, lead2=73)        # glockenspiel with a flute under it
    s.prog(CHORDS, 46, 70, 40)                      # harp
    L1 = flat([("C4", .75), ("C4", .25), ("C4", 1.5), ("D4", .5)], [("E4", .75), ("E4", .25), ("E4", 1.5), ("E4", .5)],
              [("D4", .5), ("E4", .5), ("F4", 1), ("B3", 1)])
    M = flat([("G4", .5), ("E4", .5), ("A4", 1.5), ("G4", .5)], [("G4", .5), ("F4", .5), ("F4", 1.5), ("F4", .5)],
             [("F4", .5), ("D4", .5), ("G4", 1.5), ("F4", .5)], [("F4", .5), ("E4", .5), ("E4", 1), ("G3", 1)])
    tune = [("G3", 1)] + L1 + [("D4", 1), ("C4", 1), ("G3", 1)] + L1 + [("D4", 1), ("C4", 1), ("R", .5), ("G4", .5)] + M + L1 + [("D4", 1), ("C4", 2)]
    chords = ["C", "C", "G", "C"] * 2 + ["C", "G", "G", "C"] + ["C", "C", "G", "C"]
    comp3(s, 0, "C", bell=False); comp3(s, 3, "G", bell=False)
    t = 5
    lead(s, t, tune, up=12, vel=104)
    for k, c in enumerate(chords): comp3(s, t + 1 + 3 * k, c, bell=(k >= 8), vel=56)
    end = t + 1 + 48
    for k, tn in enumerate(CHORD["C"]): s.note(CHORDS, end + 0.02 * k, 2.5, 60 + tn, 84)
    s.note(BASS, end, 2.5, 36, 96); s.note(LEAD, end, 2.5, 84, 96)
    sections = [(0, "intro"), (6, "o tannenbaum"), (18, "o tannenbaum again"), (30, "du gruenst nicht nur"), (42, "o tannenbaum last"), (end, "end")]
    finish(s, "tannenbaum", "O Tannenbaum", end + 2, sections, bar=3, bar0=0)

wheels(); twinkle(); macdonald(); jingle(); wish(); deck(); silent(); tannenbaum()
