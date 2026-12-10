// Eyes as performers in the music shows (2026-12-05). The show engine picks an act and fires cues inside it;
// each of the two 128 x 64 screens calls eyeshow::draw() with its own side. White on black, chunky shapes
// (nothing thinner than 3 px), no text. The physical gap between the screens (about 12 mm, taken as 45 px) is part
// of the stage: things that cross it are hidden while they are inside it.
//
// Coordinates: x grows to the viewer's right, y grows down. "Global" x runs across both screens and the gap:
// left screen 0..127, gap 128..172, right screen 173..300.
//
// Timing: all motion is computed from the now_ms the caller passes in (never from its own clock), so the PC harness
// and the board agree. LAND_MS is the time from hit() to the visible contact
// (clapper on rim, marble at the wall, tine at full bend, baton at the bottom, flake on the sill ...). Every contact
// pose is held at least 100 ms (more than one 80 ms frame). land_ms(act, arg) returns it in code.
//
// ---- the acts: what hit(arg) means, LAND_MS, typical durations ----
//
// FOLLOW     the normal two eyes; the pupils (the whole eye shape, as in eyes.h) go where look() says.
//            No idle motion, no automatic blinking: holding still is the point.
//            hit(0) lids normal (300 ms)            LAND 300
//            hit(1) wide awake, held (200 ms)       LAND 200
//            hit(2) lids lowered to half (300 ms)   LAND 300
//            hit(3) sleepy, nearly shut (300 ms)    LAND 300
//            hit(4) one blink, shut for 160 ms      LAND 0 (shut on the hit)
//            hit(5) close and stay shut (400 ms)    LAND 400
// CONDUCTOR  a mitten with a baton on the left screen; the right eye watches the baton tip.
//            hit(0) up: rise to the top through the pick-up, 500 ms, then held up    LAND 500 (top)
//            hit(1) down: strike to the bottom in 240 ms, held 160 ms, then a soft
//                   rebound to a low hold (30 %) over 400 ms                          LAND 240 (bottom)
//            hit(2) rest: freeze exactly where it is (nothing moves until next hit)   LAND 0
//            hit(3) beat: a dip of 30 % in 160 ms, held 100 ms, back up over 300 ms   LAND 160 (bottom of dip)
//            hit(4) middle: ease to the middle over 400 ms                            LAND 400
//            The baton starts at 40 % height, still.
// MARBLE     a white disc on the floor of the screens; both eyes watch it. It starts resting at the far left.
//            hit(2*k + d): roll to the other side's far wall; d = 0 left to right, d = 1 right to left;
//            k = travel time in 100 ms steps (k = 0: 1200 ms). Accelerates for the first 30 %, then rolls at
//            constant speed and lands against the far wall (squashed for 160 ms, then rests there); the
//            receiving eye squints for 400 ms on the landing.                         LAND = travel time
// SNOW       an eye on each screen above a thick sill (the lower lid). Flakes fall one per cue and stay on the sill.
//            hit(0..5) drop flake in slot arg: slots 0, 1, 2 = left screen (left, middle, right), 3, 4, 5 = right
//            hit(7) drop the next flake in a fixed order (L mid, R mid, L left, R right, L right, R left)
//            a fall takes 900 ms                                                       LAND 900 (on the sill)
//            hit(6) clear all snow at once                                             LAND 0
//            The eyes watch the newest falling flake, otherwise look(). Nothing moves on a rest.
// COMB       five thick music-box tines hanging from a bar across both screens (3 on the left, 2 on the right;
//            tine 0 is the longest, at the far left).
//            hit(0..4) pluck tine arg: bends over 160 ms, held 100 ms, springs back ringing for ~1.2 s   LAND 160
//            hit(8..12) bend tine arg - 8 and hold it bent (through a ringing gap)                    LAND 160
//            hit(16) let every held tine spring back                                                   LAND 0
// MOON       a crescent on the left screen, a star on the right; quilted black blankets rise from below.
//            hit(0) left blanket up one step (4 steps: low, half, sliver, covered), 1500 ms             LAND 1500
//            hit(1) right blanket covers the star, 1200 ms; the star vanishes exactly at the end       LAND 1200
//            hit(2) the star rocks once to the other side (8 px, rising a little), 1000 ms             LAND 1000
//            hit(3) the star comes to rest in the middle, 600 ms (also stops hit(4))                  LAND 600
//            hit(4) the star rocks on its own, one swing every 1200 ms, until hit(3)                   LAND 1200
//            hit(5) the little coupe parked on the right screen, the star (smaller) above its roof        LAND 0
//            hit(6) coupe away                                                                         LAND 0
//            hit(8) right blanket up to the coupe's windows (tucking the car in), 1500 ms              LAND 1500
// LASHES     the two eyes, three thick lashes on each outer upper corner; their length follows set_level()
//            (quick to grow, slow to shrink).
//            hit(1) freeze: lashes grow to full length in 160 ms and stay there                       LAND 160
//            hit(0) unfreeze: lashes follow the music again (they shrink slowly)                      LAND 0
//            hit(2) one blink, 160 ms                                                                 LAND 0
// BELLS      the same bell on both screens (stored stamp), each with a code-drawn clapper.
//            hit(0) left bell strikes, hit(1) right bell strikes, hit(2) both strike together.
//            The clapper swings 120 ms, touches the rim (held 100 ms, the bell jolts 2 px, three sound
//            marks show for 300 ms), swings back and hangs still after ~1.2 s. Each strike of a bell uses
//            the other wall than its last one, starting with the outer wall.         LAND 120
// CAR        the little coupe (stored stamp). It starts off-screen beyond the left screen's outer edge.
//            hit(2*k + d): drive and park; d = 0 park in the middle of the right screen, d = 1 park in the
//            middle of the left screen; k = drive time in 200 ms steps (k = 0: 2400 ms). Smooth start and
//            stop; hidden while it is inside the gap; faces the way it drives; bobs 1 px while driving.
//                                                                                      LAND = drive time (parked)
//            hit(250) put it parked on the left screen at once, hit(251) on the right  LAND 0
// NONE       draws a plain open eye (the caller normally draws eyes.h instead while active() is false).
#pragma once
#include <cmath>
#include <cstdint>
#include "eyes.h"
#include "eyes_art.h"

