// Six more animals and six more fruits on the two screens: things 24 to 35 of the things game (zoo.h), each with an
// entrance, one signature move, a held picture and an exit, plus a still clue for "Guess". As before, zoo.h keeps
// the state, the pad signs and the clock; zoo_fruit.h hands things 24 to 35 to more_draw() and more_clue() here.
// Stored pictures: zoo_more_art.h.
//
// Included at the end of zoo_fruit.h, so every helper of zoo.h, zoo_fruit.h and stage.h is at hand. Stage
// coordinates as in zoo.h: left screen x 0..127, the gap 128..172 (hidden), right screen 173..300. t = time into
// the turn in ms (0 .. 2400, frozen during the exit), out = exit progress 0..1 (0 = not leaving). Every motion is
// computed from t and out; no state of its own; no dynamic allocation. Every triangle goes through stage::tri()
// (through bar(), or directly). The animals have big eyes; the fruits have no faces. In every held picture the
// whole animal or fruit stands 48 to 60 px along its longest side on one screen.
#pragma once
#include "zoo_more_art.h"

namespace zoo {

enum More : uint8_t { LION = 24, ELEPHANT, MONKEY, BEE, OWL, FISH, PEACH, PLUM, RASPBERRY, MANGO, COCONUT, AVOCADO };

// ---------------------------------------------------------------- small helpers
inline float mo_cl(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
// a filled quadrilateral (corners in order) as two triangles
inline void mo_quad(Pen &p, float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, bool on = true) {
  tri(p, ri(ax), ri(ay), ri(bx), ri(by), ri(cx), ri(cy), on);
  tri(p, ri(ax), ri(ay), ri(cx), ri(cy), ri(dx), ri(dy), on);
}
// a square of side s centred at (x, y), turned by a
inline void mo_square(Pen &p, float x, float y, float s, float a, bool on = true) {
  const float c = cosf(a) * s / 2, d = sinf(a) * s / 2;
  mo_quad(p, x - c + d, y - d - c, x + c + d, y + d - c, x + c - d, y + d + c, x - c - d, y - d + c, on);
}
// a short arc of a circle as a chain of bars (roar waves, ripples)
inline void mo_arc(Pen &p, float cx, float cy, float r, float a0, float a1, int w, int n = 5) {
  float px = 0, py = 0;
  for (int i = 0; i <= n; i++) {
    const float a = a0 + (a1 - a0) * (float) i / (float) n, x = cx + r * cosf(a), y = cy + r * sinf(a);
    if (i) bar(p, px, py, x, y, (float) w);
    px = x;
    py = y;
  }
}
// a soap bubble: a white ring with a glint
inline void mo_bubble(Pen &p, float x, float y, int r) {
  disc(p, ri(x), ri(y), r);
  disc(p, ri(x), ri(y), r - 2, false);
  box(p, ri(x) + r / 3, ri(y) - r / 2, 2, 2);
}

// ---------------------------------------------------------------- 24 lion
// A seated lion on the left; an open umbrella on the right, its dome tipped toward him. He plants his paws, lifts
// his chest and gives one low roar; the waves cross the gap and the canopy blows inside out. The handle stays put.
static const int LI_X = 50;                                   // the lion stamp's left edge
static const int UM_X = 220, UM_BASE = 58, UM_LEN = 28, UM_W = 28;
// the umbrella: the shaft from the handle (UM_X, base) up at angle a (0 upright, - leaning left), the canopy round
// the hub with depth h (+ a dome hanging down from the hub, - inside out, its tips up)
inline void umbrella(Pen &p, int base, float a, float h, float flap) {
  const float sa = sinf(a), ca = cosf(a);
  const float hx = UM_X + sa * UM_LEN, hy = base - ca * UM_LEN;
  // local (u along the canopy, w down the shaft) to stage
  auto X = [&](float u, float w) { return hx + ca * u - sa * w; };
  auto Y = [&](float u, float w) { return hy + sa * u + ca * w; };
  lbar(p, UM_X, base, hx, hy, 3);
  curve(p, UM_X, base - 2, UM_X - 1, base + 6, UM_X + 8, base + 3, 4, 5);          // the J of the handle
  bar(p, X(0, 0), Y(0, 0), X(0, -5), Y(0, -5), 3);                                 // the tip above the hub
  const int N = 8;
  for (int i = 0; i < N; i++) {
    const float u0 = -1 + 2.0f * i / N, u1 = -1 + 2.0f * (i + 1) / N;
    const float f0 = flap * sinf(i * 1.7f), f1 = flap * sinf((i + 1) * 1.7f);
    const float w0 = h * u0 * u0 + f0, w1 = h * u1 * u1 + f1;
    // the panel between the curve and the rim chord (w = h): a dome below, a bowl above when inside out
    mo_quad(p, X(u0 * UM_W, w0), Y(u0 * UM_W, w0), X(u1 * UM_W, w1), Y(u1 * UM_W, w1), X(u1 * UM_W, h), Y(u1 * UM_W, h),
            X(u0 * UM_W, h), Y(u0 * UM_W, h));
    bar(p, X(u0 * UM_W, w0), Y(u0 * UM_W, w0), X(u1 * UM_W, w1), Y(u1 * UM_W, w1), 3);
  }
  // the ribs: black lines from the hub to the rim (inside the canopy), and black notches along the rim
  for (int s = -1; s <= 1; s += 2) {
    const float u = 0.5f * s * UM_W;
    lbar(p, X(0, h > 0 ? 3 : -3), Y(0, h > 0 ? 3 : -3), X(u, h * 0.82f), Y(u, h * 0.82f), 2, false);
  }
  if (h > 5)
    for (int k = -2; k <= 2; k++) disc(p, ri(X(k * 0.5f * UM_W, h)), ri(Y(k * 0.5f * UM_W, h)), 2, false);
  if (h < -5) {                                                   // inside out: the cloth sags between the spokes,
    for (int k = -3; k <= 3; k += 2) {                            // the spokes poke out past it
      const float u = k * UM_W / 4.0f;
      disc(p, ri(X(u, h - 2)), ri(Y(u, h - 2)), 3, false);
    }
    for (int k = -4; k <= 4; k += 2) {
      const float u = k * UM_W / 4.0f, w = h * (u / UM_W) * (u / UM_W);
      lbar(p, X(0, -2), Y(0, -2), X(u, h + 1), Y(u, h + 1), 2, false);
      bar(p, X(u, w < h + 2 ? h : h), Y(u, h), X(u * 1.12f, h - 4), Y(u * 1.12f, h - 4), 3);
    }
  }
}
inline void lion(Pen &p, int32_t t, float out) {
  const int dl = rise(t, 0, 700) + fall(out, 0, 0.9f), du = rise(t, 120, 680) + fall(out, 0.1f, 1);
  // plant (a small crouch), then the chest lifts and the roar; settles
  const float crouch = 0.04f * bump(t, 960, 240);
  const float chest = 0.07f * sg(t, 1120, 300, E_OUT) * (1 - sg(t, 1860, 380, E_SMOOTH));
  const float sy = 1 - crouch + chest;
  Blit b = pv(ART_M_LION, SPAN_M_LION, 32, 63, LI_X + 32, 63 + dl, 0, 1 + crouch * 0.5f, sy);
  blit(p, b);
  // the roar: the jaw drops (1360 .. 1800), a dark open mouth under the nose
  const float jaw = sg(t, 1320, 120, E_OUT) * (1 - sg(t, 1780, 200, E_IN));
  if (jaw > 0.05f) {
    float mx, my;
    where(b, MLION_MOUTH_X, MLION_MOUTH_Y, mx, my);
    oval(p, ri(mx), ri(my + 3 * jaw), 6.5f, 1 + 5 * jaw, false);
    oval(p, ri(mx), ri(my + 5 * jaw), 3.5f, 2 * jaw, true);               // the tongue
  }
  // the waves: three arcs from his mouth across the gap to the canopy (1380 .. 1760)
  for (int k = 0; k < 3; k++) {
    const float u = sg(t, 1380 + 120 * k, 460, E_LIN);
    if (u <= 0 || u >= 1) continue;
    const float x = lerp(LI_X + 62, UM_X - 30, u), r = 16 + 8 * u;
    mo_arc(p, x - r, 34 + dl, r, -1.0f, 1.0f, 3, 7);
  }
  // the canopy: a dome tipped toward him; shudders as the waves arrive, blows inside out with a bounce
  const float shud = 2.5f * wob(t, 1600, 320, 3);
  float h = 14 - 28 * sg(t, 1680, 260, E_BACK);
  if (t >= 1940) h = -14 + 1.5f * wob(t, 1940, 400, 1.5f);
  const float a = -0.14f + 0.10f * bump(t, 1660, 300);
  umbrella(p, UM_BASE + du, a, h, shud);
}

// ---------------------------------------------------------------- 25 elephant
// A long plank across the post (its pivot hidden in the gap). The elephant stands on the left end, a peanut lies on
// the right tip. It shifts onto three feet, lifts one broad forefoot and stamps: the plank flips and the peanut
// sails back across the gap into the curled trunk.
static const int EL_X = 18, PK_PX = 150, PK_Y = 59;          // the elephant stamp's left edge; the plank's pivot, top
inline float plank_y(float x, float phi) { return PK_Y + (PK_PX - x) * phi; }
inline void peanut(Pen &p, float x, float y, float a) {
  const float c = cosf(a), s = sinf(a);
  disc(p, ri(x - c * 4), ri(y - s * 4), 5);
  disc(p, ri(x + c * 4), ri(y + s * 4), 5);
  disc(p, ri(x - s * 5.5f), ri(y + c * 5.5f), 2, false);                  // the waist
  disc(p, ri(x + s * 5.5f), ri(y - c * 5.5f), 2, false);
}
inline void elephant(Pen &p, int32_t t, float out) {
  const int dy = fall(out, 0, 0.9f);
  const float in = 150 * (1 - sg(t, 0, 760, E_OUT));                     // walks in from the left
  const float step = (t < 800) ? 2 * fabsf(sinf((float) t * 0.012f)) * (1 - sg(t, 600, 200)) : 0;
  // the stamp at 1360 flips the plank (left end down), with a judder
  const float phi = 0.055f * sg(t, 1360, 120, E_IN) - 0.012f * wob(t, 1480, 400, 1.5f) * (t >= 1480 ? 1 : 0);
  const float ex = EL_X - in, fy = plank_y(ex + 30, phi) - 1;              // the feet line under the elephant
  // the plank: from the left end to the right tip, 4 px, a black line under it
  const float y0 = plank_y(10, phi) + dy, y1 = plank_y(292, phi) + dy;
  lbar(p, 10, y0, 292, y1, 4);
  // the shift: leans back a little onto three feet (960 .. 1300), straight again on the stamp
  const float lean = -0.06f * sg(t, 960, 300) * (1 - sg(t, 1360, 100, E_IN));
  Blit b = pv(ART_M_ELEPHANT, SPAN_M_ELEPHANT, 9, 63, ex + 9, fy + dy - step, lean);
  // the near foreleg: lifted forward (960 .. 1300) and stamped down (1360)
  float lx, ly;
  where(b, MELEPH_LEG_X, MELEPH_LEG_Y, lx, ly);
  const float lift = sg(t, 960, 340, E_OUT) * (1 - sg(t, 1300, 70, E_IN));
  const float la = -0.75f * lift;                                         // swung forward and up
  const float fx = lx - sinf(la) * MELEPH_LEG_L, fyy = ly + cosf(la) * MELEPH_LEG_L - 1 * lift;
  blit(p, b);
  const float kx = lx + (fx - lx) * 0.3f, ky = ly + (fyy - ly) * 0.3f;
  bar(p, kx, ky, fx, fyy, MELEPH_LEG_W + 4, false);
  bar(p, lx, ly - 6, fx, fyy, MELEPH_LEG_W);
  // the peanut: on the right tip, flung up (1420), across the gap, into the trunk's cup (1880), a little bob
  float cx, cy;
  where(b, MELEPH_CUP_X, MELEPH_CUP_Y, cx, cy);
  float px = 276, py = plank_y(276, phi) - 6 + dy, pa = 0;
  if (t < 800) py += rise(t, 200, 600);
  if (t >= 1420) {
    const float u = sg(t, 1420, 460, E_LIN);
    const float sx0 = 276, sy0 = plank_y(276, 0.055f) - 6;
    px = lerp(sx0, cx, u);
    py = lerp(sy0, cy - 6, u) - 36 * sinf(PI_F * u);
    pa = 6.0f * u;
    if (t >= 1880) {
      px = cx;
      py = cy - 6 + 2 * bump(t, 1880, 200);
      pa = 0;
    }
  }
  peanut(p, px, py, pa);
}

// ---------------------------------------------------------------- 26 monkey
// A monkey hangs by one hand from a vine on the left; a banana lies on a stump on the right. Knees tucked, it swings
// through the gap reaching for lunch; the hand sails past, the trailing tail hooks the banana as both feet land on
// the stump. Held: the empty palm up, the banana high in the curl of the tail.
static const float MK_PX = 112, MK_PY = -56, MK_L = 76;      // the vine's pivot (above the screen), its length
static const int ST_X = 222, ST_TOP = 57;                    // the stump's centre and top
inline void stump(Pen &p, int x, int y) {
  // a short log stump: the cut top an oval with a ring, bark lines, roots spreading at the foot
  box(p, x - 19, y, 39, 64 - y);
  tri(p, x - 19, y + 2, x - 19, 64, x - 27, 64);
  tri(p, x + 19, y + 2, x + 19, 64, x + 27, 64);
  oval(p, x, y, 19, 3);
  oval(p, x, y, 13, 1.5f, false);
  box(p, x - 10, y + 5, 2, 4, false);
  box(p, x + 9, y + 5, 2, 4, false);
}
inline void banana_s(Pen &p, float x, float y, float a) {
  // a banana: a thick crescent of discs along angle a (bowed toward +90 degrees from it), a black edge round it so
  // it stands apart from the tail, its stalk at the a end
  const float c = cosf(a), s = sinf(a);
  for (int pass = 0; pass < 2; pass++) {
    for (int i = -4; i <= 4; i++) {
      const float k = (float) i / 4, bow = 6 * (1 - k * k);
      const int r = i == -4 || i == 4 ? 2 : (i == -3 || i == 3 ? 3 : 4);
      disc(p, ri(x + c * 3.2f * i - s * bow), ri(y + s * 3.2f * i + c * bow), pass ? r : r + 2, pass == 1);
    }
    bar(p, x + c * 13, y + s * 13, x + c * 17 + s, y + s * 17 - c, pass ? 3 : 7, pass == 1);
  }
}
// the tail from its root: a curve through (cx, cy) to (ex, ey), then a hook turning round a point 6 px away
// (curl 0 a loose end, 1 hooked most of the way round); (hx, hy) gets the hook's centre (where a banana hangs)
inline void monkey_tail(Pen &p, float bx, float by, float cx, float cy, float ex, float ey, float curl, float &hx,
                        float &hy, float turn = -1) {
  curve(p, bx, by, cx, cy, ex, ey, 4, 8);
  float dx = ex - cx, dy = ey - cy;
  const float l = sqrtf(dx * dx + dy * dy) + 0.001f;
  dx /= l;
  dy /= l;
  const float r = 6;
  hx = ex - turn * r * dy;                                       // the hook's centre: to the left (turn -1) or right
  hy = ey + turn * r * dx;
  const float a0 = atan2f(ey - hy, ex - hx);
  float px = ex, py = ey;
  for (int i = 1; i <= 6; i++) {
    const float a = a0 + turn * curl * 1.6f * PI_F * (float) i / 6;
    const float x = hx + r * cosf(a), y = hy + r * sinf(a);
    bar(p, px, py, x, y, 4);
    px = x;
    py = y;
  }
}
inline void monkey(Pen &p, int32_t t, float out) {
  const int dv = lower(t, 0, 700) - ri(70 * outk(out, 0, 1));            // the vine (and the monkey on it)
  const int ds = rise(t, 120, 680) + fall(out, 0, 0.9f);                  // the stump (and the banana)
  // the swing: wind back, then forward; let go at 1340
  float s = -0.33f - 0.12f * sg(t, 900, 260, E_OUT);
  if (t >= 1160) s = lerp(-0.45f, 0.62f, sg(t, 1160, 300, E_IN));
  const float hang = -0.54f;                                              // the stamp turned so the body hangs under the hand
  float hx, hy, ang, sy = 1;
  const float rx = MK_PX + MK_L * sinf(0.5f), ry = MK_PY + MK_L * cosf(0.5f);   // where the hand lets go
  const float lx = ST_X + (MMONKEY_HAND_X - 28), ly = ST_TOP - (MMONKEY_FEET_Y - MMONKEY_HAND_Y);   // the hand on landing
  bool held = true;
  if (t < 1340) {
    hx = MK_PX + MK_L * sinf(s);
    hy = MK_PY + MK_L * cosf(s) + dv;
    ang = hang - s * 0.8f;
    sy = 1 - 0.08f * sg(t, 960, 300) ;                                    // knees tucked
  } else {
    held = false;
    const float u = sg(t, 1340, 400, E_LIN);
    hx = lerp(rx, lx, u);
    hy = lerp(ry, ly, u) - 16 * sinf(PI_F * u);
    ang = lerp(hang - 0.5f * 0.8f, 0, sg(t, 1340, 360, E_SMOOTH));
    sy = lerp(0.92f, 1, u);
    if (t >= 1740) {                                                      // landed: a squash, settles
      hx = lx;
      hy = ly + 3 * bump(t, 1740, 220) + ds;
      ang = 0;
      sy = 1 - 0.06f * bump(t, 1740, 220);
    }
    hy -= ri(70 * outk(out, 0, 1));
  }
  // the vine: hanging from above to the hand, or swinging back empty once it is let go
  float vs = s;
  if (!held) vs = 0.5f - 0.85f * sg(t, 1340, 500, E_OUT) + 0.08f * wob(t, 1840, 500, 1.0f);
  const float vx = MK_PX + MK_L * sinf(vs), vy = MK_PY + MK_L * cosf(vs) + dv;
  lbar(p, MK_PX, MK_PY + dv, held ? hx : vx, held ? hy - 2 : vy, 3);
  if (!held) disc(p, ri(vx), ri(vy), 3);
  stump(p, ST_X, ST_TOP + ds);
  // the banana: on the stump, then hooked up by the tail (1760 .. 2000)
  Blit b = pv(ART_M_MONKEY, SPAN_M_MONKEY, MMONKEY_HAND_X, MMONKEY_HAND_Y, hx, hy, ang, 1, sy);
  float tx, ty;
  where(b, MMONKEY_TAIL_X, MMONKEY_TAIL_Y, tx, ty);
  const float hook = sg(t, 1760, 260, E_BACK);
  float ex, ey, cxx, cyy, curl;
  if (t < 1700) {                                                         // trailing: down and back
    ex = tx - 6 - 10 * cosf(ang);
    ey = ty + 16;
    cxx = tx + 4;
    cyy = ty + 14;
    curl = 0.4f;
  } else {
    ex = lerp(ST_X + 24, ST_X + 30, hook);
    ey = lerp(ST_TOP - 6 + ds, 30, hook);
    cxx = lerp(tx + 18, tx + 24, hook);
    cyy = lerp(ty + 8, ty + 10, hook);
    curl = 0.5f + 0.5f * hook;
  }
  // the tail first (behind the body); the banana on the stump, or hanging from the hook once caught
  float kx, ky;
  blit(p, b);
  monkey_tail(p, tx, ty, cxx, cyy, ex, ey, curl, kx, ky, t < 1700 ? -1.0f : 1.0f);
  if (t < 1760) banana_s(p, ST_X + 28, ST_TOP - 6 + ds, 0);
  else banana_s(p, kx + 4, ky + 15, -PI_F / 2 - 0.35f);                   // hanging from the hook by its stalk
}

// ---------------------------------------------------------------- 27 bee
// A daisy stem arches from the left through the gap to its flower on the right. A striped bee flies in above it,
// broad wings up, feet dangling; the feet touch, the knees fold and the bee bends the daisy all the way down to the
// grass. Held: the bee sitting upright on the flattened flower, both wings up.
static const int BE_X = 226;                                  // the flower's and the bee's centre column
inline void daisy(Pen &p, float x, float y, float flat) {
  // eight broad petals round a ringed middle; flat squashes it into a cushion (1 = a flat cushion)
  const float k = 1 - 0.7f * flat;
  for (int i = 0; i < 8; i++) {
    const float a = i * PI_F / 4 + PI_F / 8;
    bar(p, x, y, x + cosf(a) * 12, y + sinf(a) * 11 * k, 7);
  }
  for (int i = 0; i < 8; i++) {
    const float a = i * PI_F / 4 + PI_F / 8;
    lbar(p, x + cosf(a) * 7, y + sinf(a) * 7 * k, x + cosf(a) * 13, y + sinf(a) * 12 * k, 1, false);
  }
  disc(p, ri(x), ri(y), 6, false);
  oval(p, ri(x), ri(y), 4.5f, 4.5f * k + 0.5f);
}
inline void grass(Pen &p, int dy) {
  static const int16_t G[] = {6, 22, 41, 63, 84, 102, 118, 182, 200, 254, 272, 292};
  for (int16_t x : G) {
    tri(p, x - 3, 63 + dy, x + 3, 63 + dy, x - 1, 56 + dy);
    tri(p, x, 63 + dy, x + 5, 63 + dy, x + 6, 58 + dy);
  }
}
inline void bee_wing(Pen &p, float x, float y, float a, float l) {
  // a broad wing: a fat oval from its root along angle a, edged in black
  const float ex = x + cosf(a) * l, ey = y + sinf(a) * l;
  bar(p, x, y, ex, ey, 16, false);
  bar(p, x, y, ex, ey, 12);
}
inline void bee(Pen &p, int32_t t, float out) {
  const int dg = rise(t, 0, 700) + fall(out, 0, 1);                       // the garden
  // the flower: up at first, down to the grass under the bee's weight (1080 .. 1600), a bounce
  const float bend = sg(t, 1080, 520, E_BACK);
  const float fy = 49 + 11 * bend + dg;
  const float flat = sg(t, 1100, 500, E_OUT);
  // the stem: from the grass on the left, arching up over the gap, down to the flower
  curve(p, 34, 64 + dg, lerp(150, 160, bend), lerp(-14, 26, bend) + dg, BE_X - 4, fy + 4, 3, 12);
  grass(p, dg);
  // the bee: flies in from the upper right to hover above the flower; lands at 1000, rides it down
  const float fl = sg(t, 0, 780, E_OUT);                                 // the bottom of the bee: in from the left
  const float bx = lerp(10, BE_X, fl);                                    // across the gap, hovering
  float by = lerp(54, fy - 9, fl) - 10 * sinf(PI_F * fl) + 2 * sinf((float) t * 0.02f) * (1 - sg(t, 760, 200));
  if (t >= 960) by = lerp(fy - 9, fy - 7, sg(t, 960, 60, E_IN)) + 2 * bump(t, 1020, 160);
  // feet: dangling until they touch, then folded
  const float fold = sg(t, 960, 200, E_OUT);
  const float sxb = 1, syb = 1 - 0.06f * bump(t, 1000, 220);
  Blit b = pv(ART_M_BEE, SPAN_M_BEE, 32, MBEE_BOT_Y, bx, by, 0, sxb, syb);
  daisy(p, BE_X, fy, flat);
  for (int i = 0; i < 3; i++) {
    float lx, ly;
    where(b, 22 + 10 * i, MBEE_FEET_Y - 4, lx, ly);
    const float l = 9 - 6 * fold;
    bar(p, lx, ly, lx - 2 + fold * 3, ly + l, 3);
  }
  blit(p, b);
  // wings: beating fast in flight (two positions), slowing on landing, still and raised once seated
  float wa = 0;
  if (t < 1100) wa = ((t / 40) & 1) ? 0.35f : -0.25f;
  else if (t < 1500) wa = 0.3f * sinf((float) (t - 1100) * 0.03f) * (1 - sg(t, 1100, 400));
  float wx, wy;
  where(b, MBEE_WING_X, MBEE_WING_Y, wx, wy);
  bee_wing(p, wx + 5, wy - 6, -PI_F / 2 + 0.55f + wa, 12);              // up from the back, behind the head
  bee_wing(p, wx - 4, wy - 6, -PI_F / 2 + 0.1f + wa, 13);
}

// ---------------------------------------------------------------- 28 owl
// A branch across the post, a round owl perched on the right. A moth lifts from the left; the owl keeps its claws
// planted and slowly tips its heavy head to follow it across. The moth folds its wings between the ear tufts,
// making a third tuft. Held: both great eyes looking up.
static const int OW_X = 222, OW_Y = 1, BR_TOP = 58;           // the owl's centre column and stamp top; the branch
inline void moth(Pen &p, float x, float y, float flap) {
  // a white body; two wings: open and beating (flap 0..1 up/down), or folded upright (flap < 0)
  if (flap < 0) {
    tri(p, ri(x - 4), ri(y + 3), ri(x + 4), ri(y + 3), ri(x), ri(y - 7));
    lbar(p, x, y - 4, x, y + 3, 1, false);
    oval(p, ri(x), ri(y + 4), 2.5f, 2.5f);
    return;
  }
  const float up = 6 - 9 * flap;
  tri(p, ri(x), ri(y), ri(x - 9), ri(y - up), ri(x - 7), ri(y + 4));
  tri(p, ri(x), ri(y), ri(x + 9), ri(y - up), ri(x + 7), ri(y + 4));
  oval(p, ri(x), ri(y), 2.5f, 4);
}
// the moth's path: from the branch on the left, up and across the gap to the owl's head
inline void moth_at(int32_t t, float tx, float ty, float &x, float &y) {
  const float u = sg(t, 900, 1000, E_SMOOTH);
  x = lerp(70, tx, u) + 10 * sinf(u * PI_F * 3) * (1 - u);
  y = lerp(50, ty + 4, u) - 10 * sinf(PI_F * u) + 5 * sinf(u * PI_F * 5) * (1 - u) - 4 * sg(t, 1700, 200);
}
inline void owl(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 720) + fall(out, 0, 1);
  lbar(p, 0, BR_TOP + 2 + dy, 300, BR_TOP + 2 + dy, 4);                   // the branch
  lbar(p, 40, BR_TOP + 1 + dy, 22, BR_TOP - 8 + dy, 3);                   // a twig
  const float hux = OW_X, huy = OW_Y + MOWL_BODY_NECK_V + dy;             // the neck
  // where the moth will sit: between the tufts at the top of the head, upright
  const float tipx = OW_X, tipy = OW_Y + MOWL_BODY_NECK_V - (MOWL_NECK_V - MOWL_TUFT_Y) + 4;
  float mx, my;
  moth_at(t, tipx, tipy, mx, my);
  if (t < 900) {
    mx = 70;
    my = 52;
  }
  // the head follows the moth: tipped toward it (left and down at first), slowly, weightily
  const float look = atan2f(my - (huy - 12), mx - hux);                  // angle from the head to the moth
  float tilt = 0;
  if (t >= 900 && t < 1900) tilt = clampf(0.36f * cosf(look) * sg(t, 900, 300), -0.36f, 0.36f);
  if (t >= 1600) tilt = lerp(tilt, 0, sg(t, 1600, 500, E_SMOOTH));
  tilt += 0.04f * wob(t, 2000, 400, 1);
  blit(p, pv(ART_M_OWL_BODY, SPAN_M_OWL_BODY, 32, 0, OW_X, OW_Y + dy));
  Blit h = pv(ART_M_OWL_HEAD, SPAN_M_OWL_HEAD, MOWL_NECK_U, MOWL_NECK_V, hux, huy, tilt);
  h.opaque = true;
  blit(p, h);
  // the pupils: toward the moth (or up at it once it sits on the head)
  float dx = mx - hux, dyy = my - (huy - 10);
  if (t < 900) { dx = -1; dyy = 0.3f; }
  const float dl = sqrtf(dx * dx + dyy * dyy) + 0.001f;
  for (int e = 0; e < 2; e++) {
    float ex, ey;
    where(h, e ? MOWL_EYE_RX : MOWL_EYE_LX, MOWL_EYE_Y, ex, ey);
    disc(p, ri(ex + 3.5f * dx / dl), ri(ey + 3.5f * dyy / dl), 4, false);
  }
  // the moth: rests on the branch, lifts at 900, beating; folds on the head at 1900
  if (t >= 1900) {
    float tx, ty;
    where(h, MOWL_NECK_U, MOWL_TUFT_Y + 4, tx, ty);
    moth(p, tx, ty, -1);
  } else {
    moth(p, mx, my + (t < 900 ? dy : 0), t < 900 ? 0.0f : (((t / 60) & 1) ? 1.0f : 0.0f));
  }
}

// ---------------------------------------------------------------- 29 fish
// A deep-bellied goldfish glides in from the left; a lily pad floats on the right, low at one end. The fish braces
// its fan tail, rounds its cheek and blows one bubble across the gap; it lodges under the low edge and levels the
// pad like a little pillow. Held calm: the fish level, mouth closed, the tail loosely spread.
static const int FI_X = 52, FI_Y = 4;                         // the fish stamp's top-left
static const int LP_X = 236, LP_Y = 44;                        // the lily pad's centre when level
// the fan tail from the stem (x, y), swung by a (+ = down), spread k (0..1)
inline void fish_tail(Pen &p, float x, float y, float a, float k) {
  // one broad fan from the stem: two round-ended tips far apart, a V notch cut into its back edge between them
  const float c = cosf(a), s = sinf(a), h = 11 + 5 * k;
  auto X = [&](float u, float v) { return ri(x - c * u - s * v); };      // u back from the stem, v across
  auto Y = [&](float u, float v) { return ri(y - s * u + c * v); };
  tri(p, X(0, -5), Y(0, -5), X(19, -h), Y(19, -h), X(19, h), Y(19, h));
  tri(p, X(0, -5), Y(0, -5), X(0, 5), Y(0, 5), X(19, h), Y(19, h));
  disc(p, X(18, -h + 3), Y(18, -h + 3), 4);
  disc(p, X(18, h - 3), Y(18, h - 3), 4);
  tri(p, X(23, -h + 7), Y(23, -h + 7), X(23, h - 7), Y(23, h - 7), X(12, 0), Y(12, 0), false);
}
inline void lily_pad(Pen &p, float x, float y, float a) {
  // a floating pad seen from a little above: a broad flat oval (rx 30, ry 8) tilted by a, the leaf's notch a wedge
  // cut from its middle out through the front rim on the right
  const float c = cosf(a), s = sinf(a);
  for (int i = -6; i <= 6; i++) {
    const float u = (float) i / 6, hw = 26 * u;
    oval(p, ri(x + c * hw), ri(y + s * hw), 5, 8 * sqrtf(1 - 0.85f * u * u));
  }
  auto X = [&](float u, float v) { return ri(x + c * u - s * v); };
  auto Y = [&](float u, float v) { return ri(y + s * u + c * v); };
  tri(p, X(2, 0), Y(2, 0), X(30, 7), Y(30, 7), X(18, 11), Y(18, 11), false);
}
inline void fish(Pen &p, int32_t t, float out) {
  const float in = 170 * (1 - sg(t, 0, 780, E_OUT)) + 170 * outk(out, 0, 1, E_IN);   // glides in from the left, out left
  const float bob = 1.5f * sinf((float) t * 0.006f) * (1 - sg(t, 900, 300));
  const float fx = FI_X - in, fy = FI_Y + bob;
  // the tail: swimming strokes in, braced wide at 960, loosely spread at the end
  float ta = 0.25f * sinf((float) t * 0.016f) * (1 - sg(t, 700, 250));
  float tk = 0.3f + 0.7f * sg(t, 960, 200, E_OUT) * (1 - 0.6f * sg(t, 1700, 500));
  ta += -0.12f * bump(t, 1360, 200);
  fish_tail(p, fx + MFISH_STEM_X + 1, fy + MFISH_STEM_Y, ta, tk);
  Blit b = pv(ART_M_FISH, SPAN_M_FISH, 0, 0, fx, fy);
  blit(p, b);
  // the cheek: rounds (1100 .. 1360), blows (1360), back
  const float ck = sg(t, 1080, 260, E_OUT) * (1 - sg(t, 1360, 160, E_IN));
  float mx, my;
  where(b, MFISH_MOUTH_X - 6, MFISH_MOUTH_Y - 1, mx, my);
  if (ck > 0.05f) {
    disc(p, ri(mx), ri(my), ri(2 + 6 * ck), false);
    disc(p, ri(mx), ri(my), ri(6 * ck));
    disc(p, ri(mx + 6 * ck), ri(my + 1), 1, false);                       // the pursed lips
  }
  // the pad: low at its left end, levelled by the bubble (1820), bobbing gently, then still
  const float lvl = sg(t, 1800, 300, E_BACK);
  const float pa = -0.20f * (1 - lvl);
  const float px = LP_X + 170 * outk(out, 0, 1, E_IN), py = LP_Y + rise(t, 100, 600) * 0.3f + 3 * (1 - lvl);
  // the bubble: from the lips (1360) across the gap, under the pad's low edge (1800), stays as a pillow
  if (t >= 1360) {
    const float u = sg(t, 1360, 440, E_SMOOTH);
    const float ux = px - 20, uy = py + 9;
    float bx = lerp(mx + 9, ux, u), by = lerp(my, uy, u) - 10 * sinf(PI_F * u);
    if (t >= 1800) { bx = ux; by = uy + 1.5f * wob(t, 1800, 400, 1); }
    mo_bubble(p, bx, by, ri(lerp(4, 7, u)));
  }
  lily_pad(p, px, py, pa);
  // two ripples under the pad
  lbar(p, px - 34, py + 13, px - 24, py + 13, 2);
  lbar(p, px + 22, py + 11, px + 32, py + 11, 2);
}

// ---------------------------------------------------------------- 30 peach
// A long pillow across the post; a peach lowered over its left end. The peach drops, squashes the pillow flat and
// pops one fat feather from the far seam; it drifts down on the right. Held: the whole peach on top, the feather.
static const int PE_X = 70, PL_X0 = 14, PL_X1 = 286;          // the peach's centre; the pillow's ends
static const float PE_K = 0.95f;
inline float pillow_top(float x, float squash) {
  // the pillow's top at x: 50 when plump, 58 under the peach when squashed, a little puff toward the far end
  const float d = (x - PE_X) / 70;
  const float dent = 8 * squash * expf(-d * d);
  const float puff = 3 * squash * (x > 200 ? mo_cl((x - 200) / 60) : 0) * (x < 280 ? 1 : 0);
  return 50 + dent - puff;
}
inline void pillow(Pen &p, float squash, int dy) {
  // per column on this screen: white from the top to 62, a black seam line along the middle; tufted corners
  const int lo = p.ox > PL_X0 ? p.ox : PL_X0, hi = p.ox + SW - 1 < PL_X1 ? p.ox + SW - 1 : PL_X1;
  for (int x = lo; x <= hi; x++) {
    const float e = x < PL_X0 + 6 ? (PL_X0 + 6 - x) : (x > PL_X1 - 6 ? x - (PL_X1 - 6) : 0);
    const int top = ri(pillow_top((float) x, squash) + e * e / 6) + dy;
    const int bot = 62 - ri(e * e / 8) + dy;
    if (bot > top) box(p, x, top, 1, bot - top + 1);
  }
  // tufting buttons along the middle: small black dimples (gone where it is squashed thin)
  for (int x = PL_X0 + 26; x < PL_X1 - 10; x += 24) {
    const int top = ri(pillow_top((float) x, squash)) + dy;
    if (62 + dy - top > 7) box(p, x - 1, (top + 62 + dy) / 2 - 1, 3, 2, false);
  }
  tri(p, PL_X0 - 3, 48 + dy, PL_X0 + 6, 54 + dy, PL_X0 + 1, 58 + dy);
  tri(p, PL_X1 + 3, 48 + dy, PL_X1 - 6, 54 + dy, PL_X1 - 1, 58 + dy);
}
inline void feather(Pen &p, float x, float y, float a) {
  // a fat feather: a quill from (x, y) along angle a, then a long rounded vane bowed a little, a black spine, three
  // notches cut into its edges
  const float c = cosf(a), s = sinf(a);
  auto P = [&](float u, float v, float &X, float &Y) { X = x + c * u - s * v; Y = y + s * u + c * v; };
  float X, Y, X1, Y1;
  for (int i = 0; i <= 10; i++) {
    const float u = 9 + 2.6f * i, bow = 0.012f * (u - 9) * (u - 9) * 0.3f;
    const float r = i < 2 ? 4 + i : (i > 7 ? 7 - 1.6f * (i - 7) : 7);
    P(u, bow, X, Y);
    disc(p, ri(X), ri(Y), ri(r));
  }
  P(0, 0, X, Y);
  P(11, 0, X1, Y1);
  bar(p, X, Y, X1, Y1, 3);
  for (int i = 0; i < 9; i++) {
    const float u0 = 9 + 2.6f * i, u1 = u0 + 2.6f;
    P(u0, 0.012f * (u0 - 9) * (u0 - 9) * 0.3f, X, Y);
    P(u1, 0.012f * (u1 - 9) * (u1 - 9) * 0.3f, X1, Y1);
    lbar(p, X, Y, X1, Y1, 2, false);
  }
  for (int k = 0; k < 3; k++) {
    const float u = 15 + 6 * k, side = (k & 1) ? 1.0f : -1.0f;
    P(u, 7 * side, X, Y);
    P(u - 4, 3 * side, X1, Y1);
    lbar(p, X, Y, X1, Y1, 2, false);
  }
}
inline void peach(Pen &p, int32_t t, float out) {
  const int dp = rise(t, 100, 660) + fall(out, 0, 1);                     // the pillow (and what lies on it)
  const float squash = sg(t, 1180, 200, E_OUT) - 0.12f * wob(t, 1380, 400, 1) * (t >= 1380 ? 1 : 0);
  pillow(p, squash, dp);
  // the peach: lowered to hang over the left end (0 .. 800), then drops (1000 .. 1180), squash, settles
  float bot;                                                              // the peach's bottom
  float sy = 1;
  if (t < 1000) bot = 40 + lower(t, 0, 760);
  else bot = lerp(40, pillow_top(PE_X, 1) + 1, sg(t, 1000, 180, E_IN));
  if (t >= 1180) {
    bot = pillow_top(PE_X, squash) + 1;
    sy = 1 - 0.08f * bump(t, 1180, 200) + 0.03f * bump(t, 1380, 200);
  }
  bot += t >= 1000 ? dp : 0;
  blit(p, pv(ART_M_PEACH, SPAN_M_PEACH, 32, MPEACH_B + 1, PE_X, bot, 0, PE_K * (1 + (1 - sy) * 0.5f), PE_K * sy));
  // the feather: pops from the far seam (1260), up high, then drifts down swaying to lie on the right
  if (t >= 1260) {
    const float u = sg(t, 1260, 260, E_OUT), v = sg(t, 1520, 800, E_SMOOTH);
    float fx = lerp(282, 246, u), fy = lerp(50, 24, u);
    float fa = lerp(-1.2f, -2.0f, u);
    if (t >= 1520) {
      fx = lerp(246, 218, v) + 8 * sinf(v * PI_F * 2) * (1 - v);
      fy = lerp(24, 41, v);
      fa = lerp(-2.0f, -0.12f, v) + 0.5f * sinf(v * PI_F * 2) * (1 - v);
    }
    feather(p, fx, fy + (t >= 1520 ? dp * v : 0), fa);
  }
}

// ---------------------------------------------------------------- 31 plum
// A tipping board on the left with the plum on it, two squat skittles on the right. The board tilts until the plum
// heels over; it bowls end over end through the gap, fells both skittles and settles upright: the only pin left.
static const int PB_X0 = 16, PB_X1 = 116, PB_Y = 61;          // the board's hinge, its free end, its top
static const int PU_X0 = 70, PU_X1 = 210;                     // the plum's centre on the board and at the end
static const float PU_K = 0.95f;
inline void skittle(Pen &p, float x, float y, float a) {
  // a squat pin standing on (x, y) (its foot), turned by a about the foot (+ = falling to the right)
  const float c = cosf(a), s = sinf(a);
  x += 7 * s;                                                             // it falls over its foot's edge
  y -= 7 * s;
  auto P = [&](float u, float v, float &X, float &Y) { X = x + c * u - s * v; Y = y + s * u + c * v; };
  float X, Y;
  P(0, -6, X, Y); disc(p, ri(X), ri(Y), 6);
  P(0, -12, X, Y); disc(p, ri(X), ri(Y), 7);
  P(0, -21, X, Y); disc(p, ri(X), ri(Y), 3);
  P(0, -27, X, Y); disc(p, ri(X), ri(Y), 5);
  float X0, Y0, X1, Y1;
  P(-6, -17, X0, Y0); P(6, -17, X1, Y1);
  lbar(p, X0, Y0, X1, Y1, 2, false);                                      // the stripe round its neck
  P(-6, 0, X0, Y0); P(6, 0, X1, Y1);
  lbar(p, X0, Y0, X1, Y1, 2);                                             // the flat foot
}
inline void plum(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 700) + fall(out, 0, 1), dk = rise(t, 120, 680) + fall(out, 0.1f, 1);
  // the board tilts its free end down (960 .. 1360), springs back once the plum has gone
  const float ba = 0.2f * sg(t, 960, 400, E_IN) * (1 - sg(t, 1420, 300, E_BACK));
  lbar(p, PB_X0, PB_Y + dy, PB_X1, PB_Y + dy + (PB_X1 - PB_X0) * sinf(ba), 4);
  tri(p, PB_X0 - 5, 63 + dy, PB_X0 + 5, 63 + dy, PB_X0, PB_Y + dy);       // the hinge block
  // the plum: rides the tilt, heels over, then bowls end over end (one full turn) to the pins, settles upright
  const float H = (MPLUM_B - MPLUM_T + 1) * PU_K;                         // its height
  float x = PU_X0, y, a = 0;
  const float on = PB_Y + (PU_X0 - PB_X0) * sinf(ba);                     // the board under it
  if (t < 1360) {
    a = ba + 0.55f * sg(t, 1100, 260, E_IN);
    y = on - H / 2 + dy;
  } else {
    const float u = sg(t, 1360, 560, E_SMOOTH);
    x = lerp(PU_X0, PU_X1, u);
    a = lerp(0.75f, 2 * PI_F, u);
    y = 64 - H / 2 + (H / 2 - 21) * fabsf(sinf(a)) - 2;
    if (t >= 1920) {
      x = PU_X1;
      a = 2 * PI_F + 0.08f * wob(t, 1920, 420, 1.5f);
      y = 64 - H / 2 - 1;
    }
    y += dk;
  }
  // the pins: standing until the plum reaches them (1700), then felled to the right, a bounce
  const float hit = sg(t, 1700, 260, E_IN), hit2 = sg(t, 1780, 260, E_IN);
  const float f1 = PI_F / 2 * hit - 0.1f * bump(t, 1960, 200), f2 = PI_F / 2 * hit2 - 0.1f * bump(t, 2040, 200);
  skittle(p, 236 + 2 * hit, 62 + dk, f1 > 0 ? f1 : 0);
  skittle(p, 262, 62 + dk, f2 > 0 ? f2 : 0);
  Blit b = pv(ART_M_PLUM, SPAN_M_PLUM, 32, (MPLUM_T + MPLUM_B) / 2.0f, x, y, a, PU_K, PU_K);
  b.opaque = true;
  blit(p, b);
}

