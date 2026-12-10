// Game2: things 0 to 11 of the animals game (cow, chicken, pig, dinosaur, dog, cat, duck, horse, sheep, rabbit,
// goat, frog) drawn on the picture engine (story.h) with its family of animal drawings. Each animal fits one screen
// and does things, for example moves from one screen to the other.
//
// Each animal is whole on one screen at every moment. One turn (times from show(), the turn clock t):
//   0 .. 800      both daytime sets are up; the animal stands whole at its entrance mark and steps into the light
//   960           its one action (the firmware plays the animal's sound here, zoo::EFFORT_MS)
//   1500 .. 2417  the crossing: hidden for story::CROSS_MS (eleven 12 Hz frames), never drawn across the post;
//                 it comes back whole, on its next footfall, at the inner edge of the other screen
//   2640          the name is spoken (zoo::NAME_MS); the joke lands about here
//   by 4800       settled (zoo::SETTLED_MS): the held picture, alive (breathing, a blink, a tail, a chew) in a loop of
//                 LOOP ms; zoo.h maps the clock into that loop, so a picture held for days is the same as at 14.4 s
//   leave()       out 0..1 over zoo::EXIT_MS: the animal walks out through the doorway at the inner edge of the
//                 screen it is on (clipped at the jamb, so nothing is drawn past it)
// Drawing: panel coordinates (x 0..127, y 0..63) through a story::Pen with ox = 0; every triangle through
// stage::tri() (stage.h's bar, disc, oval, rbox use it). Everything from t alone; no state, no allocation.
// Pictures: the engine's sets and poses by NAME from animals_art.h; the dinosaur, the frog and a
// few props from zoo2_art.h (PixelLab designs cleaned at native size).
#pragma once
#include <cmath>
#include <cstdint>
#include "stage.h"
#include "story.h"
#include "zoo2_art.h"

#ifndef ZOO2_CLAMP
#define ZOO2_CLAMP() ((void) 0)   // the harness counts actors pushed back onto their panel (must stay 0)
#endif
#ifndef ZOO2_SEEN
#define ZOO2_SEEN() ((void) 0)    // the harness counts the frames the animal is drawn in (none while it crosses)
#endif

