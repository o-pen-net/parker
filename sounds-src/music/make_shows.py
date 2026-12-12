"""Write the garage's music shows from the music itself.

For every track: read the clip (wav/<key>.wav), find its beats, its loud hits and how loud it is over time, cut it
into sections, and lay out cues: which light scene plays, the theme colour, white flashes on the big hits, when the
five doors and the star gate open and close, what the eyes do. Each track has a small "character" (palette, the
scenes that suit it, how busy the doors are) in TRACKS below; the timing comes from the audio.

Output:
  ../../include/show_data.h  the cue tables for show_engine.h
  ../../parker.yaml       between the marker lines "tracks: ...": the sound files, the track list, "play track n"
  shows/<key>.json        the cues and curves, for the storyboard picture and the web preview
Rules built in (the same as for a hand-made show): doors and gate only through their normal switches;
at least 3.5 s between two door commands and 2.5 s between two gate commands; doors and gate never start in the same
instant (0.4 s apart); white flashes are capped at 50 % in lights_fx.h; everything is closed and dark at the end.
Needs the clips in wav/ (made by make_clips.py from the original recordings, which are not in this repository:
see sources.json and sources_carols.json). Without every clip it stops and writes nothing.
Run: python make_shows.py
"""
import json, sys, wave, zlib
from pathlib import Path
import numpy as np

HERE = Path(__file__).resolve().parent
FW = HERE.parent.parent
(HERE / "shows").mkdir(exist_ok=True)

# scenes (lights_fx.h, enum Scene) and eyes (eyes.h, enum Mode)
S = dict(OFF=0, ROUND=1, RIVER=2, PINGPONG=3, FILL=4, ONE_BY_ONE=5, UPDOWN=6, POLICE=7, FIREWORKS=8, HEARTBEAT=9,
         OCEAN=10, FIRE=11, SUNRISE=12, DISCO=13, SPARKLE=14, RACE=15, METER=16, SHUFFLE=17, SOLID=18, THEME_ROUND=19,
         THEME_SPARKLE=20, THEME_WAVE=21, BLACK=22)
EYE = dict(AUTO=0, DEMO=1, LOOK=2, HAPPY=3, WINK=4, SURPRISED=5, LOVE=6, ANGRY=7, SAD=8, SLEEPY=9, CROSS=10, DIZZY=11)
K = dict(SCENE=0, THEME=1, FLASH=2, BEAT=3, DOORS=4, GATE=5, EYES=6, END=7)
RED, ORANGE, GOLD, GREEN, SKY, BLUE, PURPLE, PINK, WHITE = ((255, 30, 20), (255, 110, 0), (255, 180, 0), (20, 220, 50),
    (90, 200, 255), (20, 60, 255), (150, 40, 255), (255, 60, 170), (255, 225, 180))

# index = position in the select "Music: track".
# Every other show is a script: a list of segments (when, lights, star gate, doors, eyes, flash at its start).
#   when:   seconds, ("bar", n) for the tunes written out in synth/ (bar n of their beat grid), or ("auto", i) for the
#           i-th section the analysis finds in a recording (cut at a strong hit every 4.5 to 8 s)
#   lights: a name from LIGHTS below ("hits" = every strip one full colour that changes on the strong beats, the look
#           of the first hand-made show), or None to keep what is playing
#   gate:   how the star gate moves through the segment, a name from the gate patterns in gate_cues() (the idea:
#           hold it at some point, move it slowly, then fast, then slow again)
#   doors:  "open", "close", "wave" (shut and open again) or None
# The timing inside a segment (colour changes, gate moves on the beat) comes from the music.
def seg(when, lights, gate, doors=None, eyes=None, flash=False):
    return dict(when=when, lights=lights, gate=gate, doors=doors, eyes=eyes, flash=flash)