// ---------------------------------------------------------------- 32 raspberry
// A big raspberry stands upright on the right. A fingertip reaches across from the left and taps it; the berry
// rocks heavily and a little raspberry hops off it, back across the gap onto the fingertip. Held: the big berry
// upright and alone on the right, the finger on the left wearing the little one as a hat. (Round 2: the berry used
// to be worn by the finger in the held picture and read as a pinecone or a tree on a trunk.)
static const int RS_X = 226;                                  // the big berry's centre
static const float RS_K = 0.95f;
inline void finger(Pen &p, float tx, float ty, float a, float len) {
  // a pointing hand: the finger from its tip (tx, ty) back along angle a + pi (a = the way it points), 13 px thick,
  // to the knuckle len px back; then the broad back of the hand and the wrist, the curled fingers marked by two
  // black lines across it, a nail line at the tip
  const float c = cosf(a), s = sinf(a);
  const float kx = tx - c * len, ky = ty - s * len;                       // the knuckle
  bar(p, tx - c * 5, ty - s * 5, kx, ky, 13);
  bar(p, kx - c * 2, ky - s * 2, kx - c * 80, ky - s * 80, 25);
  for (int i = 0; i < 2; i++) {
    const float d = 8 + 6 * i;
    lbar(p, kx - c * d - s * 1, ky - s * d + c * 1, kx - c * d - s * 13, ky - s * d + c * 13, 2, false);
  }
  lbar(p, tx - c * 9 + s * 3, ty - s * 9 - c * 3, tx - c * 3 + s * 3, ty - s * 3 - c * 3, 2, false);   // the nail
}
// the little raspberry: five drupelets (white rings, a dot each) in a small dome, open end down, sitting on (x, y)
inline void rasp_hat(Pen &p, float x, float y, float a) {
  static const int8_t D[5][2] = {{-6, -4}, {0, -4}, {6, -4}, {-3, -10}, {3, -10}};
  const float c = cosf(a), s = sinf(a);
  for (int pass = 0; pass < 3; pass++)
    for (int i = 0; i < 5; i++) {
      const float u = D[i][0], v = D[i][1];
      const int X = ri(x + c * u - s * v), Y = ri(y + s * u + c * v);
      if (pass == 0) disc(p, X, Y, 5, false);
      else if (pass == 1) disc(p, X, Y, 4);
      else { disc(p, X, Y, 2, false); box(p, X - 1, Y - 1, 1, 1); }
    }
}
inline void raspberry(Pen &p, int32_t t, float out) {
  const int dy = fall(out, 0, 1);
  const float in = 150 * (1 - sg(t, 0, 760, E_OUT));                     // the berry slides in from the right
  // the finger: up from below on the left (200 .. 800), reaches across to the berry (960 .. 1240), taps, and goes
  // back to stand upright on the left (1300 .. 1800)
  float tx = 70, ty = 34 + ri(70 * (1 - sg(t, 200, 600, E_BACK))), fa = -PI_F / 2;
  if (t >= 960) {
    const float r = sg(t, 960, 280, E_IN) * (1 - sg(t, 1300, 500, E_SMOOTH));
    tx = lerp(70, RS_X - 26, r) + 2 * bump(t, 1240, 80);
    ty = lerp(34, 38, r);
    fa = lerp(-PI_F / 2, -0.1f, r);
  }
  // the big berry: rocks heavily after the tap (1240 .. 1900), about its blunt bottom tip
  const float rock = 0.22f * wob(t, 1240, 700, 1.5f);
  Blit b = pv(ART_M_RASP, SPAN_M_RASP, 32, MRASP_B, RS_X + in, 62 + dy, rock, RS_K, RS_K);
  blit(p, b);
  // the little one: on the big berry's shoulder until the tap, then hops back over the gap onto the fingertip
  float hx, hy, ha = 0;
  where(b, 44, 20, hx, hy);
  if (t >= 1280) {
    const float u = sg(t, 1280, 520, E_SMOOTH);
    const float ex = 70, ey = 37;                                          // on the fingertip, held
    hx = lerp(hx, ex, u);
    hy = lerp(hy, ey, u) - 26 * sinf(PI_F * u);
    ha = -6.28f * u;
    if (t >= 1800) {
      hx = ex;
      hy = ey + 2 * bump(t, 1800, 160);
      ha = 0;
    }
  }
  if (t >= 200 || out > 0) finger(p, tx, ty + dy, fa, 34);
  if (t >= 1280 || in < 1) rasp_hat(p, hx, hy + (t >= 1800 ? dy : 0), ha);
}

