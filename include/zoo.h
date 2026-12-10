// Animals on the two screens: twelve animals, each with an entrance, one signature move, a held picture and an
// exit, plus a still clue for "Who is it?". Stored pictures: zoo_art.h (made from PixelLab candidates).
//
// Stage coordinates as in stage.h: x grows to the viewer's right, y grows down; the stage is 301 px wide (left
// screen x 0..127, the gap x 128..172, right screen x 173..300); things in the gap are hidden. White on black.
// Time: every motion is computed from the now_ms passed in; one static State; no dynamic allocation.
//
// One turn (show() or reveal(), times from the call):
//   0 .. 800 ms     ENTER_MS: the entrance (rise from below, paddle in, slide in, walk in)
//   800 .. 2400 ms  the signature move: poised until about 960, the effort visible by 1360, the joke landed by
//                   1920, settled by 2400 (MOVE_END_MS); eased, with a little squash or overshoot
//   after 2400 ms   the finished picture, perfectly still (the name is spoken over it from NAME_MS)
//   leave():        EXIT_MS (640) exit from wherever the turn is, then both screens empty until show/clue/off
// clue(): only the named part, at its original size, beside the gap, perfectly still. reveal() starts the turn.
// pads(): the two invitations in the outer top corners (left: the door pad's triangle and a forward arrow; right:
// the star and a curved repeat arrow, or the star and an open eye); drawn on a black backing, the animals keep
// out of those corners (things that slide in from a side are hidden there).
//
// Draw cost: two stamps (64 x 64) through one affine blitter, plus a few discs and bars, per screen per frame.
// Every triangle goes through stage::tri() (ESPHome's own filler can hang on a degenerate triangle).
#pragma once
#include <cmath>
#include <cstdint>
#include "stage.h"
#include "zoo_art.h"

#define ZOO_KEEP __attribute__((noinline))