namespace zoo {
namespace game2 {

using story::Actor;
using story::Breath;
using story::Fx;
using story::Key;
using story::Placed;
using story::Set;
using story::Spr;
using story::BACKUP;
using story::GLIDE;
using story::HOLD;
using story::HOP;
using story::MIR;
using story::OFF;
using story::PL;
using story::PR;
using story::WALK;

static const int32_t T_SOUND = 960, T_CROSS = 1500, T_BACK = 1500 + story::CROSS_MS, T_NAME = 2640;
static const int32_t T_SET = 4800;                 // zoo::SETTLED_MS
static const int32_t LOOP = 9600;                  // the held picture's loop: three breaths of 3.2 s
static const int FLOOR = 58;                       // the sets' floor line (top row)
static const int DY = FLOOR - 1 - 62;              // canvas y that puts feet (canvas row 62) on the floor
static const int JAMB_L = 124, JAMB_R = 2;         // the 2 px doorway post at the inner edges (columns JAMB, +1)

// ---------------------------------------------------------------- the clock (called by zoo.h)
// the turn time drawn: as it is up to T_SET + LOOP, then the held loop again and again
inline int32_t clock(int32_t t) {
  if (t < T_SET + LOOP) return t;
  return T_SET + (t - T_SET) % LOOP;
}
// the turn's start moved on by whole loops once it is far behind (the picture does not change; since() stays small)
inline uint32_t keep(uint32_t t0, int32_t t) {
  if (t <= T_SET + 3 * LOOP) return t0;
  return t0 + (uint32_t) ((t - T_SET - LOOP) / LOOP) * (uint32_t) LOOP;
}
// the phase of the held loop (0..LOOP), or -1 before it
inline int32_t held(int32_t t) { return t < T_SET ? -1 : (t - T_SET) % LOOP; }
// a blink: twice a loop, 160 ms
inline bool blink(int32_t t, int32_t off = 0) {
  const int32_t h = held(t);
  if (h < 0) return false;
  const int32_t k = (h + LOOP - off) % LOOP;
  return (k >= 1700 && k < 1860) || (k >= 6500 && k < 6660);
}
// the held breath: 0..px px, 3.2 s a breath, from T_SET
inline float breath(int32_t t, float px = 2.0f) { return t < T_SET ? 0 : story::breath((uint32_t) t, (uint32_t) T_SET, px); }
inline float sg(int32_t t, int32_t t0, int32_t d, uint8_t e = stage::E_SMOOTH) { return stage::seg(t, t0, d, e); }

// ---------------------------------------------------------------- drawing helpers
// the art's columns on the panel when its canvas is at x (mirrored or not)
inline void span_of(const Spr &s, int x, bool mir, int &a, int &b) {
  const int ca = mir ? s.cw - (s.x + s.w) : s.x;
  a = x + ca;
  b = x + ca + s.w - 1;
}
// the doorway post at the inner edge of a panel (for sets that have no door there): 2 px, from y0 to the floor
inline void jamb(Pen &p, bool left, int y0) {
  const int x = left ? JAMB_L : JAMB_R;
  box(p, x - 1, y0, 4, FLOOR - y0, false);
  box(p, x, y0, 2, FLOOR - y0);
}
// a sprite as an actor at canvas (x, y): pushed back onto its panel if it would be off it (the harness counts it)
inline void put(Pen &p, const Spr &s, int x, int y, Fx f) {
  int a, b;
  span_of(s, x, f.mir, a, b);
  if (f.actor) {
    if (a < 0) { x -= a; ZOO2_CLAMP(); }
    else if (b > story::W - 1) { x -= b - (story::W - 1); ZOO2_CLAMP(); }
  }
  story::sprite(p, s, x, y, f);
}

// An actor with an overlay per pose (ovl[pose] or nullptr: a moved head, a jaw, the legs of the other step, drawn
// over the base picture on the same canvas). out > 0: leaving, the actor walks through the doorway at the inner
// edge of its panel (faces it, walks out over EXIT_MS, clipped at the jamb). Returns where it was drawn.
// pose >= 0 replaces the key's pose (the held loop's blink, chew, tail).
inline Placed act(Pen &p, bool left, int32_t t, const Actor &A, const Spr *const *ovl, Fx f, float out,
                  int pose = -1) {
  Placed q = story::place(A, (uint32_t) t);
  if (!q.vis || (q.panel == PL) != left) return q;
  if (pose >= 0) q.pose = (uint8_t) pose;
  if (out > 0) {
    const int dir = left ? 1 : -1;
    q.mir = dir < 0;
    q.pose = ((int) (out * 640) / (A.step_ms ? A.step_ms : 240)) & 1 ? A.walk_b : A.walk_a;
    q.x += dir * (int) (out * 96);
    f.br = nullptr;
    f.sy = 1;
    if (left) f.x1 = JAMB_L - 1;
    else f.x0 = JAMB_R + 2;
    f.mir = q.mir;
    f.actor = false;                               // clipped by the doorway post, not by the panel's edge
    story::sprite(p, *A.poses[q.pose], q.x, q.y, f);
    if (ovl && ovl[q.pose]) story::sprite(p, *ovl[q.pose], q.x, q.y, f);
    return q;
  }
  f.mir = q.mir != f.mir;
  f.actor = true;
  ZOO2_SEEN();
  put(p, *A.poses[q.pose], q.x, q.y, f);
  if (ovl && ovl[q.pose]) {
    f.br = nullptr;
    put(p, *ovl[q.pose], q.x, q.y, f);
  }
  return q;
}
// a canvas point (u, v) of a placed actor on its panel (u counted on the right-facing art)
inline int px_of(const Placed &q, int u) { return q.mir ? q.x + 63 - u : q.x + u; }
inline int py_of(const Placed &q, int v) { return q.y + v; }
inline bool here(const Placed &q, bool left) { return q.vis && (q.panel == PL) == left; }

// a straw stalk with a black edge (reads over the white animal), drawn by code
inline void stalk(Pen &p, float x0, float y0, float x1, float y1) {
  bar(p, x0, y0, x1, y1, 4, false);
  bar(p, x0, y0, x1, y1, 2);
}
// the seed head of a stalk of hay at (x, y), the stalk arriving along angle a: a fat ear of seeds, black-edged,
// with two little barbs
inline void seedhead(Pen &p, float x, float y, float a) {
  const float c = cosf(a), s = sinf(a);
  bar(p, x - c, y - s, x + 5 * c, y + 5 * s, 6, false);
  bar(p, x, y, x + 4 * c, y + 4 * s, 3);
  bar(p, x + 2 * c, y + 2 * s, x + 2 * c - 3 * s, y + 2 * s + 3 * c, 1);
  bar(p, x + 2 * c, y + 2 * s, x + 2 * c + 3 * s, y + 2 * s - 3 * c, 1);
}
// three short strokes from a mouth at (x, y) facing dir (a moo, a bark, a bleat)
inline void call(Pen &p, int x, int y, int dir, int32_t t, int32_t t0, int32_t d) {
  if (t < t0 || t >= t0 + d || ((t - t0) / 150) % 2) return;
  bar(p, x + dir * 1, y - 5, x + dir * 5, y - 9, 2);
  bar(p, x + dir * 2, y, x + dir * 7, y, 2);
  bar(p, x + dir * 1, y + 5, x + dir * 5, y + 9, 2);
}

// ================================================================ 0 COW (right to left)
// Right: the byre wall and the hayrack (cow_R). She stands at the rack with three stalks in her mouth; the moo fans
// them wide; she turns and walks out left. Left: the hayloft hatch (cow_L); she walks in chewing, one long stalk
// sticking straight out sideways; under the hatch each small sideways chew wags it like a second tail. The rack
// keeps a cow-sized bite out of its hay.
namespace cow {
enum Pose : uint8_t { AWAKE = 0, READY, MOO, SLEEPY, STEP, CHEW };
static const Spr *const POSES[] = {&story::cow_awake, &story::cow_awake, &story::cow_awake, &story::cow_awake,
                                   &story::cow_awake, &story::cow_awake};
static const Spr *const OVL[] = {nullptr, &story::cow_o_ready, &story::cow_o_moo, &story::cow_o_sleepy,
                                 &story::cow_o_step, &story::cow_o_chew};
static const int MX = 55, MY = 40;                 // the mouth on the standing canvas
static const int XR0 = 36, XR = 45, XRE = 16, XL0 = 63, XL = 50;
static const Key KEYS[] = {
    {0, AWAKE, PR, XR0, DY, HOLD},
    {700, AWAKE, PR, XR, DY, WALK},                // a step to the rack
    {700, AWAKE, PR, XR, DY, HOLD},
    {T_SOUND, MOO, PR, XR, DY, HOLD},              // the moo: head up, muzzle open, the stalks fan
    {1200, AWAKE, PR, XR, DY, HOLD | MIR},         // turns
    {T_CROSS, AWAKE, PR, XRE, DY, WALK | MIR},
    {T_CROSS, AWAKE, OFF, XRE, DY, HOLD | MIR},    // crossing right to left
    {T_BACK, STEP, PL, XL0, DY, HOLD | MIR},
    {3300, AWAKE, PL, XL, DY, WALK | MIR},         // in under the hatch, chewing
    {3300, CHEW, PL, XL, DY, HOLD | MIR},
    {3550, AWAKE, PL, XL, DY, HOLD | MIR},
    {3800, CHEW, PL, XL, DY, HOLD | MIR},
    {4050, AWAKE, PL, XL, DY, HOLD | MIR},
};
static const Actor ACTOR = {POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, MOO, 300, 0};

inline void draw(Pen &p, bool left, int32_t t, float out) {
  story::set(p, left ? story::cow_L : story::cow_R, true);
  if (left) jamb(p, true, 14);
  // the rack's hay with a bite out of it, from her first mouthful
  if (!left && t >= 700) {                         // a cow-sized bite out of the rack's hay, one stalk dangling
    disc(p, 117, 25, 6, false);
    stalk(p, 112, 27, 109, 36);
    seedhead(p, 109, 36, 1.75f);
  }
  // held: a small sideways chew every 1.2 s (the stalk wags)
  const int32_t h = held(t);
  const bool chew = h >= 0 && (h % 1200) < 300;
  Fx f;
  Breath br = {breath(t), 6, 36, 14, 46};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : chew ? CHEW : AWAKE;
  const Placed q = act(p, left, t, ACTOR, OVL, f, out, pose);
  if (!here(q, left) || out > 0) return;
  const int dir = q.mir ? -1 : 1;
  const int mx = px_of(q, MX) + dir * 2, my = py_of(q, MY) - 6;
  if (!left) {
    // three stalks, fanned down and forward; the moo fans them wide
    const float fan = 0.22f + 0.33f * sg(t, T_SOUND, 200);
    for (int k = 0; k < 3; k++) {
      const float a = 0.9f + (k - 1) * fan;
      stalk(p, mx, my, mx + dir * 15 * cosf(a), my + 15 * sinf(a));
    }
    call(p, px_of(q, 63), py_of(q, 34), dir, t, T_SOUND, 260);
  } else {
    // one long stalk straight out sideways; a chew swings it
    const bool c = q.pose == CHEW;
    const float a = (c ? 0.30f : -0.06f) + 0.04f * sinf((float) t / 300.0f);
    const float ex = mx + dir * 17 * cosf(a), ey = my + 1 + 17 * sinf(a);
    stalk(p, mx, my + 1, ex, ey);
    seedhead(p, ex, ey, dir > 0 ? a : stage::PI_F - a);   // a seed head at the end: hay, not a tongue
  }
}
}  // namespace cow

// a sprite turned by ang radians (clockwise) about its canvas point (pu, pv), which lands on panel (cx, cy): the
// pig's roll. Mask black, art white, mirrored first if mir. Kept on its panel by the caller (radius r).
inline void spin(Pen &p, const Spr &s, int cx, int cy, float pu, float pv, float ang, bool mir, int r) {
  if (cx - r < 0 || cx + r > story::W - 1) ZOO2_CLAMP();
  ZOO2_SEEN();
  const float c = cosf(ang), sn = sinf(ang);
  const int bpr = (s.w + 7) / 8;
  for (int Y = cy - 32; Y <= cy + 32; Y++) {
    if (Y < 0 || Y >= story::H) continue;
    for (int X = cx - r; X <= cx + r; X++) {
      if (X < 0 || X >= story::W) continue;
      const float dx = X + 0.5f - cx, dy = Y + 0.5f - cy;
      float u = pu + c * dx + sn * dy;
      const float v = pv - sn * dx + c * dy;
      if (mir) u = 2 * pu - u;
      const int ui = (int) floorf(u) - s.x, vi = (int) floorf(v) - s.y;
      if (ui < 0 || vi < 0 || ui >= s.w || vi >= s.h) continue;
      if (!story::sbit(s.mask ? s.mask : s.art, bpr, ui, vi)) continue;
      p.it.draw_pixel_at(X, Y, story::sbit(s.art, bpr, ui, vi) ? esphome::display::COLOR_ON : esphome::display::COLOR_OFF);
    }
  }
}
// part of a plate (sx, sy, w, h) drawn moved by (dx, dy), its black pixels black too: the goat's square of paper
inline void plate_crop(Pen &p, const story::Plate &pl, int sx, int sy, int w, int h, int dx, int dy) {
  if (!pl.d) return;
  const uint8_t *s = pl.d, *e = pl.d + pl.n;
  int pos = 0;
  auto put8 = [&](uint8_t v) {
    const int y = pos >> 4, x0 = (pos & 15) * 8;
    if (y >= sy && y < sy + h)
      for (int k = 0; k < 8; k++) {
        const int x = x0 + k;
        if (x < sx || x >= sx + w) continue;
        const int X = x + dx, Y = y + dy;
        if (X < 0 || X >= story::W || Y < 0 || Y >= story::H) continue;
        p.it.draw_pixel_at(X, Y, (v & (0x80 >> k)) ? esphome::display::COLOR_ON : esphome::display::COLOR_OFF);
      }
    pos++;
  };
  while (s < e && pos < 1024) {
    const uint8_t c = *s++;
    if (c < 128) {
      for (int k = 0; k <= c && s < e && pos < 1024; k++) put8(*s++);
    } else {
      if (s >= e) break;
      const uint8_t v = *s++;
      for (int k = 0; k < c - 126 && pos < 1024; k++) put8(v);
    }
  }
}

// ================================================================ 1 CHICKEN (left to right)
// Left: the loft landing (chk_L, its post at the inner edge). The hen steps onto the landing beside an egg; at her
// cluck she nudges it with her breast and it rolls away behind the post; she scuttles after it (two scratch marks
// stay). Right: a low perch (code) on the hen-house floor (chk_R). The egg rolls in ahead of her; on "The chicken"
// her foot comes down just in time and it stops under the perch. Held: she lifts her wing and looks underneath; the
// egg sits in plain sight between her feet.
namespace chicken {
enum Pose : uint8_t { AWAKE = 0, READY, CLUCK, SLEEPY, STEP, ASLEEP, LIFT, WRAP, LOOK };
static const int LAND = 53, HYL = LAND - 1 - 62, POST = 116;
static const int EX0 = 103, EY = LAND - 7, ERY = FLOOR - 7;        // the egg (centre) on the landing, on the floor
static const int TOE = 44;                                         // her front toe on the canvas (it stops the egg)
static const Key KEYS[] = {
    {0, AWAKE, PL, 30, HYL, HOLD},
    {700, AWAKE, PL, 40, HYL, WALK},               // onto the landing beside the egg
    {700, AWAKE, PL, 40, HYL, HOLD},
    {T_SOUND, CLUCK, PL, 40, HYL, HOLD},
    {1120, READY, PL, 42, HYL, GLIDE},             // the breast nudges the egg
    {1260, AWAKE, PL, 42, HYL, HOLD},
    {T_CROSS, AWAKE, PL, 60, HYL, WALK},           // scuttles after it
    {T_CROSS, AWAKE, OFF, 60, HYL, HOLD},          // crossing left to right
    {T_BACK, STEP, PR, -4, DY, HOLD},
    {T_NAME, AWAKE, PR, 22, DY, WALK},             // the foot comes down: the egg stops
    {T_NAME, AWAKE, PR, 22, DY, HOLD},
    {3500, LOOK, PR, 22, DY, HOLD},                // looks down at it
    {4000, LIFT, PR, 22, DY, HOLD},                // lifts her wing
};
static const Actor ACTOR = {story::HEN_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, CLUCK, 120, 0};
// the striped egg (the first game's: an oval with one broad dark patch that turns as it rolls), black-edged
inline void egg(Pen &p, float x, float y, float turn) {
  oval(p, ri(x), ri(y), 7, 9, false);
  zoo::egg(p, x, y, turn);
}
inline void perch(Pen &p) {
  box(p, 40, 36, 58, 3);                           // the bar
  box(p, 44, 39, 2, FLOOR - 39);                   // two legs
  box(p, 92, 39, 2, FLOOR - 39);
  box(p, 40, 34, 3, 2);
  box(p, 95, 34, 3, 2);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  story::set(p, left ? story::chk_L : story::chk_R, true);
  if (!left) {
    perch(p);
    jamb(p, false, 14);
  }
  // the egg: on the landing, rolls off behind the post at the nudge; rolls in on the right and stops at the name
  if (left) {
    const float u = sg(t, 1160, 420, stage::E_IN);
    const float x = EX0 + u * 16;
    if (x + 6 < POST) egg(p, x, EY, u * 5);
    if (t >= 1200) {                               // two scratch marks where she pushed off
      bar(p, 66, LAND - 1, 70, LAND - 4, 1);
      bar(p, 72, LAND - 1, 76, LAND - 4, 1);
    }
  }
  const int32_t h = held(t);
  Fx f;
  if (left) f.sy = 0.97f;
  Breath br = {breath(t), 14, 44, 30, 52};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : (h % 3200) < 2200 ? LIFT : LOOK;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!left && here(q, false) && out <= 0 && (q.pose == LIFT || q.pose == LOOK) && t >= 4000) {
    Fx w;
    w.mir = q.mir;
    story::sprite(p, story::hen_wing_up, q.x, q.y, w);
  }
  if (!left && t >= T_BACK) {                      // the egg rolls in ahead of her and stops between her feet
    const float u = sg(t, T_BACK, T_NAME - T_BACK, stage::E_OUT);
    const Placed h2 = story::place(ACTOR, (uint32_t) t);
    const float stop = h2.x + TOE + 8;             // against the front toe, with black between
    egg(p, 50 + u * (stop - 50), ERY, u * 6);
  }
}
}  // namespace chicken

// ================================================================ 2 PIG (right to left)
// Right: the shallow bed (pig_R). He stands in it, oinks, tucks his snout and tips onto his round side, and rolls
// out left (the bed keeps a broad roll mark). Left: a round straw bale (code, its straw spiral turns) on the bare
// floor (pig_L's box bale is covered). He rolls in, bumps the bale on "The pig" and comes up on four feet; the
// bale takes one more turn without him. Held: he watches it, belly breathing.
namespace pig {
enum Pose : uint8_t { AWAKE = 0, READY, PUSH, SLEEPY, STEP, ASLEEP, ROLL, FOLD };
static const int BALE_R = 11, BALE_Y = FLOOR - 1 - BALE_R;     // the bale's radius and centre row   (not BR and BY: BR is a macro on the ESP32)
static const int BX0 = 62, BX1 = 22;               // its centre before and after the bump
static const Key KEYS[] = {
    {0, AWAKE, PR, 52, DY, HOLD | MIR},
    {700, AWAKE, PR, 44, DY, WALK | MIR},
    {700, AWAKE, PR, 44, DY, HOLD | MIR},
    {T_SOUND, READY, PR, 44, DY, HOLD | MIR},      // the oink
    {1180, PUSH, PR, 44, DY, HOLD | MIR},          // tucks his snout
    {1300, ROLL, PR, 44, DY, HOLD | MIR},          // tips onto his side (rolled by code from here)
    {T_CROSS, ROLL, OFF, 44, DY, HOLD | MIR},      // crossing right to left
    {T_BACK, ROLL, PL, 70, DY, HOLD | MIR},        // rolls in (code)
    {T_NAME, AWAKE, PL, 66, DY, HOLD | MIR},       // the bump: up on four feet
};
static const Actor ACTOR = {story::PIG_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, PUSH, 240, 0};
// the round bale: a disc with a black-edged straw spiral turned by ang, a few loose stalks
inline void bale(Pen &p, float cx, float ang) {
  const int x = ri(cx);
  disc(p, x, BALE_Y, BALE_R + 1, false);
  disc(p, x, BALE_Y, BALE_R);
  float px = x, py = BALE_Y;                       // the spiral: one continuous black line from the middle out
  for (int k = 1; k <= 30; k++) {
    const float a = ang + k * 0.42f, r = 0.9f + k * 0.29f;
    const float nx = x + r * cosf(a), ny = BALE_Y + r * sinf(a);
    lbar(p, px, py, nx, ny, 1, false);
    px = nx;
    py = ny;
  }
}
// the roll: the lying pose turned about its middle (canvas 32, 48; half 27 x 15 px), its lowest point on the floor,
// kept whole on the panel (mir: rolling to the left)
inline void roll(Pen &p, float x, float ang, bool mir) {
  const float c = fabsf(cosf(ang)), sn = fabsf(sinf(ang));
  const int hw = (int) ceilf(27 * c + 15 * sn) + 1, hh = (int) ceilf(27 * sn + 15 * c);
  int cx = ri(x);
  if (cx < hw) cx = hw;
  if (cx > story::W - 1 - hw) cx = story::W - 1 - hw;
  spin(p, story::pig_roll, cx, FLOOR - 1 - hh, 32, 48.5f, mir ? -ang : ang, mir, hw);
}
// the bed's front edge (over his feet) and, once he has rolled out, the broad roll mark pressed into the straw
inline void bed_front(Pen &p, int32_t t) {
  story::sprite(p, story::pig_bed_front, 0, 0);
  if (t >= 1300) {
    box(p, 56, 47, 40, 7, false);
    box(p, 58, 53, 36, 1);
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  if (left) {
    story::set(p, story::pig_L, true);
    box(p, 30, 26, 80, FLOOR - 26, false);         // no box bale: the floor is bare for the round one
    box(p, 0, 0, 38, 26, false);                   // (its window sits under the door pad's sign anyway)
    jamb(p, true, 12);
    // the bale: still, then one more turn without him after the bump
    const float u = sg(t, T_NAME, 1300, stage::E_OUT);
    const float cx = BX0 + (BX1 - BX0) * u;
    bale(p, cx, -(BX0 - cx) / (float) BALE_R);
  } else {
    story::set(p, story::pig_R, true);
    jamb(p, false, 12);
  }
  Placed q = story::place(ACTOR, (uint32_t) t);
  // the roll by code: out of the bed to the left (1300..1500), in from the right (2417..2640)
  if (out <= 0 && q.vis && q.pose == ROLL) {
    if (!left && t < T_CROSS) {
      const float u = (float) (t - 1300) / (T_CROSS - 1300);
      roll(p, 76 - u * 46, u * 2.4f, true);
    } else if (left && t >= T_BACK) {
      const float u = (float) (t - T_BACK) / (T_NAME - T_BACK);
      roll(p, 110 - u * 13, 2.4f + u * 3.88f, true);
    }
    if (!left) bed_front(p, t);
    return;
  }
  Fx f;
  Breath br = {breath(t), 14, 44, 34, 52};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!left) bed_front(p, t);                      // the bed's front edge over his feet
  if (here(q, left) && out <= 0) call(p, px_of(q, 61), py_of(q, 40), -1, t, T_SOUND, 220);
}
}  // namespace pig

// ================================================================ 4 DOG (left to right)
// Left: the yard (dog_L) with its picket gate at the inner edge. The striped blanket lies at his paws; one wuff
// flips his folded ear; he bows and takes a corner in his teeth and trots out through the gate, which swings open
// and stays open. Right: the kennel (dog_R). On "The dog" he spreads the blanket flat outside the door and very
// deliberately wipes one paw, then the other. Held: he sits three-quarter to the viewer on his new doormat.
namespace dog {
enum Pose : uint8_t { AWAKE = 0, READY, BARK, SLEEPY, STEP, ASLEEP, TURN, TUCK, SIT };
// the engine's dog, plus game2's sitting dog (three-quarter to us, muzzle and folded ear in profile: zoo2_art.h)
static const Spr *const POSES[] = {&story::dog_awake, &story::dog_ready, &story::dog_bark, &story::dog_sleepy,
                                   &story::dog_step, &story::dog_asleep, &story::dog_turn, &story::dog_tuck,
                                   &story::g2dog_sit};
static const int8_t MOUTH[9][2] = {{53, 32}, {53, 46}, {54, 23}, {53, 30}, {53, 33}, {44, 50}, {46, 43}, {44, 50},
                                   {52, 33}};
static const int BLX = 64, MAT = 38;               // the blanket's left end at his paws (left), the mat (right)
static const Key KEYS[] = {
    {0, AWAKE, PL, 22, DY, HOLD},
    {700, AWAKE, PL, 30, DY, WALK},
    {700, AWAKE, PL, 30, DY, HOLD},
    {T_SOUND, BARK, PL, 30, DY, HOLD},             // the wuff flips his ear
    {1120, READY, PL, 30, DY, HOLD},               // bows and takes a corner
    {1250, AWAKE, PL, 30, DY, HOLD},
    {T_CROSS, AWAKE, PL, 58, DY, WALK},            // trots to the gate
    {T_CROSS, AWAKE, OFF, 58, DY, HOLD},           // crossing left to right
    {T_BACK, STEP, PR, -2, DY, HOLD},
    {T_NAME, AWAKE, PR, 0, DY, WALK},
    {T_NAME, READY, PR, 0, DY, HOLD},              // spreads it flat
    {2950, AWAKE, PR, 0, DY, HOLD},
    {3400, AWAKE, PR, 12, DY, WALK},               // onto it
    {3400, STEP, PR, 12, DY, HOLD},                // wipes one paw
    {3650, AWAKE, PR, 12, DY, HOLD},
    {3850, STEP, PR, 13, DY, HOLD},                // and the other
    {4100, AWAKE, PR, 13, DY, HOLD},
    {4450, SIT, PR, 16, DY - 1, HOLD},             // sits on his doormat, three-quarter to the viewer
};
static const Actor ACTOR = {POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, BARK, 240, 6};
inline void blanket(Pen &p, bool hang, int mx, int my, int dir) {
  Fx f;
  f.mir = dir < 0;
  if (hang) story::sprite(p, story::blanket_hang, dir < 0 ? mx - 15 : mx - 16, my - 1, f);
  else story::sprite(p, story::blanket_flat, mx - 1, my - 30, f);
}
// the gate on the left: shut, or swung open towards us (narrow, its pickets foreshortened) from 1300
inline void gate(Pen &p, float open) {
  if (open <= 0) return;
  box(p, 84, 38, 36, FLOOR - 38, false);           // the shut gate's pickets go
  const int w = ri(34 - 24 * open), x0 = 118 - w;
  box(p, x0, 44, w, 2);
  box(p, x0, 51, w, 2);
  for (int k = 0; k < 4; k++) {
    const int x = x0 + k * w / 4 + 1;
    box(p, x, 40 + (k & 1), w > 16 ? 4 : 2, FLOOR - 41 - (k & 1));
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  story::set(p, left ? story::dog_L : story::dog_R, true);
  if (left) gate(p, sg(t, 1300, 300));
  const int32_t h = held(t);
  const Placed q0 = story::place(ACTOR, (uint32_t) t);
  // the blanket: at his paws, then in his teeth, then the mat outside the kennel
  if (left && t < 1180) blanket(p, false, BLX, FLOOR - 1, 1);
  if (!left && t >= T_NAME + 150) blanket(p, false, MAT, FLOOR - 1, 1);
  Fx f;
  Breath br = {breath(t), 20, 44, 34, 58};
  if (h >= 0) f.br = &br;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, h >= 0 ? (int) SIT : -1);
  if (!left && t >= 4450 && out <= 0) {            // the mat's front edge shows under him
    Fx g;
    g.y0 = FLOOR - 4;
    story::sprite(p, story::blanket_flat, MAT - 1, FLOOR - 1 - 30, g);
  }
  if (!here(q, left) || out > 0) return;
  (void) q0;
  if ((left && t >= 1180) || (!left && t < T_NAME + 150)) {
    const int mx = px_of(q, MOUTH[q.pose][0]), my = py_of(q, MOUTH[q.pose][1]);
    if (!left && t >= T_NAME) {                    // dropping it flat
      const float u = sg(t, T_NAME, 150, stage::E_IN);
      blanket(p, true, mx, ri(my + u * 10), 1);
    } else {
      blanket(p, true, mx, my, q.mir ? -1 : 1);
    }
  }
  if (left) call(p, px_of(q, 58), py_of(q, 23), 1, t, T_SOUND, 260);
}
}  // namespace dog

// ================================================================ 5 CAT (left to right)
// Left: the armchair (cats_L, seen lower: the plate moved down 14 px so the seat is under her feet; the curtain at
// the inner edge is the way out). She stands on the cushion; with the meow she presses two deep paw dents into it,
// and leaps off through the curtain. Right: the striped hearthrug (cats_R). On "The cat" she gives it the same two
// firm pats; this time the stripes bunch up into a ridge. Held: one paw rests on the ridge as if it might escape.
namespace cat {
enum Pose : uint8_t { SIT = 0, LOOKUP, PAT_UP, SLEEPY, STEP, CURL, STAND, PAT_DOWN, NUZZLE };
static const int SHIFT = 14, SX = 16, SEAT = 37 + SHIFT, CY = SEAT - 1 - 62;   // the chair plate moved (SX, SHIFT)
static const int RY = DY + 2;
static const int RX = 69;                          // the ridge's left end on the rug (under her paw)
static const Key KEYS[] = {
    {0, STAND, PL, 36, CY, HOLD},
    {700, STAND, PL, 38, CY, WALK},
    {700, STAND, PL, 38, CY, HOLD},
    {T_SOUND, STAND, PL, 38, CY, HOLD},            // the meow (standing: sitting she is too tall for the chair)
    {1050, STEP, PL, 38, CY, HOLD},                // one dent (a paw pressed down)
    {1120, STAND, PL, 38, CY, HOLD},
    {1180, STEP, PL, 32, CY, HOLD},                // two
    {1240, STAND, PL, 32, CY, HOLD},
    {T_CROSS, STAND, PL, 66, CY, HOP},             // pushes off and leaps for the doorway
    {T_CROSS, STAND, OFF, 56, CY, HOLD},           // crossing left to right
    {T_BACK, STEP, PR, 6, DY, HOLD},
    {2470, STAND, PR, 22, DY, WALK},
    {2470, PAT_DOWN, PR, 22, RY, HOLD},            // pat (sitting, 2 px down into the rug: she is tall sitting)
    {2560, PAT_UP, PR, 22, RY, HOLD},
    {T_NAME, PAT_DOWN, PR, 22, RY, HOLD},          // the second pat, on the name: the ridge
};
static const Actor ACTOR = {story::CAT_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], STAND, STEP, STAND, STEP, 200, 10};
// the ridge in the rug: the rug's stripes bunched into a hump (0..1)
// one broad stripe of the rug pulled up into a ridge (k 0..1): an arch of rug with its stripe running over it
inline void ridge(Pen &p, float k) {
  if (k <= 0) return;
  const int x0 = RX, w = 18, hh = ri(8 * k);
  box(p, x0 - 2, FLOOR - 6 - hh, w + 4, hh + 6, false);
  for (int x = 0; x < w; x++) {
    const float u = (x + 0.5f) / w;
    const int top = FLOOR - 5 - ri(hh * sinf(u * stage::PI_F));
    box(p, x0 + x, top, 1, FLOOR - top);
    box(p, x0 + x, top + 2, 1, 2, false);        // the broad stripe, following the arch
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  if (left) {
    story::plate_at(p, story::cats_L.night, SX, SHIFT);
    story::plate_at(p, story::cats_L.lit, SX, SHIFT);
    jamb(p, true, 4);
  } else {
    story::set(p, story::cats_R, true);
    ridge(p, sg(t, T_NAME, 240, stage::E_BACK));
  }
  Fx f;
  Breath br = {breath(t), 12, 44, 36, 54};
  if (h >= 0) f.br = &br;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, h >= 0 ? (int) PAT_DOWN : -1);
  if (left && here(q, true) && out <= 0) call(p, px_of(q, 58), py_of(q, 30), 1, t, T_SOUND, 240);   // the meow
  // the two dents in the cushion stay (drawn over her paws only once she has gone)
  if (left && t >= 1100) {
    for (int k = 0; k < 2; k++) {
      if (k == 1 && t < 1300) continue;
      if (here(q, true) && out <= 0) continue;
      const int x = k ? 82 : 88;                   // under the paw of each pat
      box(p, x - 3, SEAT - 2, 7, 3, false);
      box(p, x - 2, SEAT + 1, 5, 1);
    }
  }
}
}  // namespace cat