// ---------------------------------------------------------------- 33 mango
// A whole mango on the left, a scored cheek on the right. A thumb presses slowly up under the cheek until the peel
// turns inside out and four chunky cubes stand up together. Held: the smooth whole mango beside its prickly little
// companion.
static const int MG_X = 70, CK_X = 228;                       // centres
inline void mango(Pen &p, int32_t t, float out) {
  const int dm = rise(t, 0, 700) + fall(out, 0, 1), dc = rise(t, 120, 680) + fall(out, 0.1f, 1);
  blit(p, pv(ART_M_MANGO, SPAN_M_MANGO, 32, MMANGO_B, MG_X, 61 + dm));
  // the thumb: up from below (960 .. 1440), pressing; back down after the flip (1900 ..)
  const float press = sg(t, 960, 480, E_IN), back = sg(t, 1900, 400, E_SMOOTH);
  const float th = 70 - 20 * press + 26 * back;
  const float flip = sg(t, 1440, 180, E_OUT);
  if (flip <= 0) {
    // the scored cheek, bulging under the thumb
    const float sy = 1 + 0.25f * press;
    blit(p, pv(ART_M_MANGO_CHEEK, SPAN_M_MANGO_CHEEK, 32, MCHEEK_B, CK_X, 60 + dc - 3 * press, 0, 1 - 0.06f * press, sy));
  } else {
    // inside out: the peel an arch, four cubes standing up out of it, fanned (1440 .. 1920)
    const float arch = 9 + 4 * flip;
    const int base = 58 + dc;
    for (int i = 0; i < 5; i++) {
      const float u = -0.8f + 0.4f * i;
      const float rise_ = sg(t, 1480 + 40 * i, 340, E_BACK);
      const float px = CK_X + u * 26, py = base - arch * (1 - u * u) - 2;
      const float na = -PI_F / 2 + u * 0.9f;                              // the arch's normal there
      const float d = 1 + 6 * rise_;
      mo_square(p, px + cosf(na) * d, py + sinf(na) * d, 11, na + PI_F / 2 + 0.06f * wob(t, 1820, 300, 1));
    }
    // the peel: an arch band 5 px, black above it (the cubes stand apart from it)
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i <= 12; i++) {
        const float u = -1 + i / 6.0f;
        const float x = CK_X + u * 29, y = base - arch * (1 - u * u);
        if (pass == 0) disc(p, ri(x), ri(y + 2), 5, false);
        else disc(p, ri(x), ri(y + 3), 4);
      }
  }
  // the thumb: a rounded bar with its nail line
  if (t >= 960 && th < 64) {
    rbox(p, CK_X - 8, ri(th) + dc, CK_X + 8, 80, 7, false);
    rbox(p, CK_X - 6, ri(th) + 1 + dc, CK_X + 6, 80, 6);
    box(p, CK_X - 3, ri(th) + 4 + dc, 7, 2, false);
  }
}