namespace zoo {

using esphome::display::Display;
using stage::Pen;
using stage::bar;
using stage::box;
using stage::box2;
using stage::bump;
using stage::clampf;
using stage::disc;
using stage::lerp;
using stage::oval;
using stage::rbox;
using stage::ri;
using stage::since;
using stage::tri;
using stage::E_BACK;
using stage::E_IN;
using stage::E_LIN;
using stage::E_OUT;
using stage::E_SMOOTH;

static const int N = 36;                          // 0..11 animals, 12..23 fruits (zoo_fruit.h), 24..35 (zoo_more.h)
static const uint32_t ENTER_MS = 800, EFFORT_MS = 960, MOVE_END_MS = 2400, NAME_MS = 2640, EXIT_MS = 640;
static const uint32_t SETTLED_MS = 4800;          // game2 (things 0..11, zoo2.h): the turn is settled by here, then stays alive
enum Animal : uint8_t { COW = 0, CHICKEN, PIG, DINOSAUR, DOG, CAT, DUCK, HORSE, SHEEP, RABBIT, GOAT, FROG };

static const int SW = stage::SW, RIGHT0 = stage::RIGHT0;
static const int GAP_L = 127, GAP_R = RIGHT0;      // last column of the left screen, first of the right
static const float PI_F = stage::PI_F;
static const int32_t HELD_MS = 2400;              // after this the picture never changes

// ---------------------------------------------------------------- the one state
enum Mode : uint8_t { M_OFF = 0, M_TURN, M_CLUE, M_GONE };
struct State {
  uint8_t mode;
  uint8_t animal;
  bool active;
  bool pads_on, eye;
  bool leaving;
  uint32_t t0;          // turn start (show / reveal)
  uint32_t leave_ms;    // exit start
  int32_t frozen;       // turn time at the exit start (the pose the exit starts from)
};
inline State &st() {
  static State s;
  return s;
}

// ---------------------------------------------------------------- small helpers
inline float sg(int32_t t, int32_t t0, int32_t d, uint8_t e = E_SMOOTH) { return stage::seg(t, t0, d, e); }
// rise from below the sill: px below the resting place (66 at the start, 0 at the end, overshoots a little up)
inline int rise(int32_t t, int32_t t0, int32_t d) { return ri(66 * (1 - sg(t, t0, d, E_BACK))); }
// sink below the sill on the exit: out 0..1 over the part a..b of the exit
inline int fall(float out, float a, float b) {
  if (out <= a) return 0;
  return ri(70 * stage::ease(E_IN, (out - a) / (b - a)));
}
inline float outk(float out, float a, float b, uint8_t e = E_IN) {
  if (out <= a) return 0;
  return stage::ease(e, (out - a) / (b - a));
}
inline esphome::Color col(bool on) { return on ? esphome::display::COLOR_ON : esphome::display::COLOR_OFF; }

// ---------------------------------------------------------------- the stamp blitter
// Draws a window (u0..u1, v0..v1) of a 64 x 64 stamp, turned by ang (radians, clockwise on the screen), scaled by
// sx, sy, mirrored left-right, so that the stamp point (pu, pv) lands on the stage point (x, y). Inverse mapping
// in 16.16 fixed point over the target box, clipped to the screen, to rows ymin..ymax and columns xmin..xmax.
// opaque: inside each row's span (the first to the last white pixel of the stamp row) black pixels are drawn
// black too, so the part covers what is behind it.
struct Blit {
  const uint8_t *art;
  const uint8_t *span;
  int u0 = 0, v0 = 0, u1 = 63, v1 = 63;
  float pu = 32, pv = 32;
  float x = 0, y = 0;
  float ang = 0, sx = 1, sy = 1;
  bool mir = false, opaque = false;
  int ymin = 0, ymax = 63, xmin = -1000, xmax = 10000;
};
inline Blit at(const uint8_t *art, const uint8_t *span, float x, float y) {
  // the stamp with its top-left corner at stage (x, y); the pivot is its centre
  Blit b;
  b.art = art;
  b.span = span;
  b.x = x + 32;
  b.y = y + 32;
  return b;
}
ZOO_KEEP inline void blit(Pen &p, const Blit &b) {
  const float c = cosf(b.ang), s = sinf(b.ang), m = b.mir ? -1.0f : 1.0f;
  // target box: the four corners of the window, forward-mapped
  float lo_x = 1e9f, hi_x = -1e9f, lo_y = 1e9f, hi_y = -1e9f;
  for (int k = 0; k < 4; k++) {
    const float du = ((k & 1 ? b.u1 + 1 : b.u0) - b.pu) * b.sx * m, dv = ((k & 2 ? b.v1 + 1 : b.v0) - b.pv) * b.sy;
    const float X = b.x + c * du - s * dv, Y = b.y + s * du + c * dv;
    lo_x = X < lo_x ? X : lo_x;
    hi_x = X > hi_x ? X : hi_x;
    lo_y = Y < lo_y ? Y : lo_y;
    hi_y = Y > hi_y ? Y : hi_y;
  }
  int x0 = (int) floorf(lo_x) - 1, x1 = (int) ceilf(hi_x) + 1, y0 = (int) floorf(lo_y) - 1, y1 = (int) ceilf(hi_y) + 1;
  if (x0 < p.ox) x0 = p.ox;
  if (x1 > p.ox + SW - 1) x1 = p.ox + SW - 1;
  if (x0 < b.xmin) x0 = b.xmin;
  if (x1 > b.xmax) x1 = b.xmax;
  if (y0 < b.ymin) y0 = b.ymin;
  if (y0 < 0) y0 = 0;
  if (y1 > b.ymax) y1 = b.ymax;
  if (y1 > 63) y1 = 63;
  if (x1 < x0 || y1 < y0) return;
  // u = pu + (c dx + s dy) / (sx m), v = pv + (-s dx + c dy) / sy, dx dy from the pixel centre to (x, y)
  const float ku = 1.0f / (b.sx * m), kv = 1.0f / b.sy;
  const int32_t dux = (int32_t) (c * ku * 65536), dvx = (int32_t) (-s * kv * 65536);
  for (int Y = y0; Y <= y1; Y++) {
    const float dx = x0 + 0.5f - b.x, dy = Y + 0.5f - b.y;
    int32_t u = (int32_t) ((b.pu + (c * dx + s * dy) * ku) * 65536), v = (int32_t) ((b.pv + (-s * dx + c * dy) * kv) * 65536);
    for (int X = x0; X <= x1; X++, u += dux, v += dvx) {
      const int ui = u >> 16, vi = v >> 16;      // arithmetic shift: floor, also below zero
      if (ui < b.u0 || ui > b.u1 || vi < b.v0 || vi > b.v1) continue;
      const bool on = b.art[vi * 8 + (ui >> 3)] & (0x80 >> (ui & 7));
      if (!on) {
        if (!b.opaque) continue;
        const uint8_t a0 = b.span[vi * 2], a1 = b.span[vi * 2 + 1];
        if (ui < a0 || ui > a1) continue;
      }
      p.it.draw_pixel_at(X - p.ox, Y, col(on));
    }
  }
}

// a point of a stamp drawn by blit b: where (u, v) lands on the stage
inline void where(const Blit &b, float u, float v, float &X, float &Y) {
  const float c = cosf(b.ang), s = sinf(b.ang);
  const float du = (u + 0.5f - b.pu) * b.sx * (b.mir ? -1.0f : 1.0f), dv = (v + 0.5f - b.pv) * b.sy;
  X = b.x + c * du - s * dv;
  Y = b.y + s * du + c * dv;
}

// ---------------------------------------------------------------- shared little drawings
// a bar with a black margin m px wide around it (reads over white)
inline void obar(Pen &p, float x0, float y0, float x1, float y1, float w, float m = 2) {
  bar(p, x0, y0, x1, y1, w + 2 * m, false);
  bar(p, x0, y0, x1, y1, w);
}
// a long straight stroke w px thick drawn as one box per column (or row): ESPHome's triangle filler redraws a
// long, nearly flat triangle once per step along it, so a long bar through stage::bar() costs its length squared
ZOO_KEEP inline void lbar(Pen &p, float x0, float y0, float x1, float y1, int w, bool on = true) {
  const float dx = x1 - x0, dy = y1 - y0;
  if (fabsf(dx) >= fabsf(dy)) {
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    const int a = ri(x0), b = ri(x1);
    int lo = a > p.ox ? a : p.ox, hi = b < p.ox + SW - 1 ? b : p.ox + SW - 1;
    for (int x = lo; x <= hi; x++) {
      const float y = b > a ? y0 + (y1 - y0) * (float) (x - a) / (float) (b - a) : y0;
      box(p, x, ri(y - (w - 1) * 0.5f), 1, w, on);
    }
  } else {
    if (y1 < y0) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    const int a = ri(y0), b = ri(y1);
    for (int y = a; y <= b; y++) {
      const float x = b > a ? x0 + (x1 - x0) * (float) (y - a) / (float) (b - a) : x0;
      box(p, ri(x - (w - 1) * 0.5f), y, w, 1, on);
    }
  }
}
// a ring w px thick, with a black inside
inline void hoop(Pen &p, int cx, int cy, int r, int w) {
  disc(p, cx, cy, r);
  disc(p, cx, cy, r - w, false);
}

// ---------------------------------------------------------------- the pad invitations
// left screen, top-left: the door pad's triangle and a forward arrow; right screen, top-right: the star and a
// curved repeat arrow, or the star and an open eye. Each sign is 15 px tall.
ZOO_KEEP inline void draw_pads(Pen &p, bool eye) {
  // black backing so a sign always reads
  box(p, 0, 0, 38, 18, false);
  box(p, 300 - 37, 0, 38, 18, false);
  tri(p, 1, 16, 17, 16, 9, 1);                                 // the triangle, as on the door pad
  box(p, 21, 7, 8, 3);                                         // forward arrow
  tri(p, 28, 1, 28, 15, 36, 8);
  stage::star(p, 291.0f, 9.0f, 8.5f);                          // the star, as on the star pad
  if (eye) {                                                   // open eye: almond, iris, pupil
    oval(p, 272, 8, 9.5f, 7);
    oval(p, 272, 8, 7.5f, 5, false);
    disc(p, 272, 8, 4);
    disc(p, 272, 8, 1, false);
  } else {                                                     // curved repeat arrow: a ring open at the top right,
    hoop(p, 272, 10, 6, 3);                                    // its top end an arrowhead pointing round (clockwise)
    box(p, 273, 1, 8, 9, false);
    tri(p, 272, 0, 272, 9, 280, 4);
  }
}

// ---------------------------------------------------------------- per-animal drawings
// t = time into the turn (0.. ; frozen during the exit), out = exit progress 0..1 (0 = not leaving).
// Each draws the whole stage; things off this screen are clipped by the helpers.

// ---- 0 cow: hindquarters left, forequarters with the front face right; the jaw chews left, right, left taking
// the grass; on the last bite the tail flicks up once; hold the empty mouth.
inline void draw_tail(Pen &p, float rx, float ry, float a, float len) {
  // tail from the root (rx, ry), a = angle from straight down (+ = outward, to the left), tuft at the end
  const float tx = rx - sinf(a) * len, ty = ry + cosf(a) * len;
  bar(p, rx, ry, tx, ty, 3);
  disc(p, ri(tx - sinf(a) * 2), ri(ty + cosf(a) * 2), 3);
}
inline void cow(Pen &p, int32_t t, float out) {
  const int dr = rise(t, 0, 640) + fall(out, 0, 0.8f), df = rise(t, 120, 680) + fall(out, 0, 0.8f);
  const int dt = rise(t, 0, 640) + fall(out, 0.25f, 1.0f);     // the tail tuft goes last
  blit(p, at(ART_COW_REAR, SPAN_COW_REAR, COW_REAR_X, dr));
  // tail: hangs along the rump; flicks up once on the last bite (1700 .. 2200), overshoot, settles
  const float flick = bump(t, 1720, 420), back = sg(t, 2140, 260, E_OUT);
  const float a = 0.5f + 1.8f * flick - 0.12f * bump(t, 2140, 260) * (1 - back);
  draw_tail(p, COW_TAIL_X + 3, COW_TAIL_Y - 3 + dt, a, 24);
  blit(p, at(ART_COW_FRONT, SPAN_COW_FRONT, COW_FRONT_X, df));
  // jaw: a chin under the muzzle, shifting left, right, left (one bite each, 320 ms)
  const float jx = -3 * bump(t, 960, 320) + 3 * bump(t, 1280, 320) - 3 * bump(t, 1600, 320);
  const int mx = COW_MUZZLE_X + ri(jx), my = COW_MUZZLE_Y + df;
  rbox(p, mx - 9, my + 2, mx + 9, my + 7, 3);
  // grass: a blade from the mouth corner, sideways and out; each bite takes a third of it
  float g = 18;
  g -= 6 * sg(t, 1120, 160) + 6 * sg(t, 1440, 160) + 6 * sg(t, 1760, 160);
  if (g > 0.5f) {
    const int gx = mx + 7, gy = my + 4;
    bar(p, gx, gy, gx + g, gy - g * 0.35f, 3);
    if (g > 4) tri(p, ri(gx + g - 1), ri(gy - g * 0.35f - 4), ri(gx + g + 4), ri(gy - g * 0.35f - 3), ri(gx + g), ri(gy - g * 0.35f + 1));
  }
}

// ---- 1 chicken: a laying hen on the left facing left, a straw nest just inside the right screen. She pecks, her
// bottom tips up, an egg drops and rolls under the post into the nest. Hold hen and egg.
static const int NEST_X = 200, NEST_Y = 53;
inline void egg(Pen &p, float x, float y, float turn) {
  oval(p, ri(x), ri(y), 5, 7);
  disc(p, ri(x + 2.0f * cosf(turn)), ri(y + 3.0f * sinf(turn)), 2, false);   // one broad dark patch, turns as it rolls
}
// the lower half of an oval (a bowl), rows y .. y + ry
inline void bowl(Pen &p, int cx, int y, float rx, int ry) {
  for (int d = 0; d <= ry; d++) {
    const float k = 1 - (float) (d * d) / (float) ((ry + 1) * (ry + 1));
    const int hw = ri(rx * sqrtf(k));
    box(p, cx - hw, y + d, 2 * hw + 1, 1);
  }
}
inline void nest(Pen &p, int dy) {
  // a shallow bowl of straw with straws sticking out at the rim
  const int y = NEST_Y - 3 + dy;
  box(p, NEST_X - 18, y - 1, 37, 1, false);                    // a black line above the rim (the egg sits behind it)
  bowl(p, NEST_X, y, 17, 6);
  bar(p, NEST_X - 15, y, NEST_X - 21, y - 4, 3);
  bar(p, NEST_X + 15, y, NEST_X + 21, y - 5, 3);
  bar(p, NEST_X - 9, y + 2, NEST_X - 5, y + 5, 2, false);         // straw
  bar(p, NEST_X + 1, y + 2, NEST_X + 5, y + 5, 2, false);
}
inline void chicken(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 700) + fall(out, 0, 1.0f);
  const int dn = rise(t, 200, 600) + fall(out, 0.15f, 1.0f);
  // the body tips forward about the front foot (bottom up), the head pecks about the neck
  const float tip = -0.32f * sg(t, 1240, 220, E_OUT) * (1 - sg(t, 1560, 400, E_BACK));
  const float peck = -0.55f * bump(t, 960, 300);
  Blit body = at(ART_HEN_BODY, SPAN_HEN_BODY, HEN_X, dy);
  body.pu = HEN_FOOT_U1;
  body.pv = HEN_BELLY_V;
  body.x = HEN_X + HEN_FOOT_U1;
  body.y = HEN_BELLY_V + dy;
  body.ang = tip;
  // legs (under the body, they do not tip)
  for (int k = 0; k < 2; k++) {
    const int lx = HEN_X + (k ? HEN_FOOT_U2 : HEN_FOOT_U1);
    bar(p, lx, HEN_BELLY_V - 2 + dy, lx, 55 + dy, 3);
    bar(p, lx - 3, 56 + dy, lx + 2, 56 + dy, 3);
  }
  blit(p, body);
  float nx, ny;
  where(body, HEN_NECK_U, HEN_NECK_V, nx, ny);
  Blit head = body;
  head.art = ART_HEN_HEAD;
  head.span = SPAN_HEN_HEAD;
  head.pu = HEN_NECK_U;
  head.pv = HEN_NECK_V;
  head.x = nx;
  head.y = ny;
  head.ang = tip + peck;
  head.opaque = true;
  blit(p, head);
  nest(p, dn);
  // the egg: drops from under the tail at 1400, bounces once, rolls under the post into the nest, rocks
  if (t >= 1400) {
    float rx, ry;
    where(body, HEN_RUMP_U, HEN_RUMP_V, rx, ry);
    float x, y, turn = 0;
    const float fy = 50 + dn;
    if (t < 1600) {
      const float k = sg(t, 1400, 200, E_IN);
      x = rx;
      y = lerp(ry + 2, fy, k);
    } else {
      const float k = sg(t, 1600, 560, E_SMOOTH);
      x = lerp(rx, NEST_X, k);
      y = fy - 3 * bump(t, 1600, 160);
      turn = (x - rx) / 5.0f;
      y += 0;
    }
    if (t > 2160) {                                            // settles in the nest: rocks once
      x = NEST_X + 1.5f * bump(t, 2160, 240);
      turn = (NEST_X - rx) / 5.0f;
    }
    y = t >= 1600 ? lerp(fy, NEST_Y - 8 + dn, sg(t, 2000, 200)) - 3 * bump(t, 1600, 160) : y;
    egg(p, x, y, turn);
    if (t >= 2000) nest(p, dn);                                // in front of the egg once it is in
  }
}