B = lambda n: ("bar", n)
A = lambda i: ("auto", i)
XRED, XGREEN, XWHITE = (255, 20, 10), (10, 200, 40), (255, 235, 200)
TRACKS = [
    dict(key="william_tell", title="Rossini: William Tell", palette=[GOLD, RED, WHITE, BLUE, ORANGE], script=[
        # the trumpet call (to 10.5 s) is the start lights; lights out in the pause; green, gate and doors as the gallop starts
        seg(0.0, "hits", "nod", eyes="SURPRISED"), seg(7.0, "race", "shut", eyes="LOOK"),
        seg(11.5, None, "open", "open", "HAPPY"), seg(14.6, "round", "bounce"),
        seg(16.2, "hits", "bounce", eyes="SURPRISED", flash=True), seg(22.1, "river", "slowfast", "wave", "LOVE", True),
        seg(29.2, "disco", "kick", eyes="DIZZY", flash=True), seg(35.0, "fireworks", "tremble", eyes="SURPRISED", flash=True)]),
    dict(key="can_can", off=True, acts=['CONDUCTOR', 'LASHES', 'MARBLE', 'BELLS', 'LASHES', 'CONDUCTOR', 'MARBLE'], title="Offenbach: Can-can", palette=[PINK, RED, GOLD, PURPLE, WHITE], script=[
        seg(A(0), "themesparkle", "slow_open", eyes="LOOK"), seg(A(1), "updown", "kick", "open", "HAPPY", True),   # the kicks
        seg(A(2), "hits", "bounce", eyes="LOVE"), seg(A(3), "river", "wave", "wave", "DIZZY", True),
        seg(A(4), "updown", "kick", eyes="WINK"), seg(A(5), "disco", "tremble", eyes="HAPPY", flash=True),
        seg(A(6), "fireworks", "bounce", eyes="LOVE", flash=True)]),
    dict(key="mountain_king", off=True, acts=['FOLLOW', 'MARBLE', 'LASHES', 'CONDUCTOR', 'MARBLE', 'LASHES', 'CONDUCTOR', 'LASHES'], title="Grieg: Mountain king", palette=[PURPLE, GREEN, RED, ORANGE, (120, 255, 0)], script=[
        seg(A(0), "wave", "peek", eyes="CROSS"), seg(A(1), "hits", "steps", "open", "ANGRY", True),               # trolls peeking out
        seg(A(2), "disco", "bounce", eyes="DIZZY"), seg(A(3), "fire", "slowfast", "wave", "ANGRY", True),
        seg(A(4), "hits", "kick", eyes="SURPRISED"), seg(A(5), "themeround", "bounce", eyes="ANGRY", flash=True),
        seg(A(6), "disco", "tremble", eyes="DIZZY", flash=True), seg(A(7), "hits", "kick", eyes="SURPRISED", flash=True)]),
    dict(key="bumblebee", off=True, acts=['MARBLE', 'MARBLE', 'LASHES', 'MARBLE', 'CONDUCTOR', 'MARBLE'], title="Rimsky-Korsakov: Bumblebee", palette=[GOLD, ORANGE, WHITE, (255, 240, 0)], script=[
        seg(A(0), "themeround", "peek", eyes="LOOK"), seg(A(1), "pingpong", "bounce", "open", "DIZZY", True),
        seg(A(2), "hits", "kick", eyes="CROSS"), seg(A(3), "round", "wave", "wave", "SURPRISED", True),
        seg(A(4), "disco", "tremble", eyes="DIZZY"), seg(A(5), "themeround", "slowfast", eyes="LOOK", flash=True)]),
    dict(key="radetzky", off=True, acts=['CONDUCTOR', 'CONDUCTOR', 'LASHES', 'MARBLE', 'CONDUCTOR', 'LASHES', 'CONDUCTOR'], title="Strauss: Radetzky march", palette=[RED, WHITE, GOLD, RED, BLUE], script=[
        seg(A(0), "hits", "nod", eyes="SURPRISED"), seg(A(1), "onebyone", "bounce", "open", "HAPPY", True),          # marching
        seg(A(2), "hits", "steps", eyes="WINK"), seg(A(3), "updown", "bounce", "wave", "HAPPY", True),
        seg(A(4), "fill", "kick", eyes="LOVE"), seg(A(5), "hits", "bounce", eyes="SURPRISED", flash=True),
        seg(A(6), "river", "tremble", eyes="HAPPY", flash=True)]),
    dict(key="wheels", acts=[None, 'CAR', 'CAR', 'COMB', 'CAR', 'LASHES', 'COMB'], title="The wheels on the bus", palette=[GOLD, RED, BLUE, GREEN, SKY], grid=True, script=[
        seg(0.0, "hits", "shut", eyes="SURPRISED"), seg(B(1), "round", "wave", eyes="HAPPY"),                       # round and round: the gate rolls
        seg(B(5), "round", "wave", "open", "LOOK", True), seg(B(7), "hits", "steps", eyes="LOVE"),                 # all through the town
        seg(B(9), "disco", "bounce", eyes="HAPPY", flash=True), seg(B(13), "river", "kick", "wave", "WINK", True),
        seg(B(15), "hits", "tremble", eyes="LOVE")]),
    dict(key="macdonald", acts=[None, 'COMB', 'CAR', 'COMB', 'MARBLE', 'COMB', 'CAR', 'COMB'], title="Old MacDonald had a farm", palette=[GREEN, SKY, RED, GOLD, ORANGE], grid=True, script=[
        seg(0.0, "hits", "shut", eyes="SURPRISED"), seg(B(1), "onebyone", "nod", eyes="HAPPY"),
        seg(B(3), "hits", "steps", eyes="LOOK"), seg(B(5), "fill", "nod", "open", "HAPPY", True),                   # E-I-E-I-O: the gate climbs
        seg(B(7), "hits", "steps", eyes="WINK"), seg(B(9), "pingpong", "kick", eyes="SURPRISED", flash=True),      # a kick on every moo
        seg(B(13), "river", "bounce", "wave", "LOVE", True), seg(B(15), "hits", "tremble", eyes="WINK")]),
    dict(key="twinkle", acts=['MOON', 'MOON', 'MOON', 'COMB', 'MOON', 'MOON'], title="Twinkle, twinkle, little star", palette=[(20, 30, 150), GOLD, PURPLE, WHITE, (40, 80, 255)],
         grid=True, calm=True, brightness=55, script=[
        seg(0.0, "themesparkle", "shut", eyes="LOOK"), seg(B(1), "sparkle", "slow_open", eyes="LOVE"),             # the star's own gate rises slowly
        seg(B(3), "themesparkle", "hold", "open", "HAPPY"), seg(B(5), "wave", "breathe", eyes="LOOK"),             # up above the world so high
        seg(B(9), "sparkle", "steps_down", eyes="LOVE"), seg(B(11), "themesparkle", "slow_shut", eyes="SLEEPY")]),
    dict(key="lullaby", off=True, title="Brahms: Lullaby", palette=[(20, 40, 160), (110, 50, 220), (255, 120, 160), (255, 150, 60)],
         calm=True, brightness=35, script=[
        seg(A(0), "themesparkle", "slow_open", eyes="SLEEPY"), seg(A(1), "wave", "breathe", "open", "LOVE"),
        seg(A(2), "themesparkle", "breathe", eyes="SLEEPY"), seg(A(3), "wave", "breathe", eyes="SLEEPY"),
        seg(A(4), "themesparkle", "breathe", eyes="LOVE"), seg(A(5), "wave", "slow_shut", eyes="SLEEPY")]),
    # Christmas: real recordings, so the sections come from the analysis, like the other recordings.
    dict(key="jingle", title="Jingle bells", palette=[XRED, XGREEN, XWHITE, GOLD], script=[
        seg(A(0), "hits", "nod", eyes="SURPRISED"), seg(A(1), "updown", "bounce", "open", "HAPPY", True),
        seg(A(2), "hits", "kick", eyes="LOVE", flash=True), seg(A(3), "disco", "bounce", "wave", "HAPPY"),
        seg(A(4), "hits", "kick", eyes="LOVE", flash=True), seg(A(5), "fireworks", "tremble", eyes="WINK", flash=True),
        seg(A(6), "river", "bounce", eyes="HAPPY")]),
    dict(key="wish", acts=['BELLS', 'SNOW', 'CONDUCTOR', 'CAR', 'SNOW', 'BELLS', 'LASHES'], title="We wish you a merry Christmas", palette=[XGREEN, XRED, GOLD, XWHITE], script=[
        seg(A(0), "hits", "nod", eyes="SURPRISED"), seg(A(1), "updown", "wave", "open", "HAPPY", True),
        seg(A(2), "hits", "steps", eyes="LOVE"), seg(A(3), "onebyone", "nod", eyes="LOOK"),
        seg(A(4), "river", "slowfast", "wave", "HAPPY", True), seg(A(5), "hits", "kick", eyes="LOVE", flash=True),
        seg(A(6), "fireworks", "bounce", eyes="WINK", flash=True)]),
    dict(key="deck", acts=['BELLS', 'SNOW', 'CONDUCTOR', 'CAR', 'BELLS'], title="Deck the halls", palette=[XRED, GOLD, XGREEN, XWHITE, PURPLE], script=[
        seg(A(0), "hits", "nod", eyes="SURPRISED"), seg(A(1), "disco", "tremble", "open", "HAPPY", True),
        seg(A(2), "hits", "kick", eyes="LOVE", flash=True), seg(A(3), "updown", "bounce", "wave", "HAPPY", True),
        seg(A(4), "fireworks", "tremble", eyes="WINK", flash=True)]),
    # A lively version, so a lively show (no longer the calm one).
    dict(key="silent", acts=['SNOW', 'CONDUCTOR', 'BELLS', 'CAR', 'LASHES', 'SNOW', 'BELLS'], title="Silent night", palette=[(255, 160, 50), (40, 80, 255), XWHITE, XRED, PURPLE], script=[
        seg(A(0), "hits", "nod", eyes="SURPRISED"), seg(A(1), "updown", "bounce", "open", "HAPPY", True),
        seg(A(2), "hits", "steps", eyes="LOVE"), seg(A(3), "river", "wave", "wave", "DIZZY", True),
        seg(A(4), "disco", "kick", eyes="HAPPY", flash=True), seg(A(5), "hits", "bounce", eyes="LOVE", flash=True),
        seg(A(6), "fireworks", "tremble", eyes="WINK", flash=True)]),
    dict(key="tannenbaum", acts=['SNOW', 'MOON', 'SNOW', 'COMB', 'MOON', 'SNOW'], title="O Tannenbaum", palette=[XGREEN, GOLD, XRED, XWHITE, (0, 140, 60)],
         calm=True, brightness=55, script=[
        seg(A(0), "themesparkle", "steps", eyes="LOOK"), seg(A(1), "wave", "hold", "open", "LOVE"),                 # the tree grows: the gate climbs
        seg(A(2), "sparkle", "breathe", eyes="HAPPY"), seg(A(3), "themesparkle", "wave", eyes="LOVE"),
        seg(A(4), "wave", "breathe", eyes="LOOK"), seg(A(5), "themesparkle", "slow_shut", eyes="SLEEPY")]),
]
# Tracks marked off=True are not put into the firmware (to save room); their clips are not part of this repository.
# To bring one back: download its recording (sources.json), run make_clips.py <key>, delete the mark, run this again.
ALL_TRACKS = TRACKS
TRACKS = [t for t in ALL_TRACKS if not t.get("off")]
LIGHTS = dict(hits="SOLID", river="RIVER", disco="DISCO", round="ROUND", themeround="THEME_ROUND", updown="UPDOWN", fill="FILL",
              onebyone="ONE_BY_ONE", sparkle="SPARKLE", themesparkle="THEME_SPARKLE", wave="THEME_WAVE", fireworks="FIREWORKS",
              meter="METER", race="RACE", pingpong="PINGPONG", police="POLICE", fire="FIRE", ocean="OCEAN", heartbeat="HEARTBEAT")