// Helpers are kept out of line on purpose: the firmware is built with -Os but flash is nearly full,
// and letting the compiler copy them into every caller costs more than the call.
#define EYESHOW_KEEP __attribute__((noinline))

namespace eyeshow {

using esphome::display::Display;
using esphome::display::COLOR_ON;
using esphome::display::COLOR_OFF;

enum Act : uint8_t { NONE = 0, FOLLOW, CONDUCTOR, MARBLE, SNOW, COMB, MOON, LASHES, BELLS, CAR, N_ACTS };

static const int SW = 128, SH = 64, GAP = 45;    // screen size; the gap between the screens in pixels
static const int RIGHT0 = SW + GAP;               // global x of the right screen's column 0
static const float PI_F = 3.14159265f;

// ---------------------------------------------------------------- small helpers
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline int ri(float v) { return (int) (v + 1024.5f) - 1024; }   // round to nearest (valid for v > -1024)
inline int32_t since(uint32_t now, uint32_t t0) { return (int32_t) (now - t0); }

enum Ease : uint8_t { E_SMOOTH = 0, E_IN, E_OUT, E_LINEAR, E_ROLL };
EYESHOW_KEEP inline float ease(uint8_t e, float u) {
  u = clampf(u, 0, 1);
  switch (e) {
    case E_IN: return u * u;
    case E_OUT: return 1 - (1 - u) * (1 - u);
    case E_LINEAR: return u;
    case E_ROLL: {                                   // speed up over the first 30 %, then constant speed
      const float a = 0.3f, k = 1 - a / 2;
      return u < a ? (u * u / (2 * a)) / k : (u - a / 2) / k;
    }
    default: return u * u * (3 - 2 * u);
  }
}

// a value travelling from a to b between t0 and t0 + dur
struct Move {
  uint32_t t0;
  uint16_t dur;
  uint8_t e;
  float a, b;
  EYESHOW_KEEP float at(uint32_t now) const {
    const int32_t t = since(now, t0);
    if (t <= 0) return a;
    if (t >= dur) return b;
    return a + (b - a) * ease(e, (float) t / dur);
  }
  bool moving(uint32_t now) const { return since(now, t0) < (int32_t) dur; }
  uint32_t end() const { return t0 + dur; }
  void go(uint32_t now, float to, uint16_t d, uint8_t ee) { a = at(now); b = to; t0 = now; dur = d; e = ee; }
  void set(float v, uint32_t now) { a = b = v; t0 = now; dur = 0; e = E_SMOOTH; }
};

// ---------------------------------------------------------------- the one state
struct State {
  uint8_t act;
  uint32_t t0;                 // act start
  int8_t lx, ly;               // look target -8..8
  float level, lvl;            // music level: raw, smoothed (LASHES)
  uint32_t lvl_ms;
  float px[2], py[2];          // smoothed eye offsets per screen (0 = left screen)
  uint32_t p_ms[2];
  bool p_init[2];
  Move a, b, c;                // per-act motions
  uint8_t flags, count;
  uint32_t ts[6];              // per-slot times: snow falls, tine plucks, bell strikes, blinks
  uint8_t mode[6];             // per-slot modes
  int8_t side[2];
};
inline State &st() {
  static State s;
  return s;
}

// ---------------------------------------------------------------- shapes
// thick straight bar with round ends
EYESHOW_KEEP inline void bar(Display &it, float x0, float y0, float x1, float y1, float w, esphome::Color col = COLOR_ON) {
  const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  const int r = ri(w / 2 - 0.5f);
  if (len > 0.5f) {
    const float nx = -dy / len * w / 2, ny = dx / len * w / 2;
    it.filled_triangle(ri(x0 + nx), ri(y0 + ny), ri(x0 - nx), ri(y0 - ny), ri(x1 + nx), ri(y1 + ny), col);
    it.filled_triangle(ri(x0 - nx), ri(y0 - ny), ri(x1 - nx), ri(y1 - ny), ri(x1 + nx), ri(y1 + ny), col);
  }
  it.filled_circle(ri(x0), ri(y0), r, col);
  it.filled_circle(ri(x1), ri(y1), r, col);
}

// five-pointed star, outer radius r: a pointed triangle per arm around a round middle
inline void star(Display &it, float cx, float cy, float r) {
  static const int8_t P[5][2] = {{0, -100}, {95, -31}, {59, 81}, {-59, 81}, {-95, -31}};
  const float k = r / 100, q = r * 0.4f / 100;
  for (int i = 0; i < 5; i++) {
    const float px = P[i][0], py = P[i][1];
    it.filled_triangle(ri(cx + k * px), ri(cy + k * py), ri(cx - q * py), ri(cy + q * px), ri(cx + q * py), ri(cy - q * px));
  }
  it.filled_circle(ri(cx), ri(cy), ri(r * 0.42f));
}

// snow flake about 19 px across: three thick bars through the centre (six arms) and a round middle.
// grow = 1 gives the black halo drawn under it so it reads in front of the eye.
inline void flake(Display &it, int cx, int cy, int grow, esphome::Color col) {
  const float r = 8 + grow, w = 4 + 2 * grow;
  for (int k = 0; k < 3; k++) {
    const float a = (90 + 60 * k) * PI_F / 180, dx = r * cosf(a), dy = r * sinf(a);
    bar(it, cx - dx, cy - dy, cx + dx, cy + dy, w, col);
  }
  it.filled_circle(cx, cy, 3 + grow, col);
}

// "sound" marks: n short thick strokes fanning out from (x, y) toward side s (+1 right, -1 left),
// at angles a0..a1 degrees above the horizontal
inline void marks(Display &it, float x, float y, float s, float a0, float a1, int n) {
  for (int i = 0; i < n; i++) {
    const float a = (a0 + (a1 - a0) * i / (n > 1 ? n - 1 : 1)) * PI_F / 180;
    const float ux = s * cosf(a), uy = -sinf(a);
    bar(it, x + ux * 7, y + uy * 7, x + ux * 15, y + uy * 15, 4);
  }
}

// one 64 x 64 one-bit stamp, top-left at (x, y), mirrored left-right if asked; clipped to the screen
EYESHOW_KEEP inline void stamp(Display &it, const uint8_t *bits, int x, int y, bool mirror) {
  if (x <= -64 || x >= SW) return;
  for (int r = 0; r < 64; r++) {
    const int yy = y + r;
    if (yy < 0 || yy >= SH) continue;
    for (int b = 0; b < 8; b++) {
      const uint8_t v = bits[r * 8 + b];
      if (!v) continue;
      for (int k = 0; k < 8; k++) {
        if (!(v & (0x80 >> k))) continue;
        const int c = b * 8 + k, xx = x + (mirror ? 63 - c : c);
        if (xx >= 0 && xx < SW) it.draw_pixel_at(xx, yy, COLOR_ON);
      }
    }
  }
}

// eye shape (a pill as in eyes.h) at (cx, cy), w x h. open: 1 = normal, above 1 = taller (wide awake),
// below 1 = the upper lid comes down (flat lid edge), near 0 = shut (a short bar low in the eye)
EYESHOW_KEEP inline void eye(Display &it, int cx, int cy, int w, int h, float open) {
  if (open < 0.12f) {
    eyes::pill(it, cx, cy + h / 2 - 4, w, 5);
    return;
  }
  if (open > 1) {
    eyes::pill(it, cx, cy, w, ri(h * open));
    return;
  }
  eyes::pill(it, cx, cy, w, h);
  const int cover = ri(h * (1 - open));
  if (cover > 0) it.filled_rectangle(cx - w / 2 - 1, cy - h / 2 - 1, w + 2, cover + 1, COLOR_OFF);
}

// the eye offset on screen s eases toward (tx, ty): most of the way within one 80 ms frame
EYESHOW_KEEP inline void pupil(int s, float tx, float ty, uint32_t now, int &ox, int &oy) {
  State &S = st();
  if (!S.p_init[s]) {
    S.px[s] = tx;
    S.py[s] = ty;
    S.p_init[s] = true;
  } else {
    const int32_t dt = since(now, S.p_ms[s]);
    if (dt > 0) {
      const float k = clampf(dt / 100.0f, 0, 1);
      S.px[s] += (tx - S.px[s]) * k;
      S.py[s] += (ty - S.py[s]) * k;
    }
  }
  S.p_ms[s] = now;
  ox = ri(S.px[s]);
  oy = ri(S.py[s]);
}

inline int local_x(float gx, bool left) { return ri(left ? gx : gx - RIGHT0); }

// ---------------------------------------------------------------- per-act geometry and timing
static const int MARBLE_R = 10, MARBLE_Y = 52;
static const float MARBLE_L = 10, MARBLE_RT = RIGHT0 + 117;          // resting centres against the far walls
static const int SNOW_FALL = 900, SNOW_REST_Y = 40;
static const int SNOW_X[3] = {26, 64, 102};
static const uint8_t SNOW_ORDER[6] = {1, 4, 0, 5, 2, 3};
static const int TINE_X[5] = {24, 64, 104, RIGHT0 + 26, RIGHT0 + 66};
static const int TINE_LEN[5] = {54, 48, 42, 36, 30};
static const int TINE_TOP = 7, TINE_W = 10;
static const float TINE_BEND = 16;
static const int TINE_PUSH = 160, TINE_HOLD = 100;
static const float MOON_STEPS[5] = {72, 52, 40, 22, -14};          // left blanket top per step
static const int BELL_X = 32, BELL_Y = 3, BELL_SWING = 120, BELL_HOLD = 100;
static const float BELL_PIVOT_X = 63.5f, BELL_PIVOT_Y = 27, BELL_ROD = 15, BELL_BALL = 5, BELL_CONTACT = 0.68f;
static const float CAR_OFF = -70, CAR_PARK_L = 32, CAR_PARK_R = RIGHT0 + 32;
static const int CAR_Y = 12;

inline uint16_t marble_ms(uint8_t arg) { return (arg >> 1) ? (uint16_t) ((arg >> 1) * 100) : 1200; }
inline uint16_t car_ms(uint8_t arg) { return (arg >> 1) ? (uint16_t) ((arg >> 1) * 200) : 2400; }

// time from hit(arg) to the visible contact, per act (see the table at the top)
inline uint16_t land_ms(uint8_t act, uint8_t arg) {
  // per act: LAND_MS in 20 ms units for hit(0) .. hit(8)
  static const uint8_t T[N_ACTS][9] = {
      {0}, {15, 10, 15, 15, 0, 20, 15, 15, 15}, {25, 12, 0, 8, 20}, {0}, {45, 45, 45, 45, 45, 45, 0, 45},
      {8, 8, 8, 8, 8, 0, 0, 0, 8}, {75, 60, 50, 30, 60, 0, 0, 0, 75}, {0, 8}, {6, 6, 6}, {0}};
  if (act == MARBLE) return marble_ms(arg);
  if (act == CAR) return arg >= 250 ? 0 : car_ms(arg);
  if (act == COMB) return arg == 16 ? 0 : TINE_PUSH;
  return act < N_ACTS && arg < 9 ? T[act][arg] * 20 : 0;
}

// a damped swing: amplitude amp at t = 0, half period hp ms, decay ms, still after 1200 ms
EYESHOW_KEEP inline float ring(float amp, float t, float hp, float decay) {
  return t > 1200 ? 0.0f : amp * cosf(PI_F * t / hp) * expf(-t / decay);
}

// two-phase motion: a until b starts (flag bit 7 set), then b. CONDUCTOR baton height (0 bottom, 1 top).
inline float two_phase(uint32_t now) {
  const State &S = st();
  return ((S.flags & 0x80) && since(now, S.b.t0) >= 0) ? S.b.at(now) : S.a.at(now);
}

// COMB: sideways bend of tine k at its tip
inline float tine_dx(int k, uint32_t now) {
  const State &S = st();
  const float t = (float) since(now, S.ts[k]);
  switch (S.mode[k]) {
    case 1:                                                            // pluck
      if (t < TINE_PUSH) return TINE_BEND * ease(E_IN, t / TINE_PUSH);
      if (t < TINE_PUSH + TINE_HOLD) return TINE_BEND;
      return ring(TINE_BEND, t - TINE_PUSH - TINE_HOLD, 160, 300);
    case 2: return TINE_BEND * ease(E_IN, t / TINE_PUSH);              // bend and hold
    case 3: return ring(TINE_BEND, t, 160, 300);                        // let go
    default: return 0;
  }
}

// BELLS: clapper angle of bell b (radians, + = toward the viewer's right)
inline float clapper(int b, uint32_t now) {
  const State &S = st();
  if (!(S.flags & (1 << b))) return 0;
  const float t = (float) since(now, S.ts[b]), c = BELL_CONTACT * S.side[b];
  if (t < BELL_SWING) return c * ease(E_IN, t / BELL_SWING);
  if (t < BELL_SWING + BELL_HOLD) return c;
  const float u = t - BELL_SWING - BELL_HOLD;
  return ring(c, u, 260, 260);
}

// ---------------------------------------------------------------- interface
inline void set_act(uint8_t act, uint32_t now_ms) {
  State &S = st();
  const int8_t lx = S.lx, ly = S.ly;
  const float level = S.level;
  S = State();
  S.lx = lx;
  S.ly = ly;
  S.level = S.lvl = level;
  S.lvl_ms = now_ms;
  S.act = act < N_ACTS ? act : (uint8_t) NONE;
  S.t0 = now_ms;
  S.a.set(0, now_ms);
  S.b.set(0, now_ms);
  S.c.set(0, now_ms);
  switch (S.act) {
    case FOLLOW: S.a.set(1, now_ms); break;
    case CONDUCTOR: S.a.set(0.4f, now_ms); break;
    case MARBLE: S.a.set(MARBLE_L, now_ms); S.ts[0] = now_ms; break;
    case MOON: S.a.set(MOON_STEPS[0], now_ms); S.b.set(72, now_ms); break;
    case BELLS: S.side[0] = 1; S.side[1] = -1; break;                // so the first strikes go to the outer walls
    case CAR: S.a.set(CAR_OFF, now_ms); break;
    default: break;
  }
}

inline void hit(uint8_t arg, uint32_t now_ms) {
  State &S = st();
  const uint32_t now = now_ms;
  switch (S.act) {
    case FOLLOW:
      if (arg == 4) { S.ts[0] = now; S.flags |= 1; break; }
      if (arg < 6) {
        static const uint8_t OPEN[6] = {100, 118, 55, 25, 0, 0};       // percent
        S.a.go(now, OPEN[arg] / 100.0f, land_ms(FOLLOW, arg), E_SMOOTH);
      }
      break;
    case CONDUCTOR:
    {
      // per hit: first move (target %, ms, ease), then a second move starting at b_at ms (0 = none)
      static const uint8_t M[5][7] = {
          {100, 50, E_SMOOTH, 0, 0, 0, 0},      // up through the pick-up
          {0, 24, E_IN, 40, 30, 40, E_OUT},     // down: bottom at 240, held, rebound from 400
          {0, 0, 0, 0, 0, 0, 0},                // rest: freeze
          {0, 16, E_IN, 26, 0, 30, E_SMOOTH},   // beat: dip 0.3 down, held, back up from 260
          {50, 40, E_SMOOTH, 0, 0, 0, 0}};      // middle
      if (arg > 4) break;
      const uint8_t *m = M[arg];
      const float cur = two_phase(now);
      S.flags = 0;
      float to = m[0] / 100.0f;
      if (arg == 2) to = cur;
      if (arg == 3) to = cur > 0.3f ? cur - 0.3f : 0;
      S.a.set(cur, now);
      S.a.go(now, to, m[1] * 10, m[2]);
      if (m[3]) {
        S.b.set(to, now + m[3] * 10);
        S.b.go(now + m[3] * 10, arg == 3 ? cur : m[4] / 100.0f, m[5] * 10, m[6]);
        S.flags = 0x80;
      }
      break;
    }
    case MARBLE: {
      const float to = (arg & 1) ? MARBLE_L : MARBLE_RT;
      S.a.go(now, to, marble_ms(arg), E_ROLL);
      S.ts[0] = S.a.end();                                             // landing time
      break;
    }
    case SNOW:
      if (arg == 6) { S.flags = 0; break; }
      if (arg == 7) { arg = SNOW_ORDER[S.count % 6]; S.count++; }
      if (arg < 6) { S.ts[arg] = now; S.flags |= 1 << arg; }
      break;
    case COMB:
      if (arg < 5) { S.mode[arg] = 1; S.ts[arg] = now; }
      else if (arg >= 8 && arg < 13) { S.mode[arg - 8] = 2; S.ts[arg - 8] = now; }
      else if (arg == 16) {
        for (int k = 0; k < 5; k++)
          if (S.mode[k] == 2) { S.mode[k] = 3; S.ts[k] = now; }
      }
      break;
    case MOON: {
      const bool car = S.flags & 1;
      if (arg == 0 && S.count < 4) { S.count++; S.a.go(now, MOON_STEPS[S.count], 1500, E_SMOOTH); }
      if (arg == 1) S.b.go(now, car ? -3.0f : 7.0f, 1200, E_SMOOTH);
      if (arg == 2) { S.side[0] = S.side[0] > 0 ? -1 : 1; S.c.go(now, 8.0f * S.side[0], 1000, E_SMOOTH); }
      if (arg == 3) { S.flags &= ~2; S.c.go(now, 0, 600, E_SMOOTH); }
      if (arg == 4) { S.flags |= 2; S.side[0] = S.side[0] > 0 ? -1 : 1; S.c.go(now, 8.0f * S.side[0], 1200, E_SMOOTH); }
      if (arg == 5) S.flags |= 1;
      if (arg == 6) S.flags &= ~1;
      if (arg == 8) S.b.go(now, 38, 1500, E_SMOOTH);
      break;
    }
    case LASHES:
      if (arg == 1) { S.a.set(S.lvl, now); S.a.go(now, 1, 160, E_OUT); S.flags |= 1; }
      if (arg == 0 && (S.flags & 1)) { S.lvl = S.a.at(now); S.lvl_ms = now; S.flags &= ~1; }
      if (arg == 2) { S.ts[0] = now; S.flags |= 2; }
      break;
    case BELLS:
      for (int b = 0; b < 2; b++) {
        if (arg != 2 && arg != b) continue;
        S.side[b] = -S.side[b];
        S.ts[b] = now;
        S.flags |= 1 << b;
      }
      break;
    case CAR: {
      if (arg == 250 || arg == 251) { S.a.set(arg == 250 ? CAR_PARK_L : CAR_PARK_R, now); break; }
      const float to = (arg & 1) ? CAR_PARK_L : CAR_PARK_R, from = S.a.at(now);
      if (to != from) S.flags = to < from ? (S.flags | 1) : (S.flags & ~1);   // bit 0: facing left
      S.a.go(now, to, car_ms(arg), E_SMOOTH);
      break;
    }
    default: break;
  }
}

inline void look(int8_t x, int8_t y) {
  st().lx = x < -8 ? -8 : (x > 8 ? 8 : x);
  st().ly = y < -8 ? -8 : (y > 8 ? 8 : y);
}

inline void set_level(float level) { st().level = clampf(level, 0, 1); }

inline bool active() { return st().act != NONE; }

// ---------------------------------------------------------------- drawing, one function per act
inline void draw_follow(Display &it, bool left, uint32_t now) {
  State &S = st();
  float open = S.a.at(now);
  if ((S.flags & 1) && since(now, S.ts[0]) < 160) open = 0;
  const int h = open > 1 ? ri(44 * open) : 44, my = (64 - h) / 2 - 1;
  int ox, oy;
  pupil(left ? 0 : 1, S.lx * 3.0f, clampf(S.ly * 1.5f, (float) -my, (float) my), now, ox, oy);
  eye(it, 64 + ox, 32 + oy, 40, 44, open);
}

inline void conductor_geom(float p, float &hx, float &hy, float &tx, float &ty) {
  hx = 32;
  hy = 46 - 10 * p;
  const float th = (14 - 54 * p) * PI_F / 180, len = 48;
  tx = hx + len * cosf(th);
  ty = hy + len * sinf(th);
}

inline void draw_conductor(Display &it, bool left, uint32_t now) {
  const float p = two_phase(now);
  float hx, hy, tx, ty;
  conductor_geom(p, hx, hy, tx, ty);
  if (left) {
    bar(it, hx - 8, hy + 10, -2, 70, 20);                              // arm from the lower-left corner
    it.filled_circle(ri(hx), ri(hy), 17, COLOR_OFF);                   // cuff line between arm and mitten
    it.filled_circle(ri(hx), ri(hy), 14);                              // mitten
    bar(it, hx, hy, tx, ty, 5);                                        // baton, out of the fist
    it.filled_circle(ri(tx), ri(ty), 5);                               // its tip
    it.filled_circle(ri(hx + 4), ri(hy - 13), 8, COLOR_OFF);           // thumb over the baton
    it.filled_circle(ri(hx + 4), ri(hy - 13), 6);
  } else {                                                             // the right eye watches the tip
    int ox, oy;
    pupil(1, clampf((tx - (RIGHT0 + 64)) * 0.2f, -24, 24), clampf((ty - 30) * 0.45f, -9, 9), now, ox, oy);
    eye(it, 64 + ox, 32 + oy, 40, 44, 1);
  }
}

inline void draw_marble(Display &it, bool left, uint32_t now) {
  State &S = st();
  const float x = S.a.at(now);
  const bool landed = !S.a.moving(now) && S.a.dur > 0;
  const int32_t since_land = since(now, S.ts[0]);
  const bool rx_here = (S.a.b > RIGHT0) != left;                       // this screen receives the marble
  // the eye watches the marble
  const float eye_gx = left ? 64 : RIGHT0 + 64;
  int ox, oy;
  pupil(left ? 0 : 1, clampf((x - eye_gx) * 0.22f, -24, 24), 4, now, ox, oy);
  const float open = (landed && rx_here && since_land < 400) ? 0.5f : 1;
  eye(it, 64 + ox, 18 + oy, 38, 30, open);
  // the marble
  const int mx = local_x(x, left);
  if (mx < -MARBLE_R - 12 || mx > SW + MARBLE_R + 12) return;
  if (landed && since_land < 160) {                                    // squashed against the wall
    const int dir = S.a.b > RIGHT0 ? 1 : -1;
    eyes::pill(it, mx + dir * 3, MARBLE_Y + 3, 25, 15);
    return;
  }
  it.filled_circle(mx, MARBLE_Y, MARBLE_R);
  const float ang = (x - MARBLE_L) / MARBLE_R;                         // rolling spot
  it.filled_circle(ri(mx + 5 * cosf(ang)), ri(MARBLE_Y + 5 * sinf(ang)), 2, COLOR_OFF);
}

inline void draw_snow(Display &it, bool left, uint32_t now) {
  State &S = st();
  // the newest flake still falling, if any
  int newest = -1;
  for (int k = 0; k < 6; k++)
    if ((S.flags & (1 << k)) && since(now, S.ts[k]) < SNOW_FALL && (newest < 0 || since(S.ts[k], S.ts[newest]) > 0))
      newest = k;
  auto flake_pos = [&](int k, float &gx, float &y) {
    const float u = clampf((float) since(now, S.ts[k]) / SNOW_FALL, 0, 1);
    gx = (k < 3 ? 0 : RIGHT0) + SNOW_X[k % 3] + 3 * sinf(2 * PI_F * u);
    y = -8 + (SNOW_REST_Y + 8) * u;
  };
  const float eye_gx = left ? 64 : RIGHT0 + 64;
  float tx = S.lx * 3.0f, ty = clampf(S.ly * 1.5f, -4, 1);
  if (newest >= 0) {
    float gx, y;
    flake_pos(newest, gx, y);
    tx = clampf((gx - eye_gx) * 0.3f, -20, 20);
    ty = clampf((y - 18) * 0.15f, -4, 1);
  }
  int ox, oy;
  pupil(left ? 0 : 1, tx, ty, now, ox, oy);
  eye(it, 64 + ox, 17 + oy, 44, 26, 1);
  eyes::pill(it, 64, 54, 112, 8);                                     // the sill (lower lid)
  for (int pass = 0; pass < 2; pass++)                                 // settled flakes first, falling ones on top
    for (int k = 0; k < 6; k++) {
      if (!(S.flags & (1 << k)) || (k < 3) != left) continue;
      const bool falling = since(now, S.ts[k]) < SNOW_FALL;
      if (falling != (pass == 1)) continue;
      float gx, y;
      flake_pos(k, gx, y);
      const int lx = local_x(gx, left), iy = ri(y);
      flake(it, lx, iy, 1, COLOR_OFF);
      flake(it, lx, iy, 0, COLOR_ON);
    }
}

inline void draw_comb(Display &it, bool left, uint32_t now) {
  it.filled_rectangle(0, 0, SW, TINE_TOP);                             // the comb's bar
  if (!left) {                                                         // its end plate with a screw hole
    it.filled_rectangle(98, 0, 30, 26);
    it.filled_circle(113, 12, 5, COLOR_OFF);
  }
  for (int k = 0; k < 5; k++) {
    if ((k < 3) != left) continue;
    const int cx = local_x(TINE_X[k], left), len = TINE_LEN[k];
    const float dx = tine_dx(k, now);
    for (int y = 0; y < len - 4; y++) {
      const float s = (float) y / len;
      it.horizontal_line(ri(cx - TINE_W / 2 + dx * s * s), TINE_TOP + y, TINE_W);
    }
    const float tipx = cx + dx * (len - 4.0f) * (len - 4.0f) / (len * len);
    it.filled_circle(ri(tipx), TINE_TOP + len - 5, TINE_W / 2);
  }
}

inline void blanket(Display &it, float top) {
  if (top >= SH) return;
  for (int x = 0; x < SW; x++) {
    const float u = (x - 63.5f) / 64;
    const int e = ri(top + 8 * u * u);
    if (e >= SH) continue;
    it.filled_rectangle(x, e, 1, 3);                                   // hem
    if (e + 3 < SH) it.filled_rectangle(x, e + 3, 1, SH - e - 3, COLOR_OFF);
  }
  for (int x = 8; x < SW; x += 16) {                                   // quilt stitches
    const float u = (x + 1 - 63.5f) / 64;
    const int e = ri(top + 8 * u * u);
    it.filled_rectangle(x, e + 9, 3, 3);
  }
}

inline void draw_moon(Display &it, bool left, uint32_t now) {
  State &S = st();
  if (left) {
    it.filled_circle(64, 30, 21);                                      // crescent, its back to the sky
    it.filled_circle(71, 37, 19, COLOR_OFF);
    blanket(it, S.a.at(now));
    return;
  }
  if ((S.flags & 2) && !S.c.moving(now)) {                             // rocking on its own: next swing
    S.side[0] = S.side[0] > 0 ? -1 : 1;
    const uint32_t start = S.c.end();
    S.c.a = S.c.b;
    S.c.b = 8.0f * S.side[0];
    S.c.t0 = start;
    S.c.dur = 1200;
  }
  const bool car = S.flags & 1;
  const float off = S.c.at(now), cy = car ? 10 : 26, r = car ? 9 : 15;
  star(it, 64 + off, cy - fabsf(off) * 0.25f, r);
  if (car) stamp(it, COUPE, 32, CAR_Y, false);
  blanket(it, S.b.at(now));
}

inline void draw_lashes(Display &it, bool left, uint32_t now) {
  State &S = st();
  if (since(now, S.lvl_ms) > 0) {                                      // smooth the level: quick up, slow down
    const float dt = (float) since(now, S.lvl_ms);
    const float k = clampf(dt / (S.level > S.lvl ? 60.0f : 400.0f), 0, 1);
    S.lvl += (S.level - S.lvl) * k;
    S.lvl_ms = now;
  }
  const float L = (S.flags & 1) ? S.a.at(now) : S.lvl;
  const bool shut = (S.flags & 2) && since(now, S.ts[0]) < 160;
  int ox, oy;
  pupil(left ? 0 : 1, clampf(S.lx * 2.0f, -14, 14), clampf(S.ly * 1.0f, -2, 3), now, ox, oy);
  const int cx = 64 + ox, cy = 38 + oy;
  eye(it, cx, cy, 40, 44, shut ? 0 : 1);
  // three lashes on the outer upper corner, sweeping outward (cartoon lashes); hanging down while shut
  const float so = left ? -1 : 1;                                      // toward this eye's outer side
  static const float RX[3] = {17, 12, 5}, RY[3] = {-13, -18, -21}, ANG[3] = {20, 50, 78}, MUL[3] = {1.1f, 1, 0.85f};
  for (int i = 0; i < 3; i++) {
    const float a = ANG[i] * PI_F / 180;
    const float x0 = cx + so * RX[i], y0 = shut ? cy + 18 : cy + RY[i];
    const float len = (5 + 15 * L) * MUL[i];
    const float ux = so * cosf(a), uy = shut ? sinf(a) * 0.6f : -sinf(a);
    bar(it, x0, y0, x0 + ux * len, y0 + uy * len, 5);
  }
}

inline void draw_bells(Display &it, bool left, uint32_t now) {
  State &S = st();
  const int b = left ? 0 : 1;
  const float t = (float) since(now, S.ts[b]);
  const bool hit_on = S.flags & (1 << b);
  const bool contact = hit_on && t >= BELL_SWING && t < BELL_SWING + BELL_HOLD;
  const int jolt = contact ? 2 * S.side[b] : 0;
  stamp(it, BELL, BELL_X + jolt, BELL_Y, false);
  const float th = clapper(b, now);
  const float px = BELL_PIVOT_X + jolt, py = BELL_PIVOT_Y;
  const float bx = px + BELL_ROD * sinf(th), by = py + BELL_ROD * cosf(th);
  bar(it, px, py, bx, by, 3);
  it.filled_circle(ri(bx), ri(by), (int) BELL_BALL);
  if (hit_on && t >= BELL_SWING && t < BELL_SWING + 300) {            // sound marks outside the struck wall
    const float s = S.side[b];
    marks(it, (s < 0 ? 42 : 85) + jolt, 44, s, 0, 70, 3);
  }
}

inline void draw_car(Display &it, bool left, uint32_t now) {
  State &S = st();
  const float x = S.a.at(now);
  const bool moving = S.a.moving(now), face_left = S.flags & 1;
  const int bob = (moving && (since(now, S.a.t0) / 100) % 2) ? 1 : 0;
  stamp(it, COUPE, local_x(x, left), CAR_Y - bob, face_left);
}

inline void draw(Display &it, bool left, uint32_t now_ms) {
  switch (st().act) {
    case FOLLOW: draw_follow(it, left, now_ms); break;
    case CONDUCTOR: draw_conductor(it, left, now_ms); break;
    case MARBLE: draw_marble(it, left, now_ms); break;
    case SNOW: draw_snow(it, left, now_ms); break;
    case COMB: draw_comb(it, left, now_ms); break;
    case MOON: draw_moon(it, left, now_ms); break;
    case LASHES: draw_lashes(it, left, now_ms); break;
    case BELLS: draw_bells(it, left, now_ms); break;
    case CAR: draw_car(it, left, now_ms); break;
    default: eye(it, 64, 32, 40, 44, 1); break;
  }
}

}  // namespace eyeshow