// ---- 2 pig: curly tail left, front face right; one enormous sniff: the snout grows from 18 to 30 px wide,
// covers the little mouth, then shrinks back to show the smile.
inline void snout(Pen &p, int cx, int cy, float w, float h) {
  oval(p, cx, cy, w / 2 + 2, h / 2 + 2, false);
  oval(p, cx, cy, w / 2, h / 2);
  const float nx = w * 0.2f, rw = w * 0.1f + 0.6f, rh = h * 0.22f + 0.6f;
  oval(p, ri(cx - nx), cy, rw, rh, false);
  oval(p, ri(cx + nx), cy, rw, rh, false);
}
inline void pig(Pen &p, int32_t t, float out) {
  const int dr = rise(t, 0, 560) + fall(out, 0.1f, 1.0f), df = rise(t, 240, 560) + fall(out, 0, 0.6f);
  blit(p, at(ART_PIG_REAR, SPAN_PIG_REAR, PIG_REAR_X, dr));
  // the sniff: in (slow, 960 .. 1440), held with a quiver, out with a little overshoot (1760 .. 2240)
  const float grow = sg(t, 960, 480, E_OUT) * (1 - sg(t, 1760, 480, E_BACK));
  const int lift = ri(2 * grow);
  blit(p, at(ART_PIG_FRONT, SPAN_PIG_FRONT, PIG_FRONT_X, df - lift));
  const float quiver = (t > 1440 && t < 1760) ? 1.0f * ((t / 80) & 1) : 0;
  snout(p, PIG_SNOUT_X, PIG_SNOUT_Y + df - lift, 18 + 12 * grow + quiver, 12 + 8 * grow);
}