K["GATE_POS"] = 8
K.update(EYE_ACT=9, EYE_HIT=10, EYE_LOOK=11, THING=12, THING_OFF=13, STORY=14)
S["GAME"] = 27                                    # every LED painted from outside (games.h, story.h)
S["SCORE"] = 26                                   # lights_fx.h: S_INSTALL 23, S_INSTALL_OK 24, S_INSTALL_FAIL 25, S_SCORE 26
MOVE = dict(BG=0, STRIKE=1, FILL=2, POOL=3, OUT=4, BLACK=5)      # lights_fx.h, enum MoveKind
BAYS, STAR, WING, BACK, ALL = 0, 1, 2, 3, 255     # strips; positions count LEDs from the corner block outwards
ACT = dict(NONE=0, FOLLOW=1, CONDUCTOR=2, MARBLE=3, SNOW=4, COMB=5, MOON=6, LASHES=7, BELLS=8, CAR=9)   # eyes_show.h

class Score:
    """A scored show: nothing runs by itself. Every light is
    placed on the time line; pools and fills are given the moment they ARRIVE and set off early enough to get there."""
    def __init__(self, L): self.L = L; self.moves = []; self.cues = []; self.gate_pct = 0.0
    def _m(self, t, kind, strip, frm=0, to=0, width=1, col=0, level=1.0, hold=0.0, dur=0.0, decay=0.0):
        q = lambda v: int(round(v * 4))
        self.moves.append((max(0.0, float(t)), MOVE[kind], strip, q(frm), q(to), max(1, q(width)), col,
                           int(round(level * 100)), int(round(hold * 100)), min(255, int(round(dur / 0.04))), min(255, int(round(decay / 0.04)))))
    def bg(self, t, strip, col, level, fade=0.4): self._m(t, "BG", strip, col=col, level=level, dur=fade)
    def strike(self, t, strip, pos, width, col, level=1.0, decay=0.5, hold=0.0): self._m(t, "STRIKE", strip, to=pos, width=width, col=col, level=level, hold=hold, decay=decay)
    @staticmethod
    def _travel(arrive, travel):
        """the travel time as the board will run it (steps of 40 ms, at most 10.2 s); it must fit before `arrive`"""
        tq = round(travel / 0.04) * 0.04
        assert 0 <= tq <= 10.2 and arrive - tq >= -1e-9, ("a light cannot set off before the music starts or travel that long", arrive, travel)
        return tq
    def fill(self, arrive, strip, frm, to, col, level=1.0, travel=0.5, decay=0.0, hold=1.0):
        tq = self._travel(arrive, travel); self._m(arrive - tq, "FILL", strip, frm, to, 1, col, level, hold, tq, decay)
    def pool(self, arrive, strip, frm, to, width, col, level=1.0, travel=1.0, decay=0.0, hold=1.0):
        tq = self._travel(arrive, travel); self._m(arrive - tq, "POOL", strip, frm, to, width, col, level, hold, tq, decay)
    def out(self, t, strip, fade=0.5): self._m(t, "OUT", strip, decay=fade)
    def black(self, t): self._m(t, "BLACK", ALL)
    def cue(self, t, kind, a=0): self.cues.append((max(0.0, float(t)), K[kind], int(a)))
    def gate(self, arrive, pct, travel):
        """the gate is at `pct` percent open exactly at `arrive`; travel is rounded to a time the engine has"""
        c = min(range(8), key=lambda k: abs(GATE_MS[k] / 1000 - travel))
        real = max(GATE_MS[c] / 1000, abs(pct - self.gate_pct) / 100 * 0.4)        # the engine never swings faster than 0.4 s for the full way
        assert arrive - real >= 0, ("the gate cannot set off before the music starts", arrive, travel)
        self.cue(arrive - real, "GATE_POS", int(round(pct / 5)) | (c << 5)); self.gate_pct = pct
    def doors(self, t, op): self.cue(t - 0.10, "DOORS", op)          # the jump is seen about a tenth of a second after the command
    def eyes(self, t, name): self.cue(t, "EYES", EYE[name])
    def act(self, t, name): self.cue(t, "EYE_ACT", ACT[name])
    def hit(self, t, arg=0): self.cue(t, "EYE_HIT", arg)
    def bell(self, t, side): self.cue(t - 0.12, "EYE_HIT", side)       # the clapper touches the rim 0.12 s after its cue (0 left, 1 right, 2 both)
    def car(self, arrive, to_left, travel): self.cue(arrive - travel, "EYE_HIT", 2 * int(round(travel / 0.2)) + (1 if to_left else 0))
    def look(self, t, x, y=0): self.cue(t, "EYE_LOOK", ((max(-8, min(7, x)) + 8) << 4) | (max(-8, min(7, y)) + 8))
    def flash(self, t): self.cue(t, "FLASH", 18)
    def thing(self, t, n): self.cue(t, "THING", n)                  # a picture of the animals game (zoo.h) comes onto the screens
    def thing_off(self, t, back_to_eyes=False): self.cue(t, "THING_OFF", 1 if back_to_eyes else 0)

def beats_of(key):
    """a steady beat for a recording (needs librosa; cached in beats/<key>.json)"""
    p = HERE / "beats" / f"{key}.json"
    if not p.exists():
        import subprocess
        (HERE / "beats").mkdir(exist_ok=True)
        code = ("import librosa, json, numpy as np, warnings; warnings.filterwarnings('ignore');"
                f"y, sr = librosa.load(r'{HERE / 'wav' / (key + '.wav')}', sr=22050);"
                "env = librosa.onset.onset_strength(y=y, sr=sr, hop_length=256);"
                "tempo, b = librosa.beat.beat_track(onset_envelope=env, sr=sr, hop_length=256, units='time');"
                f"json.dump(dict(tempo=float(np.atleast_1d(tempo)[0]), beats=[round(float(x) - 0.045, 3) for x in b]), open(r'{p}', 'w'))")
        subprocess.run([sys.executable, "-c", code], check=True, capture_output=True)       # needs librosa
    return json.load(open(p))["beats"]                 # 45 ms earlier than librosa reports: it trails the real attack by about that much