// ================================================================ 6 DUCK (left to right)
// Left: the washbasin (duck_L, seen lower: moved down 15 px). She balances on the basin's lip; at the quack both
// webbed feet push off and she slides away bill first. The tap still drips into the empty basin. Right: a clawfoot
// bath (code). On "The duck" she bobs upright in the water; one enormous soap bubble rides up on her
// bill. Held: she floats high, looking at the bubble cross-eyed.
namespace duck {
enum Pose : uint8_t { AWAKE = 0, TIP, QUACK, SLEEPY, STEP, ASLEEP, DIVE, RESURF };
static const Spr *const POSES[] = {&story::duck_awake, &story::duck_tip, &story::duck_awake, &story::duck_awake,
                                   &story::duck_awake, &story::duck_asleep, &story::duck_dive, &story::duck_awake};
static const Spr *const OVL[] = {nullptr, nullptr, &story::duck_o_quack, &story::duck_o_sleepy, nullptr, nullptr,
                                 nullptr, &story::duck_o_resurf};
static const int SHIFT = 15, LIP = 28 + SHIFT, LY = LIP - 51;       // her body's bottom row (51) on the lip
static const int RIM = 40, WY = RIM + 1 - 50, TX0 = 8, TX1 = 120;   // the bath
static const int SPX = 77, SPY = 24 + SHIFT;       // the tap's spout (left, after the shift)
static const int BU = 54, BV = 29;                 // the top of her bill near its tip (canvas): the bubble sits on it
static const Key KEYS[] = {
    {0, AWAKE, PL, 3, LY, HOLD},
    {700, AWAKE, PL, 9, LY, WALK},
    {700, AWAKE, PL, 9, LY, HOLD},
    {T_SOUND, QUACK, PL, 9, LY, HOLD},
    {1160, TIP, PL, 9, LY, HOLD},                  // both feet push off
    {T_CROSS, TIP, PL, 68, LY, GLIDE},             // the bill-first slide
    {T_CROSS, TIP, OFF, 68, LY, HOLD},             // crossing left to right
    {T_BACK, TIP, PR, -4, WY, HOLD},
    {T_NAME, TIP, PR, 16, WY, GLIDE},
    {T_NAME, RESURF, PR, 16, WY, HOLD},            // bobs upright
    {2900, AWAKE, PR, 16, WY, HOLD},
};
static const Actor ACTOR = {POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, TIP, QUACK, 300, 0};
// the bath: side, rolled rim, claw feet (lit, no tilt); drawn after her so it hides her under water
inline void bath(Pen &p) {
  for (int y = RIM + 1; y <= 54; y++) {
    const float k = (float) (y - RIM) / (54 - RIM);
    const int in = ri(3 + 6 * k * k * k), xa = TX0 + in, xb = TX1 - in;
    box(p, xa, y, xb - xa + 1, 1, false);
    box(p, xa, y, 2, 1);
    box(p, xb - 1, y, 2, 1);
  }
  box(p, TX0 + 9, 53, TX1 - TX0 - 17, 2);
  for (int y = RIM + 5; y <= 51; y += 2)
    for (int x = TX0 + 12 + (y & 2); x <= TX1 - 12; x += 4) box(p, x, y, 1, 1);
  box(p, TX0, RIM - 3, TX1 - TX0, 7, false);
  box(p, TX0, RIM - 1, TX1 - TX0, 3);
  for (int k = 0; k < 2; k++) {
    const int fx = k ? TX1 - 16 : TX0 + 16;
    disc(p, fx, 55, 2);
    bar(p, fx, 55, fx + (k ? 3 : -3), FLOOR - 1, 3);
  }
}
// the soap bubble: a ring with a glint, black inside
inline void bubble(Pen &p, int x, int y, int r) {
  disc(p, x, y, r + 1, false);
  stage::ring(p, x, y, r, 1);
  box(p, x - r / 2, y - r / 2, 2, 2);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  if (left) {
    story::plate_at(p, story::duck_L.night, 0, SHIFT);
    story::plate_at(p, story::duck_L.lit, 0, SHIFT);
    jamb(p, true, 10);
    // the tap drips every 1.6 s into the basin
    const int32_t d = t % 1600;
    if (d < 500) box(p, SPX, SPY + 2 + d * 10 / 500, 2, 2);
  } else {
    story::set(p, story::duck_R, true);
    jamb(p, false, 26);
  }
  Fx f;
  // held: she floats high and bobs a pixel
  int pose = -1;
  if (h >= 0) pose = blink(t) ? SLEEPY : AWAKE;
  Placed q = story::place(ACTOR, (uint32_t) t);
  const int bob = (h >= 0 && (h % 1600) < 800) ? -1 : 0;
  if (h >= 0) f.y0 = 0;
  q = act(p, left, t, ACTOR, OVL, f, out, pose);
  (void) bob;
  if (!left) bath(p);
  if (!here(q, left) || out > 0) return;
  if (left) call(p, px_of(q, 56), py_of(q, 28), 1, t, T_SOUND, 220);
  // the bubble rides up on her bill from the name
  if (!left && t >= T_NAME) {
    const float u = sg(t, T_NAME, 500, stage::E_BACK);
    const int r = ri(2 + 5 * u);
    bubble(p, px_of(q, BU), py_of(q, BV) - r - 1, r);          // resting on the top of her bill
    if (q.pose == AWAKE) {                         // her pupil turned up at it
      const int ex = px_of(q, 39), ey = py_of(q, 23);
      disc(p, ex, ey, 2);
      box(p, ex + (q.mir ? -2 : 1), ey - 2, 2, 2, false);
    }
  }
}
}  // namespace duck