// ---- 3 dinosaur: body and upturned tail left (stamp); on the right the chest, two stout front legs, one long
// smooth neck curving up and forward and the head turned back to face left (towards its own tail), all drawn by
// code so they stay smooth at every angle. A leaf on the nose; one small sneeze (neck tips back, snaps forward)
// sends it along an arc through the gap onto the tail tip; held: the head turned down, looking at it.
inline void leaf(Pen &p, float x, float y, float a, bool rim = false) {
  // a broad leaf: a fat body with a pointed tip and a short stalk; rim: a black margin first (reads over white)
  const float c = cosf(a), s = sinf(a);
  if (rim) bar(p, x - 4 * c, y - 4 * s, x + 6 * c, y + 6 * s, 11, false);
  bar(p, x - 3 * c, y - 3 * s, x + 2 * c, y + 2 * s, 7);
  tri(p, ri(x + 2 * c - 3 * s), ri(y + 2 * s + 3 * c), ri(x + 2 * c + 3 * s), ri(y + 2 * s - 3 * c), ri(x + 8 * c), ri(y + 8 * s));
  bar(p, x - 4 * c, y - 4 * s, x - 8 * c, y - 8 * s, 2);
}
static const int DN_BX = 182, DN_BY = 35;          // the neck's base, inside the chest
// The neck is a quadratic curve from the base out to the right and up to the back of the head, turned by `bend`
// about the base (+ = clockwise: the head goes back, to the right). The head points along `look` (0 = left,
// + = snout up). Geometry only: the end of the neck (ex, ey), the snout direction (dx, dy).
static const float DN_P1X = 34, DN_P1Y = 1, DN_P2X = 30, DN_P2Y = -19;
inline void dino_geom(float bx, float by, float bend, float look, float &ex, float &ey, float &dx, float &dy) {
  const float c = cosf(bend), s = sinf(bend);
  ex = bx + c * DN_P2X - s * DN_P2Y;
  ey = by + s * DN_P2X + c * DN_P2Y;
  const float hd = PI_F + look;
  dx = cosf(hd);
  dy = sinf(hd);
}
// the nose tip, where the leaf sits
inline void dino_nose(float bx, float by, float bend, float look, float &nx, float &ny) {
  float ex, ey, dx, dy;
  dino_geom(bx, by, bend, look, ex, ey, dx, dy);
  nx = ex + 17 * dx;
  ny = ey - 1 + 17 * dy - 5;
}
ZOO_KEEP inline void dino_neck(Pen &p, float bx, float by, float bend, float look, bool chest) {
  const float c = cosf(bend), s = sinf(bend);
  float ex, ey, dx, dy;
  dino_geom(bx, by, bend, look, ex, ey, dx, dy);
  const float hx = ex - 1, hy = ey - 1;                // the cranium, just over the neck's end
  for (int pass = 0; pass < 2; pass++) {             // pass 0: a black margin round neck and head; pass 1: white
    const bool on = pass == 1;
    const int g = on ? 0 : 2;
    for (int k = 0; k <= 18; k++) {                  // discs along the curve: 9 px thick at the base, 7 at the top
      const float u = k / 18.0f, a1 = 2 * u * (1 - u), a2 = u * u;
      const float lx = a1 * DN_P1X + a2 * DN_P2X, ly = a1 * DN_P1Y + a2 * DN_P2Y;
      if (!on && (k < 5 && chest)) continue;         // no margin where the neck leaves the chest
      disc(p, ri(bx + c * lx - s * ly), ri(by + s * lx + c * ly), (u < 0.5f ? 4 : 3) + g, on);
    }
    // head: a round cranium and a blunt rounded snout pointing along (dx, dy): 22 px long, 13 px tall
    disc(p, ri(hx), ri(hy), 6 + g, on);
    bar(p, hx, hy + 1, hx + 10 * dx, hy + 10 * dy + 1, 11 + 2 * g, on);
    disc(p, ri(hx + 10 * dx), ri(hy + 10 * dy + 1), 5 + g, on);
  }
  // the eye (standard: dot r 3 with a 2 x 2 glint), the smiling mouth line, a nostril
  const int ex2 = ri(hx + 2 * dx), ey2 = ri(hy - 1 + 2 * dy);
  disc(p, ex2, ey2, 3, false);
  box(p, ex2, ey2 - 1, 2, 2);
  const float mx = hx + 7 * dx, my = hy + 7 * dy + 4;      // a short smile curling up at the back
  bar(p, mx, my, mx + 5 * dx, my + 5 * dy, 2, false);
  bar(p, mx, my, mx - 2 * dx, my - 2 * dy - 2, 2, false);
  disc(p, ri(hx + 13 * dx), ri(hy + 13 * dy - 1), 1, false);
}
inline void dino_front(Pen &p, int dy, float bend, float look) {
  // chest coming out from behind the post (matches the body's back and belly at the gap), two stout legs
  rbox(p, 174, 38 + dy, 183, 56 + dy, 3);
  rbox(p, 187, 40 + dy, 196, 56 + dy, 3);
  box(p, 184, 42 + dy, 3, 15, false);
  oval(p, 166, 32 + dy, 26, 13);
  dino_neck(p, DN_BX, DN_BY + dy, bend, look, true);
  disc(p, 177, 27 + dy, 2, false);                       // one back spot, as on the body
}
inline void dinosaur(Pen &p, int32_t t, float out) {
  // the whole animal rises together (and sinks together), the neck straightening a little as it moves
  const int d = rise(t, 0, 720) + fall(out, 0, 1.0f);
  const float moving = clampf(d / 66.0f, 0, 1);
  blit(p, at(ART_DINO_BODY, SPAN_DINO_BODY, DINO_REAR_X, d));
  // bend: breath in tips the neck back (960 .. 1300), the sneeze snaps it forward (1300 .. 1400), it eases back;
  // look: the head tips up on the breath and turns down to look at the leaf on its tail (1900 .. 2300)
  float bend = 0.14f * sg(t, 960, 340) - 0.24f * sg(t, 1300, 100, E_OUT) + 0.10f * sg(t, 1400, 300);
  bend -= 0.2f * moving;
  const float look = 0.15f * sg(t, 960, 340) - 0.15f * sg(t, 1300, 100, E_OUT) - 0.45f * sg(t, 1900, 400, E_BACK);
  dino_front(p, d, bend, look);
  // the leaf: balanced on the nose, then along an arc to the tail tip (1360 .. 1900), a little bounce, still
  if (t < 1360) {
    float nx, ny;
    dino_nose(DN_BX, DN_BY + d, bend, look, nx, ny);
    leaf(p, nx + 1, ny + 2, PI_F + 0.9f - 0.3f * sg(t, 960, 340), true);
  } else {
    const float k = sg(t, 1360, 540, E_SMOOTH);
    float sx, sy;                                    // where the nose was when it sneezed
    dino_nose(DN_BX, DN_BY, -0.10f, 0, sx, sy);
    const float tx = DINO_TAIL_X, ty = DINO_TAIL_Y - 5 + d;
    const float x = lerp(sx, tx, k), y = lerp(sy, ty, k) - 6 * 4 * k * (1 - k) - 2 * bump(t, 1900, 200);
    leaf(p, x, y, PI_F + 0.4f + 2 * PI_F * k, true);
  }
}