def score_william_tell(sc, an):
    GOLD_, BLUE_, AMBER_ = 0, 1, 2
    hits = lambda a, b, gap: [t for t in spaced([t for t, s in an["onsets"] if a <= t < b and s >= 0.55], gap)]
    sc.cue(0, "SCENE", S["SCORE"]); sc.bg(0.0, ALL, BLUE_, 0.22, 0.3)
    # The screens tell "One Wheel Short" (story_tell.h). The lights and motors below are unchanged;
    # the eye cues stay in the score but are not seen while the story has the screens.
    sc.cue(0, "STORY", 2)
    sc.act(0, "CONDUCTOR")                                                # the baton comes down on every trumpet attack
    for t in hits(0.0, 10.4, 0.55): sc.hit(t - 0.24, 1)
    # 0 to 5.42 Trumpet Cup: gold speaks from the star garage, two LEDs then four; the gate climbs to a quarter
    for t in hits(0.0, 5.3, 0.55):
        sc.strike(t, STAR, 1.5, 2, GOLD_, 1.0, decay=0.7, hold=0.2)
        sc.fill(t + 0.35, STAR, 1.5, 0, GOLD_, 0.8, travel=0.3, decay=0.8, hold=0.0); sc.fill(t + 0.35, STAR, 1.5, 3, GOLD_, 0.8, travel=0.3, decay=0.8, hold=0.0)
    sc.gate(4.3, 25, 4.0)
    # 5.42 to 10.5 the answer, upstairs on the roof wing; the gate to just over half and still
    sc.look(5.42, -6, -5)
    for t in hits(5.42, 10.4, 0.55):
        sc.strike(t, WING, 2.5, 2, GOLD_, 1.0, decay=0.7, hold=0.2)
        sc.fill(t + 0.35, WING, 2.5, 0, GOLD_, 0.8, travel=0.3, decay=0.8, hold=0.0); sc.fill(t + 0.35, WING, 2.5, 5, GOLD_, 0.8, travel=0.3, decay=0.8, hold=0.0)
    sc.gate(9.6, 55, 4.0)
    # 10.5 to 11.71 Held Breath: everything black and still
    sc.act(10.45, "FOLLOW"); sc.look(10.5, 0, 0); sc.hit(10.5, 1)         # wide, still eyes through the blackout
    sc.hit(11.7, 0)
    # 11.71 to 16.33 Hoofprints: a bright pair lands inner, middle, outer on the gallop, and back
    bt = [t for t in beats_of("william_tell") if 11.6 <= t < 16.25]
    seq = [0.5, 2.5, 4.5, 4.5, 2.5, 0.5]
    for k, t in enumerate(bt):
        sc.strike(t, BAYS, seq[k % 6], 2, AMBER_, 0.9, decay=0.45)
        if k % 3 == 0: sc.look(t, [-6, 0, 6, 6, 0, -6][(k + 1) % 6], 5)
    sc.bg(12.6, ALL, BLUE_, 0.18, 3.0)
    # 16.33 to 26.02 Twin Fans: the two ground arms open from the corner and the tips arrive together, bar after bar
    bt = [t for t in beats_of("william_tell") if 16.25 <= t < 25.9]
    for k, t in enumerate(bt[::4]):
        late = t > 21.0
        sc.fill(t, STAR, 0, 3, AMBER_, 0.9, travel=0.55, decay=0.9 if not late else 1.4, hold=0.0)
        sc.fill(t, BAYS, 0, 5, AMBER_, 0.9, travel=0.55, decay=0.9 if not late else 1.4, hold=0.0)
        if late: sc.strike(t, BAYS, 5, 2, GOLD_, 1.0, decay=1.2); sc.strike(t, STAR, 3, 2, GOLD_, 1.0, decay=1.2)
    sc.act(16.3, "MARBLE"); sc.gate(19.2, 35, 2.5)                        # a marble rolls across with every fan and lands with its tips
    for k, t in enumerate(bt[::4]):
        if t - 1.0 > 16.4: sc.hit(t - 1.0, 2 * 10 + (k & 1))
    # 26.02 to 35.18 Long Jet: gold climbs the star garage, the roof wing, round the corner and along the back wall
    sc.bg(26.0, BAYS, AMBER_, 0.30, 0.6); sc.act(26.0, "LASHES")          # the lashes grow with the music up to the opening
    sc.fill(27.3, STAR, 0, 3, GOLD_, 0.9, travel=1.2); sc.fill(30.0, WING, 5, 0, GOLD_, 0.9, travel=2.4); sc.fill(33.0, BACK, 0, 5, GOLD_, 0.9, travel=2.6)
    sc.gate(30.6, 70, 4.0); sc.gate(35.18, 100, 0.6); sc.hit(34.9, 1)
    # 35.18 Grand Opening: the gate at its crest, the five doors jump, six gold lights over them
    sc.doors(35.18, 1); sc.strike(35.18, BAYS, 2.5, 6, GOLD_, 1.0, decay=1.5, hold=0.85)
    sc.act(35.2, "CAR"); sc.car(38.0, False, 2.6)                         # the doors are open: the little car drives in
    # 38.2 to the end, Night Window: the roof drains, the gate comes down, one warm pair is left over the middle bay
    sc.out(38.2, WING, 1.6); sc.out(38.6, BACK, 1.6); sc.out(38.9, STAR, 1.4)
    sc.gate(40.9, 0, 2.5); sc.doors(39.95, 0)
    sc.out(40.2, BAYS, 1.2); sc.bg(40.2, ALL, BLUE_, 0.0, 1.5); sc.pool(41.2, BAYS, 2.5, 2.5, 2, GOLD_, 0.7, travel=0.8)
    sc.strike(43.0, BAYS, 2.5, 2, GOLD_, 1.0, decay=0.5); sc.out(43.4, ALL, 0.6)
    sc.act(40.5, "FOLLOW"); sc.look(40.6, 0, 5); sc.hit(42.6, 3)          # the eyes settle on the last light and grow sleepy

def score_jingle(sc, an):
    GOLD_, GREEN_, RED_, WHITE_ = 0, 1, 2, 3
    sc.cue(0, "SCENE", S["SCORE"])
    # 0 to 4.04 Pilot Light: one gold point wakes by the star gate, an evergreen line over the bays
    sc.strike(0.07, STAR, 0, 1, GOLD_, 0.9, decay=2.0, hold=0.6); sc.strike(2.04, STAR, 1, 1, GOLD_, 0.9, decay=2.0, hold=0.6)
    sc.bg(1.0, BAYS, GREEN_, 0.25, 2.0); sc.gate(2.2, 15, 1.0)
    sc.act(0, "CAR"); sc.car(3.4, True, 3.0)                              # the little car noses into the left screen
    # 4.04 to 12.04 Passing Car: the doors jump open, a gold pool rides outward over the bays with the verse
    sc.doors(4.04, 1); sc.out(4.0, STAR, 1.0)
    sc.pool(11.6, BAYS, 0, 5, 2, GOLD_, 0.9, travel=7.4); sc.pool(11.6, BACK, 0, 5, 2, GOLD_, 0.3, travel=7.4)
    sc.car(11.6, False, 7.0)                                            # and rides across to the right with the verse
    # 12.04 to 20.04 the way home: doors shut softly, the pool rides back, the gate to a third
    sc.out(12.2, BAYS, 0.3); sc.out(12.2, BACK, 0.3)                       # the outward lights make way for the ones riding home
    sc.doors(12.04, 0); sc.pool(19.4, BAYS, 5, 0, 2, GOLD_, 0.9, travel=7.2); sc.pool(19.4, BACK, 5, 0, 2, GOLD_, 0.3, travel=7.2)
    sc.gate(15.2, 35, 2.5); sc.car(19.2, True, 6.8)                     # home again
    sc.out(19.6, BACK, 0.4); sc.out(19.6, BAYS, 0.4); sc.act(19.5, "BELLS")
    # 20.04 to 36.04 Bell Tongues, twice: jin-gle bells on the left (roof wing), the answer on the right (roof back)
    for a in (20.04, 28.04):
        for k in range(3): sc.strike(a + 0.25 * k, WING, 2.5, 2, GOLD_, 1.0, decay=0.55 if k < 2 else 0.9); sc.bell(a + 0.25 * k, 0)
        for k in range(3): sc.strike(a + 1.0 + 0.25 * k, BACK, 2.5, 2, GOLD_, 1.0, decay=0.55 if k < 2 else 0.9); sc.bell(a + 1.0 + 0.25 * k, 1)
        for k in range(3): sc.strike(a + 4.0 + 0.25 * k, WING, 2.5, 2, RED_, 1.0, decay=0.55 if k < 2 else 0.9); sc.bell(a + 4.0 + 0.25 * k, 0)   # oh what fun
        for k in range(3): sc.strike(a + 5.0 + 0.25 * k, BACK, 2.5, 2, RED_, 1.0, decay=0.55 if k < 2 else 0.9); sc.bell(a + 5.0 + 0.25 * k, 1)
    sc.gate(23.04, 60, 1.0)                                                             # the long "way"
    sc.strike(23.04, WING, 2.5, 4, GOLD_, 1.0, decay=1.0); sc.strike(23.04, BACK, 2.5, 4, GOLD_, 1.0, decay=1.0); sc.bell(23.04, 2)
    sc.strike(27.04, WING, 2.5, 6, WHITE_, 0.9, decay=0.9); sc.strike(27.54, BACK, 2.5, 6, WHITE_, 0.9, decay=0.9)       # sleigh, hey
    for strip in (WING, BACK):                                                           # second time the last gold note spreads over the whole roof and hangs
        sc.fill(31.04 + 0.5, strip, 2.5, 0, GOLD_, 0.9, travel=0.5, decay=3.0, hold=0.0); sc.fill(31.04 + 0.5, strip, 2.5, 5, GOLD_, 0.9, travel=0.5, decay=3.0, hold=0.0)
    sc.gate(34.2, 15, 2.5)
    sc.strike(35.04, WING, 2.5, 6, WHITE_, 0.9, decay=1.0); sc.strike(35.04, BACK, 2.5, 6, WHITE_, 0.9, decay=1.0); sc.bell(35.04, 2); sc.bell(31.04, 2)
    # 36.04 to the end: the verse comes back, the car rolls home, the gate settles, everything fades with the music
    sc.act(36.0, "CAR"); sc.car(37.8, False, 1.6)                          # the car rolls into its bay
    sc.pool(37.4, BAYS, 0, 2.5, 2, GOLD_, 0.8, travel=1.3); sc.gate(37.6, 0, 1.0)
    sc.bg(37.5, ALL, GREEN_, 0.0, 2.3); sc.out(38.0, ALL, 1.9)