// ================================================================ 7 HORSE (right to left)
// Right: the hayrack (pony_R). The shaggy pony steps away from the rack; at the nicker he lifts a forehoof for a
// grand high-stepping trot out to the left. Left: the stable (pony_L) with a tied curtain at the inner edge (code).
// On "The horse" his last hoof comes down beside the curtain; its tassel flies up. Held: the tassel hangs straight
// again; he holds his head high.
namespace horse {
enum Pose : uint8_t { AWAKE = 0, READY, NEIGH, SLEEPY, STEP, ASLEEP, STEP2, DROOP, COCK };
static const Key KEYS[] = {
    {0, AWAKE, PR, 56, DY, HOLD | MIR},
    {700, AWAKE, PR, 46, DY, WALK | MIR},          // steps away from the rack
    {700, AWAKE, PR, 46, DY, HOLD | MIR},
    {T_SOUND, NEIGH, PR, 46, DY, HOLD | MIR},      // the nicker
    {1150, READY, PR, 46, DY, HOLD | MIR},         // a forehoof up
    {T_CROSS, READY, PR, -2, DY, WALK | MIR},      // the high-stepping trot
    {T_CROSS, AWAKE, OFF, 6, DY, HOLD | MIR},      // crossing right to left
    {T_BACK, STEP, PL, 64, DY, HOLD | MIR},
    {T_NAME, AWAKE, PL, 38, DY, WALK | MIR},       // the last hoof down beside the curtain
    {T_NAME, STEP2, PL, 38, DY, HOLD | MIR},
    {2800, AWAKE, PL, 38, DY, HOLD | MIR},
};
static const Actor ACTOR = {story::PONY_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], STEP, STEP2, READY, NEIGH, 170, 0};
// the tied curtain at the inner edge of the left panel: rail, drape gathered by a tie, hem; the tassel hangs from
// the tie at angle a (0 = straight down)
inline void curtain(Pen &p, float a) {
  box(p, 100, 5, 28, 2);                           // the rail
  const int tl = 112, tr = 118, ty = 30;
  tri(p, 102, 7, 127, 7, tr, ty);
  tri(p, 102, 7, tl, ty, tr, ty);
  tri(p, tl, ty, tr, ty, 127, FLOOR - 1);
  tri(p, tl, ty, 106, FLOOR - 1, 127, FLOOR - 1);
  for (int k = 0; k < 3; k++) {
    bar(p, 106 + k * 7, 8, tl + 1 + k * 2, ty - 2, 1, false);
    bar(p, tl + 1 + k * 2, ty + 3, 110 + k * 6, FLOOR - 3, 1, false);
  }
  box(p, tl - 2, ty - 1, tr - tl + 5, 3, false);   // the tie
  box(p, tl - 1, ty, tr - tl + 3, 1);
  const float L = 13, x1 = tl - 1 - L * sinf(a), y1 = ty + 1 + L * cosf(a);
  bar(p, tl - 1, ty + 1, x1, y1, 3, false);
  bar(p, tl - 1, ty + 1, x1, y1, 1);
  disc(p, ri(x1), ri(y1), 4, false);              // the tassel: a fat bob with a fringe
  disc(p, ri(x1), ri(y1), 3);
  box(p, ri(x1) - 2, ri(y1) + 2, 5, 3);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  story::set(p, left ? story::pony_L : story::pony_R, true);
  // the tassel flies up as his last hoof comes down, swings and hangs straight again
  float a = 0;
  if (t >= T_NAME) {
    const float e = (float) (t - T_NAME) / 1000.0f;
    a = 1.5f * expf(-e * 2.2f) * cosf(e * 2 * stage::PI_F / 0.9f);
  }
  if (left) curtain(p, a);
  else jamb(p, false, 36);
  Fx f;
  Breath br = {breath(t), 14, 44, 30, 46};
  if (h >= 0) f.br = &br;
  // the trot: high steps, a little lift on every step
  Placed q = story::place(ACTOR, (uint32_t) t);
  int lift = 0;
  if (out <= 0 && q.vis && t >= 1150 && t < T_CROSS) lift = ((t - 1150) / 170) & 1 ? 0 : 2;
  f.y0 = 0;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  (void) lift;
  q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!here(q, left) || out > 0) return;
  if (!left) call(p, px_of(q, 58), py_of(q, 22), -1, t, T_SOUND, 240);
  // the forelock: flies up with the tassel on the name, then comes down over one eye and stays
  if (left && t >= T_NAME) {
    const float up = t < 3000 ? 1 - sg(t, T_NAME + 150, 350) : 0;
    const float x0 = px_of(q, 43), y0 = py_of(q, 17);
    const float x1 = up > 0 ? px_of(q, 38) : px_of(q, 46), y1 = up > 0 ? py_of(q, 17) - 10 * up : py_of(q, 35);
    bar(p, x0, y0, x1, y1, 6, false);
    bar(p, x0, y0, x1, y1, 3);
    bar(p, x0 + (q.mir ? 2 : -2), y0, x1 + (q.mir ? 3 : -3), y1 - 1, 2);
  }
}
}  // namespace horse