// ---------------------------------------------------------------- 34 coconut
// A hammock on the left, its line running taut across the gap to a little palm on the right; a whole coconut lies on
// the sand beside the palm. A big coconut is lowered into the sling; it sags under the shell, the line draws taut
// and the palm bows until its frond tips touch the sand. The nut cracks on its bounce: one half stays in the sling,
// cut face forward, the back of the shell tumbles away. Held: the big half above the sling (the picture everyone
// knows), the whole nut with its three pores on the sand, the palm bowed. (Round 2: the held picture was a shaggy
// whole nut that read as a hedgehog.)
static const int CO_X = 64, HM_POST = 10, PA_X = 232, CW_X = 272;  // nut centre; hammock post; palm foot; whole nut
static const float CO_K = 0.9f, CH_K = 0.86f, CW_K = 0.7f;   // big whole nut, its half, the nut on the sand
inline void palm(Pen &p, float bow, int dy) {
  // the trunk from the sand curving up to the crown, pulled toward the left by bow (0..1); five fronds
  const float cx = PA_X - 4 - 20 * bow, cy = 20 + 24 * bow + dy;
  curve(p, PA_X, 63 + dy, PA_X + 2, 40 + dy, cx, cy, 5, 8);
  for (int i = 0; i < 5; i++) {
    const float a0 = PI_F + 0.25f + i * 0.62f;                             // spread over the top
    const float a = a0 + 1.1f * bow * (i < 2 ? 0.7f : 1.0f);              // drooping as it bows
    leaf_at(p, cx, cy, a, 18 + 6 * bow, 4.5f, false);
  }
  disc(p, ri(cx), ri(cy), 4);
}
inline void coconut(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 700) - ri(70 * outk(out, 0, 1));            // the scene; lifted away on the exit
  // the sag under the shell (960 .. 1360), the line taut, the palm bows (1100 .. 1800)
  const float sag = sg(t, 960, 420, E_BACK);
  const float bow = sg(t, 1120, 700, E_SMOOTH) + 0.04f * wob(t, 1820, 400, 1);
  // sand under the palm, the whole nut lying on it
  oval(p, PA_X + 12, 63 + dy, 40, 3);
  blit(p, pv(ART_M_COCONUT, SPAN_M_COCONUT, 32, MCOCO_B, CW_X, 62 + dy, -0.5f, CW_K, CW_K));
  // the post and the sling: from the post's top down round under the shell and up to the line's knot
  lbar(p, HM_POST, 22 + dy, HM_POST, 63 + dy, 4);
  const float bot = 56 + 5 * sag + dy, kx = 120, ky = 26 + 6 * sag + dy;
  curve(p, HM_POST, 24 + dy, CO_X - 34, bot + 6, CO_X, bot, 3, 8);
  curve(p, CO_X, bot, CO_X + 36, bot + 6, kx, ky, 3, 8);
  // the line: slack (a droop) until the sag, then taut, to the palm's crown
  const float cx = PA_X - 4 - 20 * bow, cy = 20 + 24 * bow + dy;
  const float slack = 10 * (1 - sg(t, 1000, 300, E_OUT));
  curve(p, kx, ky, (kx + cx) / 2, (ky + cy) / 2 + slack, cx, cy, 2, 10);
  palm(p, bow, dy);
  // the nut: lowered from above into the sling (0 .. 900), rides the sag; it bounces up and cracks (1360): the
  // half stays, cut face forward, with a hop; the back of the shell (a dark cap) tumbles off to the left
  if (t < 1360) {
    float cyb = bot - 1;
    if (t < 960) cyb = 57 + lower(t, 0, 900);
    cyb -= 5 * bump(t, 1200, 160);
    blit(p, pv(ART_M_COCONUT, SPAN_M_COCONUT, 32, MCOCO_B, CO_X, cyb, -0.15f, CO_K, CO_K));
    if (t >= 1300) lbar(p, CO_X - 12, cyb - 30, CO_X + 10, cyb - 18, 2, false);   // the crack
    return;
  }
  const float hop = 7 * bump(t, 1360, 300) + 2 * bump(t, 1660, 160);
  const float sy = 1 - 0.06f * bump(t, 1640, 160);
  blit(p, pv(ART_M_COCO_HALF, SPAN_M_COCO_HALF, 32, MCOHALF_B, CO_X, bot - 1 - hop, 0, CH_K, CH_K * sy));
  const float u = sg(t, 1360, 520, E_LIN);
  if (u < 1) {                                                             // the cap: out of view by 1880
    const float x = CO_X - 10 - 70 * u, y = bot - 30 - 26 * sinf(PI_F * u * 0.8f) + 60 * u * u, a = -5 * u;
    for (int i = -3; i <= 3; i++) {                                        // a dark dome edged in white
      const float c = cosf(a), sn = sinf(a), k = i / 3.0f, h = 9 * sqrtf(1 - k * k);
      bar(p, x + c * 14 * k, y + sn * 14 * k, x + c * 14 * k + sn * h, y + sn * 14 * k - c * h, 3);
    }
  }
}