def score_lullaby(sc, an):
    HONEY_, INK_, SOFT_ = 0, 1, 2
    sc.cue(0, "SCENE", S["SCORE"]); sc.bg(0.0, ALL, INK_, 0.13, 1.0)
    sc.act(0, "MOON"); sc.hit(0.1, 5); sc.hit(1.7, 4)                     # the little car parked under the star; the star rocks
    sc.strike(0.1, STAR, 1, 1, HONEY_, 0.6, decay=3.0, hold=0.5)                          # Pilot Light
    # Cradle: a honey pool rocks across the bays with each line, a faint reflection on the back roof
    def rock(arrive, frm, to, travel, width=2.5, level=0.58):
        sc.pool(arrive, BAYS, frm, to, width, HONEY_, level, travel=travel); sc.pool(arrive, BACK, frm, to, width, HONEY_, 0.22, travel=travel)
    sc.out(1.7, STAR, 2.0)
    rock(5.0, 1, 4, 3.2); sc.out(5.1, BAYS, 0.6); sc.out(5.1, BACK, 0.6); rock(8.3, 4, 1, 3.0)
    sc.gate(6.0, 30, 4.0)
    # 8.36 to 10 After-ring: the pair stays where the note landed, everything still
    sc.hit(8.36, 3); sc.hit(10.0, 4)                                     # still for the after-ring, then rocking again
    sc.out(10.0, BAYS, 0.5); sc.out(10.0, BACK, 0.5); rock(14.2, 1, 4, 4.0); sc.out(14.3, BAYS, 0.6); sc.out(14.3, BACK, 0.6); rock(18.6, 4, 1, 4.0)
    sc.gate(15.0, 10, 4.0)
    sc.out(18.9, BAYS, 0.5); sc.out(18.9, BACK, 0.5); rock(22.8, 1, 4, 3.6, width=3.5, level=0.66); sc.out(22.9, BAYS, 0.7); sc.out(22.9, BACK, 0.7); rock(26.2, 4, 1, 3.0)
    sc.gate(23.2, 30, 4.0)
    # 28 to 36.14 the light comes home; the roof's reflection goes first; the gate eases down
    sc.out(28.0, BAYS, 0.5); sc.out(28.0, BACK, 2.5); sc.pool(35.6, BAYS, 1, 2.5, 2.5, HONEY_, 0.58, travel=7.2)
    sc.gate(33.0, 10, 4.0); sc.hit(26.28, 3); sc.hit(28.0, 4); sc.hit(28.5, 0); sc.hit(31.5, 0); sc.hit(34.5, 0)   # the blanket rises over the moon
    # 36.14 to the end, Night Window: the gate shuts, one warm window over the middle bay, a last glint, dark
    sc.gate(38.9, 0, 2.5); sc.bg(36.2, ALL, INK_, 0.0, 3.0); sc.hit(36.2, 3); sc.hit(37.2, 8)    # the star rests, the car is tucked in
    sc.strike(40.16, BAYS, 2.5, 2, SOFT_, 0.8, decay=0.7); sc.out(40.6, ALL, 1.3)

def spaced(ts, gap):
    out = []
    for t in sorted(ts):
        if not out or t - out[-1] >= gap: out.append(t)
    return out

SCORES = dict(william_tell=(score_william_tell, [(255, 170, 0), (20, 50, 220), (255, 110, 0)], 100),
              jingle=(score_jingle, [(255, 170, 0), (10, 150, 50), (255, 20, 10), (255, 235, 200)], 100),
              lullaby=(score_lullaby, [(255, 150, 40), (10, 20, 90), (255, 225, 180)], 100))

def plan_score(tr, an):
    fn, palette, bright = SCORES[tr["key"]]
    L = an["seconds"]; sc = Score(L); fn(sc, an)
    first_door = min([t for t, k, a in sc.cues if k == K["DOORS"]], default=99.0)
    gate_t = [t for t, k, a in sc.cues if k == K["GATE_POS"]]             # start from closed doors, whatever was open before:
    for t0 in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0, 1.2, 1.5):                  # at the first moment that keeps clear of the gate's moves
        if first_door >= t0 + DOOR_GAP + 0.1 and all(abs(t0 - g) >= APART + 0.1 for g in gate_t): sc.cue(t0, "DOORS", 0); break
    sc.cue(L - 0.2, "EYE_ACT", ACT["NONE"]); sc.cue(L + 0.5, "END")
    cues = sorted(sc.cues, key=lambda c: (round(c[0], 2), c[1] != K["SCENE"], c[1]))
    moves = sorted(sc.moves, key=lambda v: round(v[0], 2))
    return cues, moves, palette, bright

def check_score(tr, cues, moves, L):
    NLED = {0: 6, 1: 4, 2: 6, 3: 6}
    d = [(t, a) for t, k, a in cues if k == K["DOORS"]]; g = [(t, a & 31, a >> 5) for t, k, a in cues if k == K["GATE_POS"]]
    assert all(b[0] - a[0] >= DOOR_GAP - 1e-6 for a, b in zip(d, d[1:])), (tr["key"], "door gap", d)
    assert all(abs(a[0] - b[0]) >= APART + 0.05 - 1e-6 for a in d for b in g), (tr["key"], "a gate move starts with a door command", d, g)
    assert all(b[0] - a[0] >= 0.3 for a, b in zip(g, g[1:])), (tr["key"], "gate moves too close", g)
    assert g and g[-1][1] == 0 and g[-1][0] + GATE_MS[g[-1][2]] / 1000 <= L - 1.5, (tr["key"], "gate not shut in time", g[-1])
    assert d and d[-1][1] == 0 and d[-1][0] <= L - 3.0, (tr["key"], "doors not closed in time", d)
    npal = len(SCORES[tr["key"]][1])
    for t, kind, strip, frm, to, width, col, level, hold, dur, decay in moves:        # every field as the board will read it
        assert 0 <= int(round(t * 100)) <= 65535 and kind in MOVE.values(), (tr["key"], "move time or kind", t, kind)
        assert strip in (0, 1, 2, 3, 255) and 0 <= col < max(npal, 1) and 1 <= width <= 255, (tr["key"], "strip, colour or width", strip, col, width)
        assert 0 <= level <= 100 and 0 <= hold <= 100 and 0 <= dur <= 255 and 0 <= decay <= 255, (tr["key"], "level, hold or time", level, hold, dur, decay)
        if kind in (1, 2, 3):
            top = (min(NLED.values()) if strip == 255 else NLED[strip]) * 4 - 4
            assert 0 <= frm <= top and 0 <= to <= top, (tr["key"], "a light off its strip", strip, frm, to)
    # Nothing over a large area more than 3 times in any second. One gesture = everything that starts on one strip
    # within a tenth of a second; it is "large" when it lights 4 LEDs or more of that strip (strikes by their width,
    # fills and pools by the way they cover). Fast background changes, blackouts and white flashes count too.
    lit = {}
    for t, kind, strip, frm, to, width, col, level, hold, dur, decay in moves:
        if kind == 1: n = width / 4
        elif kind == 2: n = abs(to - frm) / 4 + 1
        elif kind == 3: n = width / 4
        else: continue
        key = (round((t + (dur * 0.04 if kind == 2 else 0)) * 10), strip); lit[key] = lit.get(key, 0) + n
    big = [k[0] / 10 for k, n in lit.items() if n >= 4]
    big += [t for t, kind, strip, frm, to, width, col, level, hold, dur, decay in moves if (kind == 0 and dur * 0.04 < 0.3) or kind == 5]
    big += [t for t, k, a in cues if k == K["FLASH"]]
    big.sort()
    assert all(big[i + 3] - big[i] >= 1.0 for i in range(len(big) - 3)), (tr["key"], "more than 3 large changes in a second", [round(x, 2) for x in big])
    assert all(0 <= v[0] < L + 1 for v in moves) and len(moves) < 3000
    return dict(door_moves=len(d), gate_moves=len(g), light_moves=len(moves), large_changes=len(big), cues=len(cues))