// ---- 4 dog: head and forepaws left, rump and tail right; one play bow: forepaws slide forward, the chin drops
// nearly onto them, the bottom stays high; held for four frames, then up again.
inline void dog(Pen &p, int32_t t, float out) {
  const int dfr = rise(t, 0, 640) + fall(out, 0, 0.6f), dre = rise(t, 160, 640) + fall(out, 0.35f, 1.0f);
  const float bow = sg(t, 960, 400, E_OUT) * (1 - sg(t, 1680, 520, E_BACK));
  const int chest = ri(9 * bow);
  const float slide = 12 * sg(t, 960, 320, E_OUT) * (1 - sg(t, 1680, 480, E_BACK));
  // rump: up a little in the bow, the tail wags once at the bottom of the bow
  Blit r = at(ART_DOG_REAR, SPAN_DOG_REAR, DOG_REAR_X, dre - ri(2 * bow));
  r.ang = -0.05f * bump(t, 1360, 320);
  blit(p, r);
  // forelegs and paws, from the chest down and forward
  for (int k = 0; k < 2; k++) {
    const float lx = DOG_FRONT_X + 34 + 10 * k, px = lx - 4 - slide;
    const int py = DOG_PAW_Y - 3 + dfr;
    bar(p, lx, 40 + chest + dfr, px + 2, py, 6);
    rbox(p, ri(px - 4), py - 2, ri(px + 5), py + 3, 2);
    box(p, ri(px - 2), py + 1, 1, 2, false);
  }
  Blit f = at(ART_DOG_FRONT, SPAN_DOG_FRONT, DOG_FRONT_X, dfr);
  f.pu = 56;
  f.pv = 30;
  f.x = DOG_FRONT_X + 56;
  f.y = 30 + dfr + chest;
  f.ang = -0.10f * bow;
  f.opaque = true;
  blit(p, f);
}

// ---- 5 cat: a ball of wool on the left with a strand under the post; the cat slides in from the right, puts a
// paw on the strand, one tug, and the ball spins across the gap into its paws. Hold the hug.
static const int BALL_R = 9, BALL_Y = 56 - BALL_R;
inline void ball(Pen &p, float x, float spin) {
  disc(p, ri(x), BALL_Y, BALL_R);
  for (int k = -1; k <= 1; k += 2) {                           // two wound strands, turning with the ball
    const float c = cosf(spin), s = sinf(spin), o = 3.5f * k;
    bar(p, x + 5 * c - o * s, BALL_Y + 5 * s + o * c, x - 5 * c - o * s, BALL_Y - 5 * s + o * c, 2, false);
  }
}
inline void cat(Pen &p, int32_t t, float out) {
  const float slide_in = 1 - sg(t, 0, 760, E_OUT);
  const float lean = 4 * sg(t, 1200, 160, E_OUT) * (1 - sg(t, 1440, 400, E_BACK));
  const float gone = 130 * outk(out, 0, 1.0f);
  const float cx = CAT_X + 104 * slide_in + lean + gone;
  const float k = sg(t, 1360, 560, E_SMOOTH);                  // the ball's trip
  const float bx = lerp(70, CAT_X + 4, k) + gone;
  const float spin = -(bx - 70) / BALL_R;
  // the strand: from the ball along the floor to the cat's paw (or its end, before the paw comes)
  const float pawx = CAT_X + 4 + lean + gone, end_x = t < 960 ? CAT_X + 2 : pawx;
  if (k < 0.98f) lbar(p, bx + BALL_R - 2, 54, end_x, 54, 3);
  blit(p, at(ART_CAT, SPAN_CAT, cx, 0));
  ball(p, bx, spin);
  // the paw: reaches down to the strand's end (960 .. 1200), holds through the tug, then hugs the ball
  const float sx = cx + CAT_PAW_U, sy = CAT_PAW_V;
  const float reach = sg(t, 960, 240, E_OUT);
  if (t >= 900 && reach > 0) {
    float tx = lerp(sx - 2, pawx, reach), ty = lerp(sy + 4, 53, reach);
    if (k > 0.85f) {                                           // hug: the paw comes over the top of the ball
      const float h = sg(t, 1840, 240, E_BACK);
      tx = lerp(tx, bx + 2, h);
      ty = lerp(ty, BALL_Y - 4, h);
    }
    obar(p, sx, sy, tx, ty, 5, 1.5f);
  }
}

// ---- 6 duck: paddles in from the outer left, stops a bill-length from the gap; the waterline at y 47 runs onto
// the right screen. It dips head first until only its bottom and two feet stick up; one broad ripple on the
// right while its head is under; it rights itself.
inline void duck(Pen &p, int32_t t, float out) {
  const float in = 1 - sg(t, 0, 780, E_OUT);
  const float back = outk(out, 0, 1.0f);
  const float x = DUCK_X - 92 * in - 120 * back;
  const float bob = (in > 0.02f || back > 0.02f) ? 1.0f * sinf(t * 0.04f) : 0;
  const float dip = 2.35f * sg(t, 960, 380, E_BACK) * (1 - sg(t, 1880, 480, E_BACK));
  Blit d = at(ART_DUCK, SPAN_DUCK, x, bob);
  d.pu = DUCK_PIV_U;                                           // turns about the middle of its body, so the round
  d.pv = DUCK_PIV_V;                                           // bottom comes up high when it is head down
  d.x = x + DUCK_PIV_U;
  d.y = DUCK_PIV_V + bob;
  d.ang = dip;
  d.mir = out > 0;                                             // paddles back left on the exit
  d.ymax = DUCK_WATER_Y - 1;
  blit(p, d);
  // feet: two webbed feet sticking up while tipped (paddling)
  if (dip > 1.6f) {
    for (int k = 0; k < 2; k++) {
      float fx, fy;
      where(d, 22 + 10 * k, 52, fx, fy);
      if (fy > DUCK_WATER_Y - 2) continue;
      const float w = sinf(t * 0.03f + k * 2.0f) * 2;
      tri(p, ri(fx - 4 + w), ri(fy - 7), ri(fx + 4 + w), ri(fy - 7), ri(fx), ri(fy + 1));
    }
  }
  // water: a line 3 px thick across both screens
  box(p, 0, DUCK_WATER_Y, 301, 3);
  // one broad ripple on the right while the head is under (1400 .. 1900)
  if (t > 1380 && t < 2000) {
    const float k = sg(t, 1380, 560, E_OUT);
    const int cx = 222, rx = ri(4 + 20 * k), ry = ri(2 + 5 * k);
    if (k < 0.97f) {
      oval(p, cx, DUCK_WATER_Y, rx, ry);
      oval(p, cx, DUCK_WATER_Y, rx - 4, ry - 3 > 0 ? ry - 3 : 0, false);
      box(p, 173, DUCK_WATER_Y, 128, 3);
      box(p, 173, DUCK_WATER_Y + 3, 128, 6, false);
    }
  }
}