// ================================================================ 8 SHEEP (left to right)
// Left: the barn window (sheep_L) and a low gate at the inner edge (code). Three great scallops of fleece fill the
// space under the window; she baas, bends her knees and shuffles through the low gate compressed (one little
// scallop of wool stays on its latch). Right: the fork of straw (sheep_R). On "The sheep" she springs back to her
// full round shape beside the straw. Held: the fleece rises when she breathes.
namespace sheep {
enum Pose : uint8_t { AWAKE = 0, READY, BLEAT, SLEEPY, STEP, ASLEEP, KNEEL, PRESS };
static const int GX = 106, GTOP = 30;              // the low gate: left post, top bar
static const Key KEYS[] = {
    {0, AWAKE, PL, 28, DY, HOLD},
    {700, AWAKE, PL, 36, DY, WALK},
    {700, AWAKE, PL, 36, DY, HOLD},
    {T_SOUND, BLEAT, PL, 36, DY, HOLD},            // the baa
    {1080, KNEEL, PL, 36, DY, HOLD},               // bends her knees
    {1160, PRESS, PL, 36, DY, HOLD},
    {T_CROSS, PRESS, PL, 64, DY, WALK},            // shuffles under the gate, compressed
    {T_CROSS, PRESS, OFF, 52, DY, HOLD},           // crossing left to right
    {T_BACK, PRESS, PR, 6, DY, HOLD},
    {T_NAME, PRESS, PR, 30, DY, WALK},
    {T_NAME, AWAKE, PR, 30, DY, HOLD},             // springs back round
};
static const Actor ACTOR = {story::SHEEP_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], PRESS, PRESS, READY, BLEAT, 160, 0};
inline void lowgate(Pen &p) {
  box(p, GX - 1, GTOP - 1, 20, 4, false);
  box(p, GX, GTOP, 18, 2);                         // the top bar
  box(p, GX, GTOP, 2, FLOOR - GTOP);               // the post (the wall is the other)
  box(p, GX + 2, GTOP + 4, 3, 3);                  // the latch
}
// a scallop of fleece: three little bumps
// one bold curl of her fleece caught on the latch: a fat white curl (a black spiral in it), hanging from a hook
inline void tuft(Pen &p, int x, int y) {
  disc(p, x, y + 3, 7, false);
  disc(p, x, y + 3, 6);
  disc(p, x - 4, y + 7, 3);
  disc(p, x + 3, y + 8, 3);
  stage::ring(p, x, y + 4, 3, 1);
  box(p, x - 3, y + 4, 4, 1);
  box(p, x, y + 2, 1, 2, false);
  box(p, x + 2, y + 4, 1, 3, false);
  box(p, x - 1, y + 3, 2, 2);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  story::set(p, left ? story::sheep_L : story::sheep_R, true);
  Fx f;
  const Placed q0 = story::place(ACTOR, (uint32_t) t);
  // compressed under the gate; on the name she springs back (stretch, overshoot, round)
  if (out <= 0 && q0.pose == PRESS && t >= 1160) f.sy = 0.66f;
  if (!left && t >= T_NAME && t < T_NAME + 500) {
    const float u = sg(t, T_NAME, 500, stage::E_BACK);
    f.sy = 0.66f + 0.34f * u;
  }
  Breath br = {breath(t, 2.5f), 6, 50, 12, 40};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (left) {
    lowgate(p);
    if (t >= T_CROSS) tuft(p, GX + 4, GTOP + 9);   // the snag on the latch
  }
  if (here(q, left) && out <= 0 && left) call(p, px_of(q, 58), py_of(q, 30), 1, t, T_SOUND, 260);
}
}  // namespace sheep