// ---------------------------------------------------------------- 35 avocado
// A whole avocado on the left; a half standing on the right, cut face forward, its big stone in. A teaspoon slides
// under the half from across the post; its handle bows, then lifts one enormous spoonful: the whole half upright on
// the spoon, the stone still seated.
static const int AW_X = 58, AH_X = 228;                       // centres
inline void avocado(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 700) + fall(out, 0, 1), dh = rise(t, 120, 680) + fall(out, 0.1f, 1);
  blit(p, pv(ART_M_AVO_WHOLE, SPAN_M_AVO_WHOLE, 32, MAVOW_B, AW_X, 62 + dy, 0.0f));
  // the spoon: slides in from the left under the half (960 .. 1240); the handle bows (1240 .. 1520) and lifts (..1920)
  const float slide = sg(t, 960, 280, E_OUT);
  const float bowk = sg(t, 1240, 280, E_IN) * (1 - sg(t, 1600, 300, E_BACK));
  const float lift = sg(t, 1520, 400, E_BACK);
  const float sbx = lerp(176, AH_X, slide), sby = 60 - 5 * lift + dh;     // the bowl's centre
  // the half: stands on the table, then rides the bowl, tipped a little as it is lifted
  const float hb = t < 1240 ? 61.0f + dh : sby - 1;
  const float ha = 0.07f * bump(t, 1520, 400) - 0.03f * wob(t, 1920, 300, 1);
  blit(p, pv(ART_M_AVO_HALF, SPAN_M_AVO_HALF, 32, MAVOH_B, AH_X, hb, ha));
  if (t >= 960) {
    // the bowl (under the half) and the handle: back to the left across the gap, bowing down in the middle
    oval(p, ri(sbx), ri(sby), 15, 3.5f);
    const float hx = sbx - 92, hy = sby - 16 - 6 * lift;
    curve(p, sbx - 13, sby, (sbx - 13 + hx) / 2, (sby + hy) / 2 + 9 * bowk, hx, hy, 4, 10);
    disc(p, ri(hx), ri(hy), 4);
  }
}

