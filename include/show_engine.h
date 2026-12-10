// Music shows for the garage: a list of timed cues per track (show_data.h, written by sounds-src/music/make_shows.py
// from the music itself) played against the clock while the track runs.
// Light cues (scene, theme colour, flash, beat) and the loudness curve go straight to lights_fx.h. Cues that move
// something (doors, star gate, eyes) and the end of the show are handed back to parker.yaml, which presses the
// normal switches: the door settings and the door script are not touched from here.
#pragma once
#include <cstdint>
#include "lights_fx.h"

namespace shows {

enum Kind : uint8_t { K_SCENE = 0, K_THEME, K_FLASH, K_BEAT, K_DOORS, K_GATE, K_EYES, K_END, K_GATE_POS,
                      K_EYE_ACT, K_EYE_HIT, K_EYE_LOOK, K_THING, K_THING_OFF, K_STORY };
struct Cue { uint16_t t; uint8_t kind; uint8_t a; };          // t in 1/100 s from the start of the music
// K_SCENE: a = fx::Scene. K_THEME: low 4 bits = colour in the show's palette, high 4 bits = fade time in 0.2 s.
// K_FLASH: a = length in 1/100 s. K_DOORS, K_GATE: a = 1 open, 0 close. K_EYES: a = index in the select "Eyes".
// K_GATE_POS: the star gate goes to a position: low 5 bits = how far open in steps of 5 % (0 shut .. 20 fully open),
// high 3 bits = how long the move takes (GATE_MS).
// K_EYE_ACT: a = eyeshow::Act (0 = the normal eyes). K_EYE_HIT: a = the act's own cue. K_EYE_LOOK: where the pupils
// look, high 4 bits x, low 4 bits y, each 0 .. 15 for -8 .. 7.
// K_THING: a = a thing of the animals game (zoo.h) comes onto the screens, silently (a story names it itself).
// K_THING_OFF: a = 0 it leaves (its exit; the screens stay empty), a = 1 the screens go back to the show's eyes.
// K_STORY: a = 2 "One Wheel Short" (story_tell.h) takes the screens, the show keeps its own lights. Other values
// do nothing.
// A scored show also has MOVES: lights with their own time stamps (lights_fx.h, "scored shows").
struct Move {
  uint16_t t;                    // 1/100 s; for M_FILL and M_POOL this is when the light sets off
  uint8_t kind, strip;           // fx::MoveKind; strip 0 .. 3, or 255 = every strip
  int8_t from, to;               // quarter LEDs along the strip (0 = nearest the corner)
  uint8_t width;                 // quarter LEDs
  uint8_t col;                   // colour in the show's palette
  uint8_t level, hold;           // percent: how bright, and how much of that stays after the ring-out
  uint8_t dur, decay;            // in 40 ms: travel time (it arrives at t + dur), ring-out or fade time
};
struct Show {
  const Cue *cues; uint16_t n_cues;
  const uint8_t *level; uint16_t n_level;                     // loudness, one value per 50 ms, 0 .. 255
  const fx::Color *palette; uint8_t n_palette;
  uint8_t brightness;                                         // of the four strips during the show, percent
  const Move *moves; uint16_t n_moves;                        // scored shows only
};
static const int LEVEL_STEP_MS = 50;

// What a show (or Stop) wants from the doors and the star gate. parker.yaml's show player presses the switches from
// this: one request at a time, never while that motor's own script is still moving, never two commands within 0.4 s,
// and not at all if the door or gate is already where it should be. -1 = nothing asked.
struct Motors {
  int8_t want_doors = -1, want_gate = -1;
  uint32_t last_doors = 0, last_gate = 0, last_any = 0;      // when each motor last STARTED a move, whoever asked
  bool doors_moving = false, gate_moving = false, seen = false;
  int8_t doors_target = -1, gate_target = -1;                 // where each was last sent (open 1, shut 0)
  bool closing = false;                                       // a show's last "shut everything" is not finished yet
  bool session = false;                                       // a show owns the eyes (they are given back at its end)
};
inline Motors &motors() { static Motors m; return m; }
inline void close_all() { Motors &m = motors(); m.want_doors = 0; m.want_gate = 0; m.closing = true; }
// A show that is replaced or stopped must not leave an "open" waiting that would fire inside the next show.
inline void retire_opens() { Motors &m = motors(); if (m.want_doors == 1) m.want_doors = -1; if (m.want_gate == 1) m.want_gate = -1; }
// The show player calls this every 20 ms with whether each motion script is running and where it was last sent.
// A move that starts, from a show, a touch pad, the voice or the page, stamps the times the gaps are measured from.
// A script that is turned round while it runs (open, then shut before it has finished) never looks idle in between:
// that is caught by its target changing.
inline void motors_seen(uint32_t now, bool doors_run, bool gate_run, bool doors_open, bool gate_open) {
  Motors &m = motors();
  if (doors_run && (!m.doors_moving || m.doors_target != (int8_t) doors_open)) { m.last_doors = m.last_any = now; m.seen = true; }
  if (gate_run && (!m.gate_moving || m.gate_target != (int8_t) gate_open)) { m.last_gate = m.last_any = now; m.seen = true; }
  m.doors_moving = doors_run; m.gate_moving = gate_run;
  m.doors_target = doors_open; m.gate_target = gate_open;
  if (m.closing && m.want_doors < 0 && m.want_gate < 0 && !doors_run && !gate_run) m.closing = false;
}
static const uint32_t DOORS_GAP_MS = 3500, GATE_GAP_MS = 2500, APART_MS = 400;
inline bool doors_free(uint32_t now) {
  const Motors &m = motors();
  return !m.doors_moving && (!m.seen || (now - m.last_doors >= DOORS_GAP_MS && now - m.last_any >= APART_MS));
}
inline bool gate_free(uint32_t now) {
  const Motors &m = motors();
  return !m.gate_moving && (!m.seen || (now - m.last_gate >= GATE_GAP_MS && now - m.last_any >= APART_MS));
}

// ---- the star gate as a performer: hold it at some point, move it slowly, then fast, then slow ----
// During a show the gate is not only opened and shut: it is sent to any position between shut and open, over a
// chosen time. parker.yaml writes the position to the gate motor every 20 ms, between the motor's own shut and open
// settings. The normal gate script is not used for this and not changed; if someone presses the gate switch, the
// script takes over and the dance lets go.
static const uint16_t GATE_MS[8] = {150, 300, 600, 1000, 1500, 2500, 4000, 6000};
static const uint32_t GATE_FULL_MIN_MS = 400;                 // a full swing never takes less than this
struct GateDance {
  bool engaged = false;          // the show has the gate motor
  float pos = 0.0f;              // where it is now, 0 shut .. 1 open
  float from = 0.0f, to = 0.0f;
  uint32_t t0 = 0, dur = 0;
  int16_t pending = -1;          // a K_GATE_POS waiting for the 0.4 s after a door start to pass
  float shut = 0.0f, open = 0.0f;  // the motor's two end settings, read once when the dance takes the gate
  bool resting = false;          // shut and settled: the motor has been let go until the next move
};
inline GateDance &gate() { static GateDance g; return g; }
inline void gate_go(uint32_t now, uint8_t a) {
  GateDance &g = gate();
  const float to = ((a & 31) > 20 ? 20 : (a & 31)) / 20.0f;
  const float d = to > g.pos ? to - g.pos : g.pos - to;
  uint32_t dur = GATE_MS[a >> 5];
  const uint32_t least = (uint32_t) (d * GATE_FULL_MIN_MS);
  if (dur < least) dur = least;
  g.from = g.pos; g.to = to; g.t0 = now; g.dur = dur; g.engaged = true; g.resting = false;
}
// position now; call every tick while engaged. Long moves start and end gently, short ones go straight.
inline bool gate_arrived(uint32_t now) { const GateDance &g = gate(); return g.dur == 0 || now - g.t0 >= g.dur; }
// exactly shut: the last move was to 0 and has finished (not merely "nearly shut")
inline bool gate_is_shut(uint32_t now) { const GateDance &g = gate(); return g.to <= 0.0f && gate_arrived(now); }
inline void gate_drop() { GateDance &g = gate(); g.engaged = false; g.pending = -1; g.resting = false; }
inline float gate_now(uint32_t now) {
  GateDance &g = gate();
  if (g.dur == 0 || now - g.t0 >= g.dur) { g.pos = g.to; return g.pos; }
  float k = (now - g.t0) / (float) g.dur;
  if (g.dur >= 600) k = k * k * (3.0f - 2.0f * k);
  g.pos = g.from + (g.to - g.from) * k;
  return g.pos;
}

struct State { const Show *show = nullptr; uint32_t t0 = 0; uint16_t next = 0, next_move = 0; int scene_before = fx::S_ROUND; };
inline State &state() { static State s; return s; }
inline bool running() { return state().show != nullptr; }

inline void start(const Show *show, uint32_t now) {
  State &s = state();
  retire_opens(); gate().pending = -1;
  fx::Live &l = fx::live();
  if (!s.show) s.scene_before = l.scene;                      // the scene picked by hand comes back after the show
  s.show = show; s.t0 = now; s.next = 0; s.next_move = 0;
  fx::score_clear();
  l.music = true; l.blank = false; l.level = 0.0f; l.beats = 0; l.flash_ms = 0; l.scene = fx::S_BLACK;
  l.theme = l.theme_from = show->n_palette ? show->palette[0] : fx::Color(255, 120, 0); l.theme_ms = 0;
}
// The music's own clock says the show should have started at `t0` (ms): follow it when it has moved by more than a
// frame. Light moves already under way keep their own stamps, so nothing jumps.
inline void resync(uint32_t t0) {
  State &s = state();
  if (!s.show) return;
  const int32_t d = (int32_t) (t0 - s.t0);
  if (d > 12 || d < -12) s.t0 = t0;
}
inline void stop() {
  State &s = state();
  if (s.show) { fx::live().scene = s.scene_before; fx::live().blank = true; }
  s.show = nullptr; fx::music_off(); retire_opens(); gate().pending = -1;
}

// Call often (every 20 ms). Returns true with `out` filled when parker.yaml has to act (doors, gate, eyes, end);
// call again until it returns false.
inline bool poll(uint32_t now, Cue &out) {
  State &s = state();
  if (!s.show) return false;
  const Show &sh = *s.show;
  const uint32_t el = now - s.t0;
  fx::Live &l = fx::live();
  const uint32_t k = el / LEVEL_STEP_MS;
  const float target = k < sh.n_level ? sh.level[k] / 255.0f : 0.0f;
  l.level += (target - l.level) * 0.35f;
  while (s.next_move < sh.n_moves && (uint32_t) sh.moves[s.next_move].t * 10 <= el) {       // lights of a scored show
    const Move &m = sh.moves[s.next_move++];
    const fx::Color col = m.col < sh.n_palette ? sh.palette[m.col] : fx::Color(0, 0, 0);
    const uint32_t at = s.t0 + (uint32_t) m.t * 10;            // when it was meant to start: a late player does not make it late
    if (m.kind == fx::M_BG) fx::score_bg(at, m.strip, col, m.level / 100.0f, (uint32_t) m.dur * 40);
    else if (m.kind == fx::M_OUT) fx::score_out(at, m.strip, (uint32_t) m.decay * 40);
    else if (m.kind == fx::M_BLACK) { fx::score_clear(); }
    else {
      fx::Obj o; o.kind = m.kind; o.from = m.from / 4.0f; o.to = m.to / 4.0f; o.width = m.width / 4.0f; o.col = col;
      o.level = m.level / 100.0f; o.hold = m.hold / 100.0f; o.dur = (uint32_t) m.dur * 40; o.decay = (uint32_t) m.decay * 40;
      for (int k = 0; k < fx::N_STRIPS; k++) if (m.strip == 255 || m.strip == k) fx::score_add(at, k, o);
    }
  }
  while (s.next < sh.n_cues && (uint32_t) sh.cues[s.next].t * 10 <= el) {
    const Cue c = sh.cues[s.next++];
    switch (c.kind) {
      case K_SCENE: l.scene = c.a; l.scene_t0 = now; break;
      case K_THEME:
        if ((c.a & 15) < sh.n_palette) fx::set_theme(now, sh.palette[c.a & 15], (uint32_t) (c.a >> 4) * 200);
        break;
      case K_FLASH: fx::flash(now, (uint32_t) c.a * 10); break;
      case K_BEAT: fx::beat(now); break;
      case K_END: stop(); out = c; return true;
      default: out = c; return true;
    }
  }
  return false;
}

}  // namespace shows