// ---- 7 horse: hindquarters left, head, chest and mane right, one foreleg drawn free in front of the chest. It
// bends that knee, holds the hoof high, then stamps once: two fat flecks of dust jump and settle.
inline void horse(Pen &p, int32_t t, float out) {
  const int dr = rise(t, 0, 640) + fall(out, 0, 0.7f), df = rise(t, 160, 640) + fall(out, 0.3f, 1.0f);
  blit(p, at(ART_HORSE_REAR, SPAN_HORSE_REAR, HORSE_REAR_X, dr));
  const float lift = sg(t, 960, 400, E_OUT) * (1 - sg(t, 1680, 100, E_IN));
  const int dip = ri(1.5f * bump(t, 1780, 200));
  blit(p, at(ART_HORSE_FRONT, SPAN_HORSE_FRONT, HORSE_FRONT_X, df + dip));
  // forelegs: the standing one, then the lifting one (upper leg swings forward, the knee bends)
  const float hy = HORSE_HIP_V + df + dip;
  for (int k = 0; k < 2; k++) {
    const float hx = HORSE_FRONT_X + (k ? HORSE_LEG2_U : HORSE_LEG1_U) + 3;
    const float a1 = k ? -1.0f * lift : 0, a2 = k ? 1.7f * lift : 0;   // radians from straight down; - = forward
    const float kx = hx - sinf(a1) * 8, ky = hy + cosf(a1) * 8;
    const float fx = kx - sinf(a1 + a2) * 7, fy = ky + cosf(a1 + a2) * 7;
    bar(p, hx, hy - 2, kx, ky, 6);
    bar(p, kx, ky, fx, fy, 5);
    disc(p, ri(kx), ri(ky), 3);
    rbox(p, ri(fx - 4), ri(fy), ri(fx + 4), ri(fy + 3), 1);      // the hoof
    box(p, ri(fx - 4), ri(fy) - 1, 9, 1, false);
  }
  // dust: two fat flecks jump from the planted hoof (1780 .. 2240) and settle on the ground
  if (t >= 1780 && out == 0) {
    const float k = sg(t, 1780, 460, E_LIN);
    const float fx = HORSE_FRONT_X + HORSE_LEG2_U + 3;
    for (int s = -1; s <= 1; s += 2) {
      const float x = fx + s * (6 + 8 * stage::ease(E_OUT, k)), y = 55 - 9 * 4 * k * (1 - k);
      disc(p, ri(x), ri(y), 2);
    }
  }
}

// ---- 8 sheep: fleece across the post, dark face and front feet left, round rump and back feet right. It pulls
// its head and all four feet into the wool, a cushion for four frames; the face pops out first, then the feet.
inline void sheep(Pen &p, int32_t t, float out) {
  const int dfr = rise(t, 0, 640) + fall(out, 0.3f, 1.0f), dre = rise(t, 80, 640) + fall(out, 0.3f, 1.0f);
  const float face_in = sg(t, 960, 400, E_IN) * (1 - sg(t, 1680, 260, E_BACK));
  float legs = sg(t, 1000, 360, E_IN) * (1 - sg(t, 1880, 320, E_BACK));
  legs = legs > outk(out, 0, 0.4f, E_SMOOTH) ? legs : outk(out, 0, 0.4f, E_SMOOTH);
  const int lh = ri(10 * (1 - legs));                         // leg length below the wool
  static const int LX[4] = {SHEEP_FRONT_X + 40, SHEEP_FRONT_X + 54, SHEEP_REAR_X + 6, SHEEP_REAR_X + 20};
  for (int k = 0; k < 4; k++) {
    const int dy = k < 2 ? dfr : dre;
    if (lh > 0) rbox(p, LX[k], SHEEP_LEG_Y - 3 + dy, LX[k] + 4, SHEEP_LEG_Y - 1 + lh + dy, 1);
  }
  Blit face = at(ART_SHEEP_FRONT, SPAN_SHEEP_FRONT, SHEEP_FRONT_X + 18 * face_in, dfr);
  face.u1 = SHEEP_FACE_U1;
  face.opaque = true;
  blit(p, face);
  Blit wool = at(ART_SHEEP_FRONT, SPAN_SHEEP_FRONT, SHEEP_FRONT_X, dfr);
  wool.u0 = SHEEP_FACE_U1 + 1;
  wool.opaque = true;
  blit(p, wool);
  blit(p, at(ART_SHEEP_REAR, SPAN_SHEEP_REAR, SHEEP_REAR_X, dre));
}

// ---- 9 rabbit: two long ears come up on the left, then the round front-facing rabbit; a carrot top across the
// gap. Peekaboo: the ears fold forward over its eyes, hold, and stand up again.
static const int RABBIT_GROUND = 55;
inline void ear(Pen &p, float bx, float by, float lean, float fold, bool bent) {
  // fold 0: up; 1: folded down over the face (the ear swings through toward the viewer, so it foreshortens)
  const float L = 21, c = cosf(fold * PI_F);
  const float tx = bx + sinf(lean) * L * (0.4f + 0.6f * fabsf(c)), ty = by - L * c;
  obar(p, bx, by, tx, ty, 7, 1.5f);
  if (fabsf(c) > 0.5f) bar(p, bx + (tx - bx) * 0.25f, by + (ty - by) * 0.25f, bx + (tx - bx) * 0.75f, by + (ty - by) * 0.75f, 2, false);
  if (bent && c > 0.3f) {                                      // one ear bent at the tip, folding outward
    const float s = lean > 0 ? 1.0f : -1.0f;
    bar(p, tx - (tx - bx) * 0.2f, ty - (ty - by) * 0.2f, tx + s * 6, ty + 3, 6, false);
    obar(p, tx - (tx - bx) * 0.18f, ty - (ty - by) * 0.18f, tx + s * 6, ty + 3, 6, 0);
  }
}
inline void carrot(Pen &p, int dy) {
  const int cx = 236, gy = RABBIT_GROUND + dy;
  bar(p, cx, gy - 2, cx - 7, gy - 15, 3);
  bar(p, cx, gy - 2, cx, gy - 18, 3);
  bar(p, cx, gy - 2, cx + 7, gy - 15, 3);
  rbox(p, cx - 5, gy - 3, cx + 5, gy + 1, 2);                  // the top of the carrot, just out of the ground
  box(p, cx - 22, gy + 2, 45, 3);                              // the garden bed's edge
}
inline void rabbit(Pen &p, int32_t t, float out) {
  const int de = rise(t, 0, 420) + fall(out, 0.2f, 1.0f);      // the ears come first, and go last
  const int db = rise(t, 260, 540) + fall(out, 0, 0.7f);
  const int body_dy = db > de ? db : de;
  const float fold = sg(t, 960, 340, E_SMOOTH) * (1 - sg(t, 1700, 340, E_BACK));
  Blit r = at(ART_RABBIT, SPAN_RABBIT, RABBIT_X, db);
  r.ymax = RABBIT_GROUND - 1;
  // the ears behind the head while up, in front of the face while folded
  const float bx1 = RABBIT_X + RABBIT_EAR1_U, bx2 = RABBIT_X + RABBIT_EAR2_U;
  const float by = RABBIT_EAR_V + (fold > 0.5f ? body_dy : de);
  if (fold <= 0.5f) {
    ear(p, bx1, by, -0.25f, fold, false);
    ear(p, bx2, by, 0.25f, fold, true);
  }
  blit(p, r);
  if (fold > 0.5f) {
    ear(p, bx1, by, -0.25f, fold, false);
    ear(p, bx2, by, 0.25f, fold, true);
  }
  // the burrow rim under the rabbit, and the carrot top across the gap
  rbox(p, RABBIT_X + 6, RABBIT_GROUND, RABBIT_X + 58, RABBIT_GROUND + 3, 1);
  carrot(p, rise(t, 300, 500) + fall(out, 0, 1.0f));
}