GATE_MS = [150, 300, 600, 1000, 1500, 2500, 4000, 6000]            # show_engine.h, GATE_MS
DOOR_GAP, GATE_GAP, APART = 3.5, 2.5, 0.4

def read_wav(path):
    with wave.open(str(path)) as w:
        sr = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(np.float32) / 32768
    return x, sr

def analyse(key):
    x, sr = read_wav(HERE / "wav" / f"{key}.wav")
    hop, nfft = sr // 50, 1024                              # 20 ms frames
    n = 1 + (len(x) - nfft) // hop
    idx = np.arange(nfft)[None, :] + hop * np.arange(n)[:, None]
    mag = np.abs(np.fft.rfft(x[idx] * np.hanning(nfft), axis=1))
    logm = np.log1p(40 * mag / (mag.max() + 1e-9) * 50)
    flux = np.maximum(0, np.diff(logm, axis=0)).sum(1); flux = np.r_[0, flux]
    k = 20                                                  # subtract the local median (0.4 s) so only fresh energy counts
    med = np.array([np.median(flux[max(0, i - k):i + k + 1]) for i in range(n)])
    o = np.maximum(0, flux - med); o /= (np.percentile(o[o > 0], 95) + 1e-9)
    tt = (np.arange(n) * hop + nfft / 2) / sr
    peaks = [i for i in range(3, n - 3) if o[i] == o[max(0, i - 6):i + 7].max() and o[i] > 0.22]
    onsets = [(float(tt[i]), float(o[i])) for i in peaks]
    step = sr // 20                                         # loudness every 50 ms
    m = len(x) // step
    rms = np.sqrt((x[:m * step].reshape(m, step) ** 2).mean(1)); db = 20 * np.log10(rms + 1e-7)
    top = np.percentile(db, 97)
    level = np.clip((db - (top - 15)) / 16, 0, 1) ** 1.6       # the clips are levelled, so the meter looks at the top 15 dB
    w = 30; pad = np.r_[np.full(w, db[0]), db, np.full(w, db[-1])]
    smooth = np.convolve(pad, np.ones(2 * w + 1) / (2 * w + 1), mode="valid")       # 3 s average
    l90 = np.percentile(smooth, 90)
    cls = np.where(smooth > l90 - 5, 2, np.where(smooth < l90 - 13, 0, 1))          # 0 quiet, 1 middle, 2 loud
    return dict(seconds=len(x) / sr, onsets=onsets, level=level, smooth=smooth, cls=cls)

def gate_cues(pattern, a, b, beats, strong):
    """the star gate through one segment: (time, position 0..20 in steps of 5 %, duration code)"""
    out = []
    def every(ts, gap, seq, code):
        last = -9.0; k = 0
        for t in ts:
            if t - last >= gap: out.append((t, seq[k % len(seq)], code)); k += 1; last = t
    def clock(period, seq_codes, first=a):
        t = first; k = 0
        while t < b - 0.4: out.append((t, *seq_codes[k % len(seq_codes)])); k += 1; t += period
    fit = lambda room: max(c for c, ms in enumerate(GATE_MS) if ms / 1000 <= max(0.3, room))
    if pattern == "shut": out.append((a, 0, 2))
    elif pattern == "open": out.append((a, 20, 1))
    elif pattern == "hold": pass
    elif pattern == "slow_open": out.append((a, 20, fit(min(b - a - 0.2, 6.0))))
    elif pattern == "slow_shut": out.append((a, 0, fit(min(b - a - 0.2, 6.0))))
    elif pattern == "nod": every(strong or beats, 0.6, [6, 0], 1)                   # a little way up and down again
    elif pattern == "bounce": every(beats, 0.4, [20, 11], 1)                         # wide open, half, on the beat
    elif pattern == "tremble": every(beats, 0.34, [20, 16], 0)
    elif pattern in ("steps", "steps_down"):                                         # four stops on the way, held in between
        seq = [5, 10, 15, 20] if pattern == "steps" else [15, 10, 5, 0]
        for k, p in enumerate(seq):
            t = a + k * (b - a) / 4
            near = min(beats, key=lambda x: abs(x - t)) if beats else t
            out.append((near if abs(near - t) < 0.3 else t, p, 1))
    elif pattern == "slowfast":                                                      # up slowly, down in a snap
        t = a
        while t < b - 1.0: out.append((t, 20, 5)); out.append((t + 3.1, 4, 1)); t += 3.9
    elif pattern == "wave": clock(1.5, [(20, 4), (8, 4)])                            # a slow roll
    elif pattern == "breathe": clock(4.2, [(12, 6), (3, 6)])
    elif pattern == "peek":                                                          # a crack open, held, shut again
        t = a
        while t < b - 1.6: out.append((t, 4, 1)); out.append((t + 1.2, 0, 1)); t += 2.6
    elif pattern == "kick":                                                          # up in a flash, down slowly
        last = -9.0
        for t in (strong or beats):
            if t - last >= 0.9: out.append((t, 20, 0)); out.append((t + 0.4, 6, 3)); last = t
    else: raise ValueError(pattern)
    return out

def eye_cues(act, a, b, bs, strong, flip, add):
    """the screens through one segment (include/eyes_show.h has each act's cues and how long before the visible
    contact they must be given), so the screens never stand still for long"""
    add(a + 0.02, "EYE_ACT", ACT[act])
    gap = lambda ts, g: spaced([t for t in ts if t > a + 0.3], g)
    if act == "CONDUCTOR":                              # the baton comes down on the strong beats, small beats between
        downs = gap(strong or bs, 0.9)
        for t in downs: add(t - 0.24, "EYE_HIT", 1)
        for t in gap(bs, 0.45):
            if all(abs(t - d) > 0.4 for d in downs): add(t - 0.16, "EYE_HIT", 3)
    elif act == "LASHES":                               # the lashes follow the loudness by themselves; a blink now and then
        for t in gap(strong or bs, 2.4): add(t, "EYE_HIT", 2)
    elif act == "COMB":                                 # a tine plucked on every beat
        for k, t in enumerate(gap(bs, 0.34)): add(t - 0.16, "EYE_HIT", (k * 2) % 5)
    elif act == "MARBLE":                               # the marble rolls across and lands on a strong beat, to and fro
        prev = a
        for k, t in enumerate(gap(strong or bs, 1.1)):
            travel = max(0.5, min(t - prev - 0.25, 2.5)); kk = max(1, int(travel / 0.1))
            add(t - kk * 0.1, "EYE_HIT", 2 * kk + ((k + flip) & 1)); prev = t
    elif act == "SNOW":                                 # a flake lands on each strong beat and stays
        add(a + 0.05, "EYE_HIT", 6)
        for t in gap(strong or bs, 1.0):
            if t - 0.9 > a + 0.1: add(t - 0.9, "EYE_HIT", 7)
    elif act == "BELLS":                                # the two bells take turns on the beat
        for k, t in enumerate(gap(bs, 0.45)): add(t - 0.12, "EYE_HIT", (k + flip) & 1)
    elif act == "CAR":                                  # the little car drives across during the segment
        travel = max(1.0, min(b - a - 0.6, 25.0)); kk = int(travel / 0.2)
        add(a + 0.1, "EYE_HIT", 2 * kk + (flip & 1))
    elif act == "MOON":
        add(a + 0.06, "EYE_HIT", 5); add(a + 0.1, "EYE_HIT", 4)
    elif act == "FOLLOW":                               # the eyes look from side to side with the strong beats
        for k, t in enumerate(gap(strong or bs, 0.9)): add(t, "EYE_LOOK", (((6 if (k + flip) & 1 else -6) + 8) << 4) | 8)