// ================================================================ 9 RABBIT (right to left)
// Right: the front room (rabbit_R) under the hanging shade. He crouches beside the carrot; one soft hind-foot
// thump starts his hop, and he bounds out left through the arched door. Left: the hutch (rabbit_L). His feet land
// in the straw before his ears have caught up; on "The rabbit" one ear stands straight, a beat later the other.
// Held: he sits tall, one ear still bent at the tip. The carrot rests between his takeoff marks on the right.
namespace rabbit {
enum Pose : uint8_t { AWAKE = 0, READY, HOP_AIR, SLEEPY, STEP, ASLEEP, FLOP, BITE };
static const Spr *const OVL[] = {nullptr, nullptr, nullptr, &story::rabbit_o_sleepy, &story::rabbit_o_step,
                                 nullptr, nullptr, &story::rabbit_o_bite};
static const int LOW = 6, BED = 50 + LOW - 1 - 62; // the left set moved down LOW px; sitting on the mattress
static const int CRX = 32, CRY = FLOOR - 5;        // the carrot on the floor (right), its tip
static const Key KEYS[] = {
    {0, AWAKE, PR, 56, DY, HOLD | MIR},
    {700, AWAKE, PR, 46, DY, WALK | MIR},          // a step into the light
    {700, READY, PR, 46, DY, HOLD | MIR},          // crouches beside the carrot
    {T_SOUND, STEP, PR, 46, DY, HOLD | MIR},       // the thump
    {1080, READY, PR, 46, DY, HOLD | MIR},
    {1160, READY, PR, 46, DY, HOLD | MIR},
    {T_CROSS, AWAKE, PR, -4, DY, HOP | MIR},       // one long bound out through the door
    {T_CROSS, AWAKE, OFF, -4, DY, HOLD | MIR},     // crossing right to left
    {T_BACK, HOP_AIR, PL, 66, -6, HOLD | MIR},
    {2560, AWAKE, PL, 14, BED, HOP | MIR},         // lands in the straw
    {2560, READY, PL, 14, BED, HOLD | MIR},
    {2700, AWAKE, PL, 14, BED, HOLD},              // sits up, turned to the room
};
static const Actor ACTOR = {story::RABBIT_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, HOP_AIR, 240, 7};
// one ear from its root (x, y) at angle a, len px; bent: its tip folded down by bend radians
inline void ear(Pen &p, float x, float y, float a, float len, float bend = 0) {
  const float l1 = bend > 0 ? len * 0.65f : len, dx = cosf(a), dy = sinf(a);
  const float mx = x + dx * l1, my = y + dy * l1;
  bar(p, x, y, mx, my, 8, false);
  if (bend > 0) {
    const float b = a + bend, ex = mx + cosf(b) * len * 0.4f, ey = my + sinf(b) * len * 0.4f;
    bar(p, mx, my, ex, ey, 7, false);
    bar(p, mx, my, ex, ey, 5);
  }
  bar(p, x, y, mx, my, 5);
  bar(p, x + dx * l1 * 0.3f, y + dy * l1 * 0.3f, x + dx * l1 * 0.85f, y + dy * l1 * 0.85f, 1.5f, false);
}
inline void carrot(Pen &p, int x0, int cy, int len, int dir) {
  const int x1 = x0 + dir * len;
  tri(p, x0, cy - 5, x0, cy + 5, x1 + dir, cy, false);
  tri(p, x0, cy - 4, x0, cy + 4, x1, cy, true);
  for (int k = 1; k <= 2; k++) box(p, x0 + dir * len * k / 3, cy - 3 + k, 1, 7 - 2 * k, false);
  for (int k = 0; k < 3; k++) {
    const float a = stage::PI_F + 0.45f + 0.45f * k, l = 7.0f + 2.0f * (k == 1);
    const float ex = x0 + dir * l * cosf(a), ey = cy + l * sinf(a);
    bar(p, x0, cy - 1, ex, ey, 5, false);
    bar(p, x0, cy - 1, ex, ey, 3);
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  if (left) {                                      // the hutch seen 6 px lower: the ears clear the top edge
    story::plate_at(p, story::rabbit_L.night, 0, LOW);
    story::plate_at(p, story::rabbit_L.lit, 0, LOW);
  } else {
    story::set(p, story::rabbit_R, true);
  }
  if (!left) {
    carrot(p, CRX + 18, CRY, 18, -1);
    if (t >= 1160) {                               // the takeoff marks either side of it
      for (int k = 0; k < 2; k++) {
        const int x = k ? CRX + 24 : CRX - 6;
        bar(p, x, FLOOR - 1, x + 2, FLOOR - 4, 1);
        bar(p, x + 3, FLOOR - 1, x + 5, FLOOR - 4, 1);
      }
    }
  }
  if (!left && t >= T_SOUND && t < 1260) {        // the thump: a puff of dust at his hind foot
    const float u = sg(t, T_SOUND, 300, stage::E_OUT);
    for (int k = 0; k < 3; k++) box(p, 92 + ri(u * (4 + 3 * k)), FLOOR - 2 - ri(u * (3 + 2 * (k & 1))), 2, 1);
  }
  Fx f;
  Placed q0 = story::place(ACTOR, (uint32_t) t);
  if (q0.pose == READY && out <= 0) f.sy = 0.86f;
  Breath br = {breath(t), 10, 50, 40, 60};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  const Placed q = act(p, left, t, ACTOR, OVL, f, out, pose);
  if (!here(q, left)) return;
  // the ears (code): up while he sits, streaming back in the bound, catching up after the landing
  const float yk = (q.pose == READY && out <= 0) ? 0.86f : 1.0f;
  const auto X = [&](float c) { return (float) px_of(q, (int) c); };
  const auto Y = [&](float r) { return q.y + 62 - (62 - r) * yk; };
  const auto A = [&](float a) { return q.mir ? stage::PI_F - a : a; };
  const float up = -stage::PI_F / 2, back = stage::PI_F - 0.25f;
  if (q.pose == HOP_AIR) {
    ear(p, X(40), Y(22), A(back + 0.1f), 15);
    ear(p, X(44), Y(21), A(back - 0.1f), 15);
    return;
  }
  float a1 = up - 0.40f, a2 = up - 0.08f;
  float bend2 = 0;
  if (left && out <= 0 && t < 3200) {              // landing: the ears still streaming back, catching up one by one
    const float k1 = sg(t, T_NAME - 80, 200, stage::E_BACK), k2 = sg(t, 2900, 220, stage::E_BACK);
    a1 = back + (up - 0.40f - back) * k1;
    a2 = back - 0.15f + (up - 0.08f - back + 0.15f) * k2;
  }
  if (left && t >= 2900) bend2 = 1.2f;             // the second ear keeps a bent tip
  ear(p, X(38), Y(24), A(a1), 13);
  ear(p, X(43), Y(23), A(a2), 13, bend2);
}
}  // namespace rabbit

// ================================================================ 10 GOAT (left to right)
// Left: the leaf-pattern wallpaper (goat_L). She spots the fattest painted leaf; at the bleat she closes her teeth on
// it and leans back, and walks backwards out to the right with her prize. Right: the straw mound (goat_R). On "The
// goat" the paper unfolds beneath her chin: she has picked an entire square of wallpaper. Held: she stands on the
// mound wearing the leafy bib, beard sticking out below; its matching square is missing on the left.
namespace goat {
enum Pose : uint8_t { AWAKE = 0, READY, BLEAT, SLEEPY, STEP, ASLEEP, KNEEL, MOUTH, BLEAT2 };
static const Spr *const POSES[] = {&story::goat_awake, &story::goat_awake, &story::goat_awake, &story::goat_awake,
                                   &story::goat_awake, &story::goat_asleep, &story::goat_kneel, &story::goat_awake,
                                   &story::goat_awake};
static const Spr *const OVL[] = {nullptr, &story::goat_o_ready, &story::goat_o_bleat, &story::goat_o_sleepy,
                                 &story::goat_o_step, nullptr, nullptr, &story::goat_o_mouth, &story::goat_o_bleat2};
static const int SQX = 40, SQY = 14, SQ = 18;      // the square of paper on the left wall
static const int MU = 56, MV = 24, CHU = 41, CHV = 32;   // her mouth, and the bib's middle under her chin (canvas)
static const Key KEYS[] = {
    {0, AWAKE, PL, 56, DY, HOLD | MIR},
    {700, AWAKE, PL, 44, DY, WALK | MIR},          // to the fat leaf
    {700, AWAKE, PL, 44, DY, HOLD | MIR},
    {T_SOUND, BLEAT, PL, 44, DY, HOLD | MIR},      // the bleat
    {1150, MOUTH, PL, 44, DY, HOLD | MIR},         // teeth on the leaf
    {1250, MOUTH, PL, 48, DY, GLIDE | MIR},        // leans back
    {T_CROSS, AWAKE, PL, 70, DY, BACKUP | MIR},    // backs out to the right with her prize
    {T_CROSS, AWAKE, OFF, 70, DY, HOLD | MIR},     // crossing left to right
    {T_BACK, STEP, PR, -4, DY, HOLD | MIR},
    {3000, AWAKE, PR, 24, DY, BACKUP | MIR},       // onto the mound, still backwards
    {3000, AWAKE, PR, 24, DY, HOLD | MIR},
};
static const Actor ACTOR = {POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, BLEAT, 280, 0};
// the fattest painted leaf on the wall (code, in the middle of the square)
// the bold veined leaf, the same on the wall and on the bib: a fat blade with a point, a stalk, a black midrib
// and three pairs of veins
inline void fatleaf(Pen &p, int x, int y) {
  oval(p, x, y, 6, 4);
  tri(p, x + 5, y - 3, x + 5, y + 3, x + 10, y);
  bar(p, x - 9, y + 3, x - 5, y + 1, 2);
  box(p, x - 4, y, 11, 1, false);
  for (int k = 0; k < 3; k++) {
    const int vx = x - 3 + k * 3;
    box(p, vx + 1, y - 1, 1, 1, false);
    box(p, vx + 2, y - 2, 1, 1, false);
    box(p, vx + 1, y + 1, 1, 1, false);
    box(p, vx + 2, y + 2, 1, 1, false);
  }
}
// the square of paper: SQ x SQ, black (the wallpaper), a ragged white edge, the leaf in the middle and its
// bottom-right corner torn off (a CN px triangle that stays on the wall)
static const int CN = 6;
inline void sheet(Pen &p, int x0, int y0) {
  box(p, x0 - 1, y0 - 1, SQ + 2, SQ + 2, false);
  for (int k = 0; k < SQ; k += 2) {
    box(p, x0 + k, y0 + ((k / 2) & 1), 1, 1);
    box(p, x0 + ((k / 2) & 1), y0 + k, 1, 1);
    if (k < SQ - CN) {
      box(p, x0 + k, y0 + SQ - 1 - ((k / 2) & 1), 1, 1);
      box(p, x0 + SQ - 1 - ((k / 2) & 1), y0 + k, 1, 1);
    }
  }
  fatleaf(p, x0 + 7, y0 + 8);
  for (int k = 0; k <= CN; k++) box(p, x0 + SQ - CN + k, y0 + SQ - 1 - k, CN - k + 1, k + 1, false);   // torn off
  for (int k = 0; k < CN; k++) box(p, x0 + SQ - CN + k, y0 + SQ - 1 - k, 1, 1);                       // its tear
}
// the corner left on the wall: a small white-edged triangle of paper in the hole's bottom-right corner
inline void corner(Pen &p) {
  const int x1 = SQX + SQ - 1, y1 = SQY + SQ - 1;
  box(p, x1 - CN + 1, y1, CN, 1);
  box(p, x1, y1 - CN + 1, 1, CN);
  for (int k = 0; k < CN; k++) box(p, x1 - k, y1 - CN + 1 + k, 1, 1);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  story::set(p, left ? story::goat_L : story::goat_R, true);
  jamb(p, left, 10);
  const bool torn = t >= 1250;
  if (left) {
    if (!torn) {
      box(p, SQX, SQY, SQ, SQ, false);
      fatleaf(p, SQX + 7, SQY + 8);
    } else {
      box(p, SQX, SQY, SQ, SQ, false);             // the missing square: bare wall with a torn edge round it
      for (int k = 0; k < SQ; k += 3) {
        box(p, SQX + k, SQY - 1, 2, 1);
        box(p, SQX + k + 1, SQY + SQ, 2, 1);
        box(p, SQX - 1, SQY + k + 1, 1, 2);
        box(p, SQX + SQ, SQY + k, 1, 2);
      }
      corner(p);                                   // the torn-off corner still on the wall
    }
  }
  Fx f;
  Breath br = {breath(t), 12, 46, 30, 46};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  const Placed q = act(p, left, t, ACTOR, OVL, f, out, pose);
  if (!left) {                                     // the mound's straw over her hooves
    for (int k = 0; k < 9; k++) {
      const float x = 34 + k * 7 + story::hash01(k, 7) * 3, d = (k & 1) ? 1.0f : -1.0f;
      stalk(p, x, FLOOR - 1, x + d * 5, FLOOR - 7 - story::hash01(k, 8) * 3);
    }
  }
  if (!here(q, left) || out > 0) return;
  if (torn) {
    // the square in her teeth: folded small while she carries it; from the name it unfolds and hangs under her
    // chin as a bib
    const float u = left ? 0 : sg(t, T_NAME, 350, stage::E_BACK);
    if (u > 0.5f) {                                // the bib: the very square, hanging under her chin
      const int x0 = px_of(q, CHU) - SQ / 2, y0 = py_of(q, CHV) - 2;
      sheet(p, x0, y0);
      // her beard in front of it, sticking out below
      const int bx = px_of(q, 53), by = py_of(q, 27);
      const int d = q.mir ? -1 : 1, yb = py_of(q, 42);
      bar(p, bx, by, bx + d, yb, 6, false);
      bar(p, bx, by, bx + d, yb - 3, 3);
      bar(p, bx + d, yb - 3, bx + d, yb, 1);       // its tip
    } else {                                       // folded small in her teeth
      const int mx = px_of(q, MU), my = py_of(q, MV), w = 8;
      const int x0 = mx - w / 2, y0 = my - 1;
      box(p, x0 - 1, y0 - 1, w + 2, w + 2, false);
      box(p, x0, y0, w, w);
      bar(p, x0 + 1, y0 + 1, x0 + w - 2, y0 + w - 2, 1, false);
    }
  }
  if (left) call(p, px_of(q, 62), py_of(q, 22), -1, t, T_SOUND, 240);
}
}  // namespace goat

// ================================================================ 3 DINOSAUR (left to right)
// Left: a tall fern (code). The long-neck stands under it; his roar blows one broad leaf off it, ahead of him, and
// he marches after it (the fern keeps the bare stem). Right: a low stone arch (code). On "The dinosaur" he peers
// ahead through the arch; the leaf floats down onto his upturned tail. Held: his eyes slide back towards the leaf.
// Pictures: zoo2_art.h (PixelLab, the same family's eye).
namespace dino {
enum Pose : uint8_t { AWAKE = 0, READY, ROAR, SLEEPY, STEP, ASLEEP };
static const int FX = 48;                          // the fern's stem
static const int EU = 48, EV = 16;                 // the eye on the awake canvas
static const int TU = 8, TV = 40;                  // the top of his tail tip on the awake canvas
static const float PERCH = -1.25f;                 // the perched leaf's angle (up and forward)
static const Key KEYS[] = {
    {0, AWAKE, PL, 26, DY, HOLD},
    {700, AWAKE, PL, 36, DY, WALK},
    {700, AWAKE, PL, 36, DY, HOLD},
    {820, READY, PL, 36, DY, HOLD},                // draws his neck back
    {T_SOUND, ROAR, PL, 36, DY, HOLD},             // the roar
    {1250, AWAKE, PL, 36, DY, HOLD},
    {T_CROSS, AWAKE, PL, 64, DY, WALK},            // marches after the leaf
    {T_CROSS, AWAKE, OFF, 64, DY, HOLD},           // crossing left to right
    {T_BACK, STEP, PR, -3, DY, HOLD},
    {T_NAME, AWAKE, PR, 18, DY, WALK},             // peers ahead through the arch
    {T_NAME, AWAKE, PR, 18, DY, HOLD},
};
static const Actor ACTOR = {story::G2DINO_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, READY, ROAR, 300, 0};
// the fern: a stem curving up and over, broad fronds either side; the blown frond leaves its bare stalk
inline void fern(Pen &p, bool bare) {
  bar(p, FX, FLOOR - 1, FX + 4, 20, 2);
  bar(p, FX + 4, 20, FX + 14, 8, 2);
  for (int k = 0; k < 5; k++) {
    const float y = FLOOR - 10 - k * 8, x = FX + k * 0.8f;
    const float l = 12 - k;
    for (int sd = -1; sd <= 1; sd += 2) {
      if (bare && k == 3 && sd > 0) {              // the bare stalk where the blown leaf was
        bar(p, x, y, x + 10, y - 5, 1);
        continue;
      }
      bar(p, x, y, x + sd * l, y - 6, 4);
      bar(p, x + sd * l * 0.3f, y - 2, x + sd * l * 0.7f, y - 4, 1, false);
    }
  }
}
// the low stone arch on the right: two piers and a round top of blocks
inline void arch(Pen &p) {
  const int cx = 100, top = 26, r = 18;
  for (int k = 0; k <= 8; k++) {
    const float a = stage::PI_F * k / 8;
    const int x = ri(cx - r * cosf(a)), y = ri(top + r - r * sinf(a) * 0.9f);
    rbox(p, x - 3, y - 3, x + 3, y + 3, 1);
    box(p, x - 1, y - 1, 2, 2, false);
  }
  for (int y = top + r; y < FLOOR; y += 7) {
    box(p, cx - r - 3, y, 7, 6);
    box(p, cx + r - 3, y, 7, 6);
    box(p, cx - r - 1, y + 2, 3, 2, false);
    box(p, cx + r - 1, y + 2, 3, 2, false);
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  if (left) fern(p, t >= T_SOUND + 80);
  else arch(p);
  jamb(p, left, 24);
  box(p, 0, FLOOR, story::W, 2);                   // the ground
  Fx f;
  Breath br = {breath(t), 10, 40, 30, 50};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t, 2000) ? SLEEPY : AWAKE;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  // the leaf: blown off the fern by the roar, ahead of him to the inner edge; then floating down on the right onto
  // the tip of his tail
  if (left && t >= T_SOUND + 80 && t < 1400) {
    const float u = sg(t, T_SOUND + 80, 1400 - T_SOUND - 80, stage::E_OUT);
    zoo::leaf(p, FX + 12 + u * 74, 21 - 10 * sinf(u * 3.0f), u * 6, true);
  }
  if (!left && t >= T_BACK && out <= 0 && here(q, false)) {
    const float u = sg(t, T_BACK, 3300 - T_BACK, stage::E_SMOOTH);
    const float tx = px_of(q, TU) + 0.5f, ty = py_of(q, TV);
    if (u < 1) {
      zoo::leaf(p, lerp(40, tx + 3, u) + 6 * sinf(u * 9), lerp(-4, ty - 9, u), lerp(0.4f * sinf(u * 7), PERCH, u), true);
    } else {                                       // perched: the stalk on the tail tip, the blade up in the air
      const float c = cosf(PERCH), sn = sinf(PERCH);
      const float bx = tx + 8 * c, by = ty + 8 * sn;     // the blade starts 8 px up the stalk
      bar(p, bx, by, bx + 9 * c, by + 9 * sn, 9, false);
      bar(p, tx, ty, bx, by, 2);                   // the stalk standing on the tail
      bar(p, bx, by, bx + 5 * c, by + 5 * sn, 7);
      tri(p, ri(bx + 5 * c - 3 * sn), ri(by + 5 * sn + 3 * c), ri(bx + 5 * c + 3 * sn), ri(by + 5 * sn - 3 * c),
          ri(bx + 11 * c), ri(by + 11 * sn));
      bar(p, bx + c, by + sn, bx + 9 * c, by + 9 * sn, 1, false);   // its midrib
    }
  }
  // held: the eyes slide back towards the leaf (the pupil moves to the back of the eye)
  if (here(q, left) && out <= 0 && !left && t >= 4000 && q.pose == AWAKE) {
    const float u = sg(t, 4000, 500);
    const int ex = px_of(q, EU), ey = py_of(q, EV);
    disc(p, ex, ey, 3);
    disc(p, ri(ex + 1 - 3 * u), ey, 1, false);
  }
  if (left && here(q, true)) call(p, px_of(q, 60), py_of(q, 14), 1, t, T_SOUND, 280);
}
}  // namespace dino

// ================================================================ 11 FROG (left to right)
// Left: a flat pond stone (code) on the water. He squats on it; the croak puffs his throat nearly as round as his
// eyes; one belly-first leap. Right: a notched lily pad (code, as the first game's). On "The frog" the pad sinks
// under him and its edges curl up round his toes like a saucer. Held: wide-eyed on the dished pad, throat
// pulsing; two wet footmarks stay on the stone. Pictures: zoo2_art.h.
namespace frog {
enum Pose : uint8_t { AWAKE = 0, READY, LEAP, SLEEPY, LAND, ASLEEP };
static const int WATER = 50, STONE = 45, SY = STONE - 62, PADY = 52, PY = PADY - 1 - 62;
static const int TU = 48, TV = 55, PADX = 54;      // the throat on the awake canvas; the pad's centre
static const int LY = 3 - 19;                      // the leap's canvas y: the top of his head (row 19) at y 3
static const Key KEYS[] = {
    {0, AWAKE, PL, 26, SY, HOLD},
    {700, AWAKE, PL, 34, SY, WALK},
    {700, AWAKE, PL, 34, SY, HOLD},
    {1200, READY, PL, 34, SY, HOLD},               // compresses
    {1300, LEAP, PL, 40, LY, GLIDE},               // the belly-first leap, low (his face stays in frame)
    {T_CROSS, LEAP, PL, 63, LY, GLIDE},
    {T_CROSS, LEAP, OFF, 63, LY, HOLD},            // crossing left to right
    {T_BACK, LEAP, PR, -1, LY, HOLD},
    {T_NAME, LEAP, PR, 10, LY, GLIDE},
    {T_NAME, LAND, PR, 22, PY + 3, HOLD},          // lands wide: the pad sinks
    {3000, AWAKE, PR, 26, PY + 3, HOLD},
};
static const Actor ACTOR = {story::G2FROG_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, LAND, READY, LEAP, 240, 8};
inline void water(Pen &p, int32_t t) {
  for (int x = 0; x < story::W; x += 12) box(p, x + ((t / 400 + x) % 4), WATER + 4 + (x % 24 ? 3 : 0), 6, 1);
  box(p, 0, WATER, story::W, 1);
}
// the lily pad: flat with its notch, or dished (k 0..1): sunk, its rim curled up at both ends
inline void pad(Pen &p, int cx, float k) {
  const int dy = ri(3 * k);
  oval(p, cx, PADY + dy, 21, 4, false);
  oval(p, cx, PADY + dy, 20, 3);
  if (k > 0) {
    bar(p, cx - 20, PADY + dy, cx - 23, PADY + dy - 5 * k, 3);
    bar(p, cx + 20, PADY + dy, cx + 23, PADY + dy - 5 * k, 3);
  } else {
    tri(p, cx + 4, PADY, cx + 14, PADY - 3, cx + 16, PADY, false);   // the notch
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  water(p, t);
  if (left) {
    oval(p, 62, STONE + 5, 33, 7, false);          // the flat stone, black-edged on the water
    oval(p, 62, STONE + 5, 32, 6);
    box(p, 31, STONE + 6, 63, 7, false);           // its foot in the water
    for (int k = 0; k < 5; k++) box(p, 40 + k * 10 + (k & 1) * 3, STONE + 3 + (k & 1), 2, 1, false);
    if (t >= 1300)                                 // two wet footmarks
      for (int k = 0; k < 2; k++) { box(p, 70 + k * 8, STONE + 1, 3, 1, false); box(p, 71 + k * 8, STONE, 1, 1, false); }
  }
  const float dish = left ? 0 : sg(t, T_NAME, 260, stage::E_BACK);
  if (!left) pad(p, PADX, dish);
  jamb(p, left, 30);
  Fx f;
  const int pose = h < 0 ? -1 : blink(t) ? SLEEPY : AWAKE;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!here(q, left) || out > 0) return;
  if (!left && t >= T_NAME) {                      // the pad's curled rim in front of his toes
    const int dy = ri(3 * dish);
    bar(p, PADX - 20, PADY + dy, PADX + 20, PADY + dy, 2);
  }
  // the throat: the croak puffs it nearly as round as his eyes; held, it pulses
  float r = 0;
  if (left && t >= T_SOUND && t < 1200) r = 9.0f * sg(t, T_SOUND, 70) * (1 - sg(t, 1130, 70));
  if (h >= 0) r = 2.5f + 1.5f * sinf(2 * stage::PI_F * (float) (h % 800) / 800.0f);
  if (r > 1 && (q.pose == AWAKE || q.pose == SLEEPY)) {
    const int x = px_of(q, TU), y = py_of(q, TV) - ri(r * 0.3f);
    disc(p, x, y, ri(r) + 1, false);
    disc(p, x, y, ri(r));
    box(p, x - ri(r * 0.5f), y, ri(r), 1, false);
  }
}
}  // namespace frog

// ================================================================ the dispatcher (called by zoo.h)
inline void draw(Pen &zp, uint8_t a, int32_t t, float out) {
  Pen p{zp.it, 0};
  const bool left = zp.ox == 0;
  switch (a) {
    case 0: cow::draw(p, left, t, out); break;
    case 1: chicken::draw(p, left, t, out); break;
    case 2: pig::draw(p, left, t, out); break;
    case 3: dino::draw(p, left, t, out); break;
    case 4: dog::draw(p, left, t, out); break;
    case 5: cat::draw(p, left, t, out); break;
    case 6: duck::draw(p, left, t, out); break;
    case 7: horse::draw(p, left, t, out); break;
    case 8: sheep::draw(p, left, t, out); break;
    case 9: rabbit::draw(p, left, t, out); break;
    case 10: goat::draw(p, left, t, out); break;
    case 11: frog::draw(p, left, t, out); break;
    default: break;
  }
}

}  // namespace game2
}  // namespace zoo