// ---- 10 goat: a branch grows from the left behind the post, its leafy tip sticks out on the right. The goat walks
// in from the right, bites the tip, leans back in one tug: the branch bends, springs back bare, and the goat wears
// a leafy moustache. Backs out with its prize.
static const int BR_Y = 24;
inline void leaves(Pen &p, float x, float y) {
  // a cluster of three broad leaves
  leaf(p, x, y, -0.5f);
  leaf(p, x + 1, y + 1, 0.6f);
  leaf(p, x - 1, y, 2.6f);
}
inline void goat(Pen &p, int32_t t, float out) {
  const float walk = 1 - sg(t, 0, 760, E_OUT);
  const float lean_f = 3 * bump(t, 960, 300);                  // reaches forward to bite
  const float tug = sg(t, 1200, 300, E_OUT) * (1 - sg(t, 1500, 420, E_BACK));
  const float gone = 130 * outk(out, 0, 1.0f);
  const float gx = GOAT_X + 120 * walk - lean_f + gone;
  const float step = walk > 0.02f || out > 0 ? (float) (((t + (int32_t) (out * 1000)) / 120) & 1) : 0;
  Blit g = at(ART_GOAT, SPAN_GOAT, gx, -step);
  g.pu = 50;
  g.pv = 58;
  g.x = gx + 50;
  g.y = 58 - step;
  g.ang = -0.22f * tug;                                        // rocks back on its heels (head up and back)
  float mx, my;
  where(g, GOAT_MOUTH_U, GOAT_MOUTH_V, mx, my);
  // the branch: from the far left to the tip; bitten (1100 ..) its tip follows the mouth; snaps at 1500 and
  // springs back bare with a damped wobble
  const bool snapped = t >= 1500;
  float tipx = 190, tipy = BR_Y + 1;
  if (t >= 1100 && !snapped) {
    tipx = mx;
    tipy = my;
  }
  float wob = 0;
  if (snapped && t < 2300) wob = 5 * sinf((t - 1500) * 0.025f) * (1 - sg(t, 1500, 800, E_OUT));
  const float pull = snapped ? 0 : clampf(tipx - 190, 0, 20);   // how far the goat drags the tip to the right
  const float midx = 90 + pull, midy = BR_Y + 3 + wob * 0.6f + (snapped ? 0 : (tipy - BR_Y) * 0.4f) + 0.4f * pull;
  lbar(p, 40, BR_Y - 4, midx, midy, 4);
  lbar(p, midx, midy, snapped ? 184 : tipx, snapped ? BR_Y + 1 + wob : tipy, 3);
  leaves(p, 62, BR_Y - 8);
  leaves(p, 100, BR_Y - 4 + wob * 0.6f);
  if (!snapped) leaves(p, tipx, tipy);
  blit(p, g);
  if (snapped) {                                               // the leafy moustache
    where(g, GOAT_MOUTH_U, GOAT_MOUTH_V, mx, my);
    leaves(p, mx - 6, my + 1);
  }
}

// ---- 11 frog: a lily pad on each side (centred at x 100 and 200); the frog pulls itself onto the left pad,
// crouches, one belly-first hop whose top is in the gap (the whole frog disappears), lands flat on the right pad
// (which gives by 4 px) and plumps up again.
static const int PAD_Y = 54;
inline void pad(Pen &p, int cx, int dy) {
  oval(p, cx, PAD_Y + dy, 19, 3);
  tri(p, cx + 4, PAD_Y + dy, cx + 14, PAD_Y - 4 + dy, cx + 16, PAD_Y + dy, false);   // the notch
}
inline void frog(Pen &p, int32_t t, float out) {
  const int dpad = rise(t, 0, 500) + fall(out, 0.6f, 1.0f);
  // the hop: 1180 .. 1720; x eases to the gap's middle, stays there 100 ms (hidden), eases to the right pad
  float cx = 100, by = 52;
  float sx = 1, sy = 1;
  const float crouch = sg(t, 960, 220, E_OUT) * (1 - sg(t, 1180, 60, E_LIN));
  sy -= 0.2f * crouch;
  sx += 0.08f * crouch;
  int give = 0;
  if (t >= 1180) {
    const float k1 = sg(t, 1180, 240, E_IN), k2 = sg(t, 1520, 200, E_OUT);
    cx = t < 1420 ? lerp(100, 150, k1) : (t < 1520 ? 150 : lerp(150, 200, k2));
    const float u = clampf((t - 1180) / 540.0f, 0, 1);
    by = 52 - 34 * 4 * u * (1 - u);
    if (t < 1720) {                                            // stretched in the air
      sy = 1.18f;
      sx = 0.88f;
    } else {                                                   // lands flat, the pad gives, plumps up
      const float flat = 1 - sg(t, 1720, 520, E_BACK);
      sy = 1 - 0.3f * flat;
      sx = 1 + 0.16f * flat;
      give = ri(4 * (1 - sg(t, 1720, 300, E_BACK)) * (t < 2020 ? 1 : 0) + 4 * bump(t, 1720, 160));
      give = give > 4 ? 4 : give;
    }
  }
  const int fdy = t < 960 ? rise(t, 0, 760) / 2 : 0;
  const int slip = fall(out, 0, 0.7f);
  Blit f = at(ART_FROG, SPAN_FROG, 0, 0);
  f.pu = 32;
  f.pv = FROG_BOT_V + 1;
  f.x = cx;
  f.y = by + give + fdy + slip;
  f.sx = sx;
  f.sy = sy;
  f.ymax = (t >= 1180 && t < 1720) ? 63 : PAD_Y - 2 + give;   // behind the pad's front edge when on a pad
  // takeoff legs: two long legs pushing down from the bottom (1180 .. 1300)
  if (t >= 1180 && t < 1320) {
    for (int s = -1; s <= 1; s += 2) bar(p, cx + s * 8, by + fdy, cx + s * 12, by + 10 + fdy, 4);
  }
  blit(p, f);
  pad(p, 100, dpad);
  pad(p, 200, dpad + give);
}