def plan(tr, an):
    L = an["seconds"]; calm = bool(tr.get("calm"))
    grid = json.load(open(HERE / "synth" / f"{tr['key']}.json")) if tr.get("grid") else None
    cls_at = lambda t: int(an["cls"][min(len(an["cls"]) - 1, max(0, int(t * 20)))])
    cues = []
    add = lambda t, kind, a=0: cues.append((max(0.0, float(t)), K[kind], int(a)))
    # ---- beats: from the written tune, or heard in the recording (never more than 3 a second)
    if grid:
        downs = set(round(t, 3) for t in grid["bars"])
        allb = [(t, 1.0 if round(t, 3) in downs else 0.5) for t in grid["beats"] if t < L - 0.3]
        beats = []
        for t, st in allb:
            if not beats or t - beats[-1][0] >= 0.34: beats.append((t, st))
        autos = []
    else:
        beats = []
        for t, st in sorted(an["onsets"], key=lambda e: -e[1]):
            if st > 0.3 and all(abs(t - x[0]) >= 0.34 for x in beats): beats.append((t, st))
        beats.sort()
        autos = [0.0]; t = 0.0
        while t < L - 9:
            cand = [(st + (0.6 if cls_at(x + 0.6) != cls_at(x - 0.6) else 0), x) for x, st in an["onsets"] if t + 4.5 <= x <= t + 8.0]
            t = max(cand)[1] if cand else t + 6.0
            if t < L - 5: autos.append(t)
    for t, st in beats: add(t, "BEAT")
    def when(w):
        if isinstance(w, (int, float)): return float(w)
        kind, n = w
        if kind == "bar": return grid["bars"][n]
        return autos[n] if n < len(autos) else None
    script = tr["script"](autos) if callable(tr["script"]) else tr["script"]
    segs = [dict(sg, t=when(sg["when"])) for sg in script]
    segs = [sg for sg in segs if sg["t"] is not None and sg["t"] < L - 4.5]
    assert segs and segs[0]["t"] == 0.0 and all(x["t"] < y["t"] for x, y in zip(segs, segs[1:])), (tr["key"], [sg["t"] for sg in segs])
    end_doors, end_gate = (L - 9.0, L - 6.0) if calm else (L - 3.9, L - 3.4)
    # ---- doors first: their times decide where the gate may not start a move
    doors = []; state = 0; last = -99.0
    def door(t, op):
        nonlocal state, last
        if op == state or t - last < DOOR_GAP + 0.1 or end_doors - t < DOOR_GAP + 0.2: return
        doors.append((t, op)); state = op; last = t
    for sg in segs:
        t = sg["t"] + 0.5
        if sg["doors"] == "open": door(t, 1)
        elif sg["doors"] == "close": door(t, 0)
        elif sg["doors"] == "wave" and state == 1 and end_doors - t > 2 * DOOR_GAP + 0.6: door(t, 0); door(t + DOOR_GAP + 0.2, 1)
    if state == 1: doors.append((end_doors, 0))
    for t, op in doors: add(t, "DOORS", op)
    # ---- lights, eyes, the gate, per segment
    npal = len(tr["palette"]); pal_i = 0; flashes = []; gate = []
    for i, sg in enumerate(segs):
        a = sg["t"]; b = segs[i + 1]["t"] if i + 1 < len(segs) else L - 1.7
        if sg["lights"]:
            add(a, "SCENE", S[LIGHTS[sg["lights"]]])
            add(a, "THEME", (pal_i % npal) | ((3 if calm else 0) << 4)); pal_i += 1
        acts = tr.get("acts")
        if acts and acts[i % len(acts)]:                    # the screens perform in this segment
            pass                                            # (their cues are added below, once the beats are known)
        elif sg["eyes"]:
            if acts: add(a + 0.02, "EYE_ACT", ACT["NONE"])
            add(a + 0.05, "EYES", EYE[sg["eyes"]])
        if sg["flash"] and not calm and a > 0.3: flashes.append((9.0, a))
        hits = sg["lights"] == "hits" or (sg["lights"] is None and i and segs[i - 1]["lights"] == "hits")
        gap = 1.6 if calm else (0.45 if hits else 0.85)
        lastc = a
        for t, st in beats:                         # colour steps: every beat (not too fast) in "hits", the strong ones elsewhere
            if a + 0.3 < t < min(b - 0.45, L - 2.1) and t - lastc >= gap and (hits or st >= (1.0 if grid else 0.75)):
                add(t, "THEME", (pal_i % npal) | ((2 if calm else 0) << 4)); pal_i += 1; lastc = t
        bs = [t for t, st in beats if a - 0.02 <= t < b - 0.1]
        strong = [t for t, st in beats if a - 0.02 <= t < b - 0.1 and st >= (1.0 if grid else 0.75)]
        gate += gate_cues(sg["gate"], a, b, bs, strong)
        if tr.get("acts") and tr["acts"][i % len(tr["acts"])]:
            eye_cues(tr["acts"][i % len(tr["acts"])], a, b, bs, strong, i, lambda t, kind, v=0: add(min(max(t, a), L - 0.4), kind, v))
    # the gate: not within 0.45 s of a door command, not two moves within 0.3 s, nothing after its last close
    kept = []; door_t = [t for t, _ in doors]
    for t, p, c in sorted(gate):
        if t >= end_gate - 0.3 or any(abs(t - d) < APART + 0.05 for d in door_t): continue
        if kept and t - kept[-1][0] < 0.3: continue
        if kept and kept[-1][1] == p: continue
        kept.append((t, p, c))
    kept.append((end_gate, 0, 6 if calm else 4))
    for t, p, c in kept: add(t, "GATE_POS", p | (c << 5))
    if not calm:
        for t, st in sorted(an["onsets"], key=lambda e: -e[1]):
            if cls_at(t) >= 1 and max(0.3, tr.get("flash_after", 0.0)) < t < L - 2.0: flashes.append((st, t))
        chosen = []
        for st, t in sorted(flashes, reverse=True):
            if all(abs(t - u) >= 3.0 for u in chosen) and len(chosen) < L / 4.0: chosen.append(t)
        for t in chosen: add(t, "FLASH", 18)
    # ---- the end: lights fade, eyes wink (or sleep), then the engine reports the end
    add(L - 1.6, "SCENE", S["SOLID"]); add(L - 1.6, "THEME", 15 | (7 << 4))          # palette entry 15 = black
    if tr.get("acts"): add(L - 3.02, "EYE_ACT", ACT["NONE"])
    add(L - 3.0, "EYES", EYE["SLEEPY" if calm else "WINK"])
    add(L + 0.5, "END")
    cues.sort(key=lambda c: (round(c[0], 2), c[1] != K["SCENE"], c[1]))
    sections = [(sg["t"], segs[i + 1]["t"] if i + 1 < len(segs) else L, f"{sg['lights'] or '(same)'} / gate {sg['gate']}") for i, sg in enumerate(segs)]
    return cues, sections, [(t, "DOORS", op) for t, op in doors] + [(t, "GATE_POS", p) for t, p, c in kept]

def check(tr, cues, L):
    """the rules, checked on the finished cue list"""
    d = [(t, a) for t, k, a in cues if k == K["DOORS"]]; g = [(t, a & 31, a >> 5) for t, k, a in cues if k == K["GATE_POS"]]
    assert not any(k == K["GATE"] for t, k, a in cues)
    assert all(b[0] - a[0] >= DOOR_GAP - 1e-6 for a, b in zip(d, d[1:])), (tr["key"], "door gap", d)
    assert all(b[0] - a[0] >= 0.3 - 1e-6 for a, b in zip(g, g[1:])), (tr["key"], "gate moves too close")
    assert all(abs(a[0] - b[0]) >= APART - 1e-6 for a in d for b in g), (tr["key"], "a gate move starts with a door command")
    assert all(0 <= p <= 20 for t, p, c in g) and g and g[-1][1] == 0, (tr["key"], "gate not shut at the end")
    assert (not d or d[-1][1] == 0) and all(a[1] != b[1] for a, b in zip(d, d[1:])), (tr["key"], "doors not closed at the end")
    assert (not d or d[-1][0] <= L - 3.0) and g[-1][0] + GATE_MS[g[-1][2]] / 1000 <= L - 1.5, (tr["key"], "closing too late")
    fl = sorted(t for t, k, a in cues if k == K["FLASH"])
    assert all(b - a >= 3.0 - 1e-6 for a, b in zip(fl, fl[1:])), (tr["key"], "flashes too close")
    bt = sorted(t for t, k, a in cues if k == K["BEAT"])
    assert all(b - a >= 0.33 for a, b in zip(bt, bt[1:])), (tr["key"], "beats faster than 3 a second")
    th = sorted(t for t, k, a in cues if k == K["THEME"])
    assert all(b - a >= 0.33 or abs(b - a) < 0.011 for a, b in zip(th, th[1:])), (tr["key"], "colour changes faster than 3 a second")
    assert cues[-1][1] == K["END"] and all(0 <= c[0] < 650 for c in cues) and len(cues) < 60000
    return dict(door_moves=len(d), gate_moves=len(g), flashes=len(fl), beats=len(bt), cues=len(cues))