// ---------------------------------------------------------------- clue
// The named part at drawing size, still, two pixels from an inner edge; k = 1 shown, toward 0 it slides into the gap.
struct MClue {
  const uint8_t *art;
  const uint8_t *span;
  uint8_t u0, v0, u1, v1;
  bool right;
  int8_t y;             // stage y of the stamp's top row
  float s;              // scale
};
inline bool more_clue_win(uint8_t a, MClue &w) {
  switch (a) {
    case LION: w = {ART_M_LION, SPAN_M_LION, 30, 3, 58, 30, false, 0, 1}; return true;
    case ELEPHANT: w = {ART_M_ELEPHANT, SPAN_M_ELEPHANT, 46, 36, 63, 58, false, 0, 1}; return true;
    case BEE: w = {ART_M_BEE, SPAN_M_BEE, 24, 18, 58, 55, true, 6, 1}; return true;
    case OWL: w = {ART_M_OWL_HEAD, SPAN_M_OWL_HEAD, 9, 17, 55, 46, true, 2, 1}; return true;
    case PEACH: w = {ART_M_PEACH, SPAN_M_PEACH, 16, 34, 44, 63, false, -6, 1}; return true;
    case PLUM: w = {ART_M_PLUM, SPAN_M_PLUM, 30, 6, 58, 34, true, 4, 1}; return true;
    case MANGO: w = {ART_M_MANGO, SPAN_M_MANGO, 36, 26, 63, 56, false, 0, 1}; return true;
    case COCONUT: w = {ART_M_COCONUT, SPAN_M_COCONUT, MCOCO_PORE_X - 16, MCOCO_T, MCOCO_PORE_X + 16, MCOCO_T + 26, true, 4, 1}; return true;
    case RASPBERRY: w = {ART_M_RASP, SPAN_M_RASP, 8, 0, 56, 26, true, 0, 1}; return true;
    case AVOCADO: w = {ART_M_AVO_HALF, SPAN_M_AVO_HALF, 14, 30, 50, 63, true, -2, 1}; return true;
    default: return false;
  }
}
inline void more_clue(Pen &p, uint8_t a, float k) {
  const float in = 40 * (1 - k);
  if (a == MONKEY) {                                           // the inward tail curl, beside the gap on the right
    const float x = GAP_R + 4 - in;
    float kx, ky;
    monkey_tail(p, x, 62, x + 2, 36, x + 9, 26, 0.75f, kx, ky);
    return;
  }
  if (a == FISH) {                                             // the forked fan where it narrows into the stem
    const float x = GAP_L - 6 + in;
    box(p, ri(x) - 3, 28, 8, 9);
    fish_tail(p, x - 2, 32, 0, 0.8f);
    return;
  }
  MClue w;
  if (!more_clue_win(a, w)) return;
  Blit b;
  b.art = w.art;
  b.span = w.span;
  b.sx = b.sy = w.s;
  b.pv = 0;
  b.y = w.y;
  if (w.right) {
    b.pu = w.u0;
    b.x = GAP_R + 2 - in;
    b.xmin = GAP_R;
  } else {
    b.pu = w.u1 + 1;
    b.x = GAP_L - 1 + in;
    b.xmax = GAP_L;
  }
  b.u0 = w.u0;
  b.v0 = w.v0;
  b.u1 = w.u1;
  b.v1 = w.v1;
  blit(p, b);
  if (a == OWL) {                                              // the pupils in the eye discs, looking out
    for (int e = 0; e < 2; e++) {
      const float ex = b.x + ((e ? MOWL_EYE_RX : MOWL_EYE_LX) + 0.5f - b.pu), ey = b.y + MOWL_EYE_Y + 0.5f;
      disc(p, ri(ex), ri(ey + 1), 4, false);
    }
  }
}

// ---------------------------------------------------------------- the turn
inline void more_draw(Pen &p, uint8_t a, int32_t t, float out) {
  switch (a) {
    case LION: lion(p, t, out); break;
    case ELEPHANT: elephant(p, t, out); break;
    case MONKEY: monkey(p, t, out); break;
    case BEE: bee(p, t, out); break;
    case OWL: owl(p, t, out); break;
    case FISH: fish(p, t, out); break;
    case PEACH: peach(p, t, out); break;
    case PLUM: plum(p, t, out); break;
    case RASPBERRY: raspberry(p, t, out); break;
    case MANGO: mango(p, t, out); break;
    case COCONUT: coconut(p, t, out); break;
    case AVOCADO: avocado(p, t, out); break;
    default: break;
  }
}

}  // namespace zoo