// ---------------------------------------------------------------- clue
// The named part, at its original size, beside the gap. Stamp windows are moved so their inner edge sits 2 px
// from the gap; the pig's snout and the rabbit's ears are drawn by code. k = 1 shown, toward 0 it slides into
// the gap (leave() from a clue).
struct ClueWin {
  const uint8_t *art;
  const uint8_t *span;
  uint8_t u0, v0, u1, v1;
  bool right;           // on the right screen (else the left)
};
inline bool clue_win(uint8_t a, ClueWin &w) {
  switch (a) {
    case COW: w = {ART_COW_FRONT, SPAN_COW_FRONT, 18, 0, 32, 21, true}; return true;
    case CHICKEN: w = {ART_HEN_HEAD, SPAN_HEN_HEAD, 0, 0, 30, 20, false}; return true;
    case DOG: w = {ART_DOG_FRONT, SPAN_DOG_FRONT, 10, 8, 34, 36, false}; return true;
    case CAT: w = {ART_CAT, SPAN_CAT, 14, 0, 44, 14, true}; return true;
    case DUCK: w = {ART_DUCK, SPAN_DUCK, 30, 4, 60, 30, false}; return true;
    case HORSE: w = {ART_HORSE_FRONT, SPAN_HORSE_FRONT, 0, 0, 40, 22, true}; return true;
    case SHEEP: w = {ART_SHEEP_FRONT, SPAN_SHEEP_FRONT, 34, 0, 63, 22, false}; return true;
    case GOAT: w = {ART_GOAT, SPAN_GOAT, 4, 2, 32, 40, true}; return true;
    case FROG: w = {ART_FROG, SPAN_FROG, 12, (uint8_t) (FROG_TOP_V - 2), 52, (uint8_t) (FROG_TOP_V + 12), false}; return true;
    default: return false;
  }
}
inline void fruit_draw(Pen &p, uint8_t a, int32_t t, float out);   // zoo_fruit.h (included at the end)
namespace game2 {                                 // things 0..11 on the picture engine: zoo2.h (included at the end)
static const uint8_t N2 = 12;
inline void draw(Pen &p, uint8_t a, int32_t t, float out);
inline int32_t clock(int32_t t);
inline uint32_t keep(uint32_t t0, int32_t t);
}  // namespace game2
namespace game3 {                                 // things 24, 25, 28, 29 on the picture engine: zoo3.h (at the end)
inline bool mine(uint8_t a) { return a == 24 || a == 25 || a == 28 || a == 29; }
inline void draw(Pen &p, uint8_t a, int32_t t, float out);
}  // namespace game3
// the things drawn alive on the picture engine (game2's clock: settled by SETTLED_MS, then a held loop)
inline bool alive(uint8_t a) { return a < game2::N2 || game3::mine(a); }
inline void fruit_clue(Pen &p, uint8_t a, float k);
ZOO_KEEP inline void draw_clue(Pen &p, uint8_t a, float k) {
  if (a > FROG) { fruit_clue(p, a, k); return; }
  const float in = 40 * (1 - k);                               // slides toward the gap as k goes to 0
  if (a == PIG) {
    snout(p, ri(GAP_R + 13 - in), 30, 18, 12);
    return;
  }
  if (a == DINOSAUR) {                                         // the little head on its long curved neck
    dino_neck(p, GAP_R + 6 - in, 60, -0.5f, 0.1f, false);   // the neck rising steeply from below the edge
    return;
  }
  if (a == RABBIT) {
    ear(p, GAP_L - 18 + in, 40, -0.25f, 0, false);
    ear(p, GAP_L - 7 + in, 40, 0.25f, 0, true);
    return;
  }
  ClueWin w;
  if (!clue_win(a, w)) return;
  // the window keeps its height on the screen as in the full picture
  const int x = w.right ? GAP_R + 2 - w.u0 : GAP_L - 2 - w.u1;
  Blit b = at(w.art, w.span, x + (w.right ? -in : in), 0);
  b.u0 = w.u0;
  b.v0 = w.v0;
  b.u1 = w.u1;
  b.v1 = w.v1;
  if (w.right) b.xmin = GAP_R;
  else b.xmax = GAP_L;
  blit(p, b);
}

// ---------------------------------------------------------------- the interface
inline void show(uint8_t animal, uint32_t now_ms) {
  State &S = st();
  S.animal = animal < N ? animal : 0;
  S.mode = M_TURN;
  S.active = true;
  S.leaving = false;
  S.t0 = now_ms;
}
inline void clue(uint8_t animal, uint32_t now_ms) {
  if (alive(animal)) { show(animal, now_ms); return; }       // game2/3 have no guessing: the animal itself
  State &S = st();
  S.animal = animal < N ? animal : 0;
  S.mode = M_CLUE;
  S.active = true;
  S.leaving = false;
  S.t0 = now_ms;
}
inline void reveal(uint32_t now_ms) { show(st().animal, now_ms); }
inline void leave(uint32_t now_ms) {
  State &S = st();
  if (S.mode != M_TURN && S.mode != M_CLUE) return;
  if (S.leaving) return;
  int32_t t = since(now_ms, S.t0);
  S.frozen = t < 0 ? 0 : (alive(S.animal) ? game2::clock(t) : (t > HELD_MS ? HELD_MS : t));
  S.leaving = true;
  S.leave_ms = now_ms;
}
inline void pads(bool on, bool eye) {
  st().pads_on = on;
  st().eye = eye;
}
inline void off() {
  State &S = st();
  S.mode = M_OFF;
  S.active = false;
  S.leaving = false;
  S.pads_on = false;
}
inline bool active() { return st().active; }

ZOO_KEEP inline void draw_animal(Pen &p, uint8_t a, int32_t t, float out) {
  if (a < game2::N2) { game2::draw(p, a, t, out); return; }
  if (game3::mine(a)) { game3::draw(p, a, t, out); return; }
  switch (a) {
    case COW: cow(p, t, out); break;
    case CHICKEN: chicken(p, t, out); break;
    case PIG: pig(p, t, out); break;
    case DINOSAUR: dinosaur(p, t, out); break;
    case DOG: dog(p, t, out); break;
    case CAT: cat(p, t, out); break;
    case DUCK: duck(p, t, out); break;
    case HORSE: horse(p, t, out); break;
    case SHEEP: sheep(p, t, out); break;
    case RABBIT: rabbit(p, t, out); break;
    case GOAT: goat(p, t, out); break;
    case FROG: frog(p, t, out); break;
    default: fruit_draw(p, a, t, out); break;
  }
}

// one screen; left = the viewer's left screen
inline void draw(Display &it, bool left, uint32_t now_ms) {
  State &S = st();
  if (!S.active) return;
  Pen p{it, left ? 0 : RIGHT0};
  // the turn's clock: past the held picture nothing changes, so its start is moved along with the clock (a picture
  // held across the millis() wrap, or for days, stays exactly the same)
  if (S.mode == M_TURN && !S.leaving) {
    const int32_t t = since(now_ms, S.t0);
    if (alive(S.animal)) S.t0 = game2::keep(S.t0, t);   // whole loops of the living held picture
    else if (t > 10 * HELD_MS) S.t0 = now_ms - 10 * HELD_MS;
  }
  float out = 0;
  if (S.leaving) {
    const int32_t lt = since(now_ms, S.leave_ms);
    if (lt >= (int32_t) EXIT_MS) {
      S.leaving = false;
      S.mode = M_GONE;
    } else {
      out = lt <= 0 ? 0.001f : (float) lt / EXIT_MS;
    }
  }
  if (S.mode == M_TURN) {
    int32_t t = S.leaving ? S.frozen : since(now_ms, S.t0);
    if (t < 0) t = 0;
    if (alive(S.animal)) t = game2::clock(t);
    else if (t > HELD_MS) t = HELD_MS;
    draw_animal(p, S.animal, t, out);
  } else if (S.mode == M_CLUE) {
    draw_clue(p, S.animal, 1 - out);
  }
  if (S.pads_on) draw_pads(p, S.eye);
}

}  // namespace zoo

#include "zoo2.h"       // things 0..11 (game2, 2026-12-06 night): the picture engine and its animal drawings
#include "zoo_fruit.h"
#include "zoo3.h"       // things 24, 25, 28, 29 (game3, 2026-12-06 night): lion, elephant, owl, fish