def main():
    # every clip first: without one, the show tables would be written empty and the shipped ones lost
    missing = [tr["key"] for tr in TRACKS if not (tr.get("handmade") and not tr.get("script")) and not (HERE / "wav" / f"{tr['key']}.wav").exists()]
    if missing:
        sys.exit(f"missing clips in {HERE / 'wav'}: {', '.join(missing)}. Nothing was written. Make them first with make_clips.py "
                 "(the original recordings are not in this repository: see sources.json and sources_carols.json).")
    h = ["// Written by sounds-src/music/make_shows.py. Do not edit: change the track's character there and run it again.",
         "#pragma once", '#include "show_engine.h"', "", "namespace shows {", ""]
    table = []; report = {}
    for i, tr in enumerate(TRACKS):
        if tr.get("handmade") and not tr.get("script"):
            table.append("  {nullptr, 0, nullptr, 0, nullptr, 0, 80, nullptr, 0},   // %d %s: hand-made show (script `show`)" % (i, tr["title"])); continue
        if not (HERE / "wav" / f"{tr['key']}.wav").exists():
            print("MISSING clip for", tr["key"], ": no show written for it"); tr["missing"] = True
            table.append("  {nullptr, 0, nullptr, 0, nullptr, 0, 80, nullptr, 0},   // %d %s: clip missing" % (i, tr["title"])); continue
        an = analyse(tr["key"]); L = an["seconds"]
        light_moves = []
        if tr["key"] in SCORES:                         # a scored show: lights placed note by note
            cues, light_moves, palette, bright = plan_score(tr, an)
            tr = dict(tr, palette=palette, brightness=bright)
            report[tr["key"]] = dict(check_score(tr, cues, light_moves, L), seconds=round(L, 1), scored=True)
            sections, moves = [], [(t, "DOORS", a) for t, k, a in cues if k == K["DOORS"]]
        else:
            cues, sections, moves = plan(tr, an)
            report[tr["key"]] = dict(check(tr, cues, L), seconds=round(L, 1), sections=len(sections))
        pal = list(tr["palette"]) + [(0, 0, 0)] * (16 - len(tr["palette"]))
        lev = np.round(an["level"] * 255).astype(int)
        h.append(f"// {i}: {tr['title']} ({L:.1f} s)")
        h.append(f"static const Cue CUES_{i}[] = {{")
        row = []
        for t, k, a in cues:
            row.append("{%d, %d, %d}" % (int(round(t * 100)), k, a))
            if len(row) == 8: h.append("  " + ", ".join(row) + ","); row = []
        if row: h.append("  " + ", ".join(row) + ",")
        h.append("};")
        h.append(f"static const uint8_t LEVEL_{i}[] = {{")
        for j in range(0, len(lev), 30): h.append("  " + ", ".join(str(v) for v in lev[j:j + 30]) + ",")
        h.append("};")
        h.append(f"static const fx::Color PAL_{i}[] = {{" + ", ".join("fx::Color(%d, %d, %d)" % c for c in pal) + "};")
        if light_moves:
            h.append(f"static const Move MOVES_{i}[] = {{")
            for j in range(0, len(light_moves), 4):
                h.append("  " + ", ".join("{%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d}" % (int(round(v[0] * 100)), *v[1:]) for v in light_moves[j:j + 4]) + ",")
            h.append("};")
        h.append("")
        mv = f"MOVES_{i}, {len(light_moves)}" if light_moves else "nullptr, 0"
        table.append(f"  {{CUES_{i}, {len(cues)}, LEVEL_{i}, {len(lev)}, PAL_{i}, 16, {tr.get('brightness', 80)}, {mv}}},   // {i} {tr['title']}")
        json.dump(dict(key=tr["key"], title=tr["title"], index=i, seconds=L, cues=cues, sections=sections, moves=moves, light_moves=light_moves, palette=tr["palette"],
                       level=[round(float(v), 3) for v in an["level"]], smooth=[round(float(v), 1) for v in an["smooth"]],
                       cls=[int(v) for v in an["cls"]], onsets=an["onsets"]), open(HERE / "shows" / f"{tr['key']}.json", "w"))
    h += ["static const Show SHOWS[] = {"] + table + ["};", f"static const int N_SHOWS = {len(TRACKS)};", ""]
    # The songs themselves are in the songs area (sound_pack.h), found by key. A show is only played to the very file
    # it was made from: its length in bytes is noted here and compared before a show starts.
    def song_file(tr): return FW / (tr["file"] if tr.get("file") else f"sounds/t_{tr['key']}.mp3")
    h += ["// each track's key in the song pack, and the size and CRC-32 of the file its show was made from (0 = no file here)",
          "static const char *const TRACK_KEY[] = {" + ", ".join('"%s"' % tr["key"] for tr in TRACKS) + "};",
          "static const uint32_t TRACK_BYTES[] = {" + ", ".join(str(song_file(tr).stat().st_size if song_file(tr).exists() else 0) for tr in TRACKS) + "};",
          "static const uint32_t TRACK_CRC[] = {" + ", ".join("0x%08Xu" % (zlib.crc32(song_file(tr).read_bytes()) & 0xFFFFFFFF if song_file(tr).exists() else 0) for tr in TRACKS) + "};",
          "", "}  // namespace shows", ""]
    (FW / "include" / "show_data.h").write_text("\n".join(h))
    # ---- parker.yaml: the sound files, the track list and "play track n", written between marker lines
    files = ["      # (none: the songs are in the songs area, see sound_pack.h and make_pack.py)"]
    sel = ["  - platform: template", "    id: music_track", '    name: "Music: track"', '    icon: "mdi:music"',
           "    web_server: { sorting_group_id: sg_garage, sorting_weight: 28 }", "    optimistic: true", "    restore_value: true",
           f'    initial_option: "{TRACKS[0]["title"]}"', "    options:"] + [f'      - "{tr["title"]}"' for tr in TRACKS]
    scr = ["  - id: play_track", "    mode: restart", "    parameters: { n: int }", "    then:", "      - lambda: |-",
           "          // the song comes from the songs area, by its key (show_data.h, sound_pack.h)",
           "          if (n < 0 || n >= shows::N_SHOWS) return;",
           "          const audio::AudioFile *f = pack::file(shows::TRACK_KEY[n]);",
           '          if (f == nullptr) { ESP_LOGW("songs", "song %s is not in the song pack", shows::TRACK_KEY[n]); return; }',
           "          id(sounds).play_file(f, true, false);"]
    g = (FW / "parker.yaml").read_text()
    for mark, lines in (("files", files), ("select", sel), ("script", scr)):
        a = g.index(f"# >>> tracks: {mark}"); a = g.index("\n", a) + 1
        b = g.rindex("\n", 0, g.index(f"# <<< tracks: {mark}")) + 1
        g = g[:a] + "\n".join(lines) + "\n" + g[b:]
    (FW / "parker.yaml").write_text(g)
    json.dump(dict(tracks=[dict(index=i, key=t["key"], title=t["title"], exclude=bool(t.get("exclude")),
                                file=str(song_file(t).relative_to(FW)), bytes=song_file(t).stat().st_size if song_file(t).exists() else 0,
                                crc32=zlib.crc32(song_file(t).read_bytes()) & 0xFFFFFFFF if song_file(t).exists() else 0)
                           for i, t in enumerate(TRACKS)], report=report), open(HERE / "shows" / "index.json", "w"), indent=1)
    for k, r in report.items(): print(f"{k:14s} {r}")

if __name__ == "__main__":
    main()
