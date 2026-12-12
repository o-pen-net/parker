// Fruits on the two screens: things 12 to 23 of the things game (zoo.h), each with an entrance, one signature move,
// a held picture and an exit, plus a still clue for "Guess". As for the animals, zoo.h keeps the state, the pad signs
// and the clock; it hands a fruit's turn and clue to fruit_draw() and fruit_clue() here. Stored pictures:
// zoo_fruit_art.h.
//
// Included at the end of zoo.h, so every helper of zoo.h (Blit, blit, where, rise, fall, lbar, ...) and stage.h is
// at hand. Stage coordinates as in zoo.h: left screen x 0..127, the gap 128..172 (hidden), right screen 173..300.
// t = time into the turn in ms (0 .. 2400, frozen during the exit), out = exit progress 0..1 (0 = not leaving).
// Every motion is computed from t and out; no state of its own; no dynamic allocation. Every triangle goes through
// stage::tri() (through bar(), or directly). No faces on the fruits.
#pragma once
#include "zoo_fruit_art.h"

namespace zoo {

enum Fruit : uint8_t { APPLE = 12, BANANA, ORANGE, STRAWBERRY, GRAPES, PEAR, WATERMELON, LEMON, CHERRY, PINEAPPLE,
                       BLUEBERRY, KIWI };

// ---------------------------------------------------------------- small helpers for the fruits
// a stamp placed so its point (u, v) lands on the stage point (X, Y), turned by ang about that point, scaled
inline Blit pv(const uint8_t *art, const uint8_t *span, float u, float v, float X, float Y, float ang = 0, float sx = 1,
               float sy = 1) {
  Blit b;
  b.art = art;
  b.span = span;
  b.pu = u;
  b.pv = v;
  b.x = X;
  b.y = Y;
  b.ang = ang;
  b.sx = sx;
  b.sy = sy;
  return b;
}
// lowered from above: px above the resting place (-66 at the start, 0 at the end, a little bounce)
inline int lower(int32_t t, int32_t t0, int32_t d) { return -rise(t, t0, d); }
// a quadratic curve as a chain of short bars (stalks, branches)
ZOO_KEEP inline void curve(Pen &p, float x0, float y0, float cx, float cy, float x1, float y1, int w, int n = 8,
                           float s0 = 0, float s1 = 1) {
  float px = 0, py = 0;
  for (int i = 0; i <= n; i++) {
    const float s = s0 + (s1 - s0) * (float) i / (float) n, r = 1 - s;
    const float x = r * r * x0 + 2 * r * s * cx + s * s * x1, y = r * r * y0 + 2 * r * s * cy + s * s * y1;
    if (i) {
      lbar(p, px, py, x, y, w);
      disc(p, ri(x), ri(y), w / 2);
    }
    px = x;
    py = y;
  }
}
// one grape like the stamp's: white, ringed in black
inline void grape(Pen &p, float x, float y) {
  disc(p, ri(x), ri(y), 10, false);
  disc(p, ri(x), ri(y), 8);
}
// a leaf from its base (x, y) along angle a (radians, 0 = to the right, + = down), length l, half-width w
inline void leaf_at(Pen &p, float x, float y, float a, float l, float w, bool vein = true) {
  const float c = cosf(a), s = sinf(a);
  const float mx = x + c * l * 0.45f, my = y + s * l * 0.45f, tx = x + c * l, ty = y + s * l;
  tri(p, ri(x), ri(y), ri(mx - s * w), ri(my + c * w), ri(tx), ri(ty));
  tri(p, ri(x), ri(y), ri(mx + s * w), ri(my - c * w), ri(tx), ri(ty));
  if (vein) lbar(p, x + c * 3, y + s * 3, x + c * l * 0.75f, y + s * l * 0.75f, 2, false);
}
// the black pixels inside a stamp's outline drawn black (and nothing else): the blueberry's blossom print
ZOO_KEEP inline void print_holes(Pen &p, const Blit &b) {
  const int x0 = ri(b.x - (b.pu - b.u0) * b.sx) - 1, x1 = ri(b.x + (b.u1 + 1 - b.pu) * b.sx) + 1;
  const int y0 = ri(b.y - (b.pv - b.v0) * b.sy) - 1, y1 = ri(b.y + (b.v1 + 1 - b.pv) * b.sy) + 1;
  for (int Y = y0 < 0 ? 0 : y0; Y <= (y1 > 63 ? 63 : y1); Y++)
    for (int X = x0 < p.ox ? p.ox : x0; X <= (x1 > p.ox + SW - 1 ? p.ox + SW - 1 : x1); X++) {
      const int u = (int) floorf(b.pu + (X + 0.5f - b.x) / b.sx), v = (int) floorf(b.pv + (Y + 0.5f - b.y) / b.sy);
      if (u < b.u0 || u > b.u1 || v < b.v0 || v > b.v1) continue;
      if (b.art[v * 8 + (u >> 3)] & (0x80 >> (u & 7))) continue;
      if (u < b.span[v * 2] || u > b.span[v * 2 + 1]) continue;
      p.it.draw_pixel_at(X - p.ox, Y, esphome::display::COLOR_OFF);
    }
}
// a damped wobble after an impact at t0: 1 at t0, swinging and dying out over d ms
inline float wob(int32_t t, int32_t t0, int32_t d, float cycles = 1.5f) {
  if (t < t0 || t > t0 + d) return 0;
  const float u = (float) (t - t0) / (float) d;
  return cosf(2 * PI_F * cycles * u) * (1 - u) * (1 - u);
}

// ---------------------------------------------------------------- 12 apple
// A branch lowered from the left; the apple hangs from its tip on the right, above a narrow basket. The branch
// bows, the stalk slips free, the apple drops and plugs the basket like a lid, shoulders proud of the rim.
static const int AP_X = 214, AP_RIM = 51;                    // apple centre column, the basket's rim (top of the lip)
static const int AP_REST_Y = AP_RIM - 58;                    // stamp top when sitting (row 58 at the rim)
static const int AP_STALK_U = 28, AP_STALK_V = 17;           // where the stalk meets the twig
inline void basket(Pen &p, int cx, int y) {
  // on a black backing (it hides what sits in it): the rim lip, a black line, a narrowing wicker body woven by a
  // black line across and three down
  box(p, cx - 19, y - 1, 39, 16, false);
  rbox(p, cx - 18, y, cx + 18, y + 3, 1);
  tri(p, cx - 16, y + 6, cx + 16, y + 6, cx - 12, y + 14);
  tri(p, cx + 16, y + 6, cx + 12, y + 14, cx - 12, y + 14);
  box(p, cx - 16, y + 9, 33, 2, false);
  for (int i = -1; i <= 1; i++) box(p, cx + 8 * i - 1, y + 6, 2, 9, false);
}
inline void apple(Pen &p, int32_t t, float out) {
  const int dyb = lower(t, 0, 700) - ri(60 * outk(out, 0, 0.7f));        // the branch: lowered in, raised out
  const int dyk = rise(t, 120, 680) + fall(out, 0.1f, 1.0f);              // the basket (and the apple once in it)
  // the bow of the branch: heavier and heavier, then it springs back up when the apple has gone
  const float sag = 8 * sg(t, 960, 420, E_IN) * (t < 1420 ? 1 : 0) + (t >= 1420 ? 8 * wob(t, 1420, 700, 1.5f) : 0);
  const float tipx = AP_X - 32 + AP_STALK_U, tipy = -7 + sag + dyb;
  // branch: from the left (behind the pad sign) bowing across the gap to the twig tip above the apple
  curve(p, 30, 8 + dyb, 140, 20 + dyb + sag * 2.6f, tipx, tipy, 4, 10);
  // two leaves hanging under the branch on the left screen
  leaf_at(p, 60, 10 + dyb + sag * 0.5f, 2.0f + 0.04f * sag, 20, 6.5f);
  leaf_at(p, 98, 14 + dyb + sag * 1.0f, 1.1f + 0.04f * sag, 20, 6.5f);
  // the apple: hanging (swaying a little as the branch bows), then falling, a squash on the rim, settled
  float ay, sy = 1, ang = 0;
  if (t < 1420) {
    ay = tipy - AP_STALK_V;
    ang = -0.05f * bump(t, 1000, 420);
  } else {
    const float f = sg(t, 1420, 240, E_IN);
    ay = lerp(-7 + 8 - AP_STALK_V, AP_REST_Y, f) + dyk;             // from where it hung (branch fully bowed)
    sy = 1 - 0.1f * bump(t, 1660, 200) + 0.04f * bump(t, 1860, 160);
  }
  blit(p, pv(ART_F_APPLE, SPAN_F_APPLE, 32, 63, AP_X, ay + 63, ang, 1 + (1 - sy) * 0.6f, sy));
  basket(p, AP_X, AP_RIM + dyk);
}

// ---------------------------------------------------------------- 13 banana
// Two bananas, one per glass. The right one's stalk leans under its own weight until two broad peel flaps flop
// down round its ankles; it stands up again, the hooked flesh standing in its peel. The left one stays whole.
static const int BN_LX = 56, BN_RX = 182;                    // stamp left edges
static const int BN_PIV_U = 11, BN_PIV_V = 62;               // the heel, where a banana stands
inline void banana_arc(float s, float &u, float &v, float &hw) {
  // the stamp's centre line (the FBANANA_ numbers: centre, radius, heel and tip angles) and its half-width at s (0 heel, 1 tip)
  const float a = (FBANANA_A0 + (FBANANA_A1 - FBANANA_A0) * s) * PI_F / 180;
  u = FBANANA_CX + FBANANA_RAD * cosf(a);
  v = FBANANA_CY + FBANANA_RAD * sinf(a);
  hw = FBANANA_W * powf(sinf(PI_F * (0.1f + 0.8f * s)), 0.6f);
}
inline void heel_mark(Pen &p, const Blit &b) {
  // a black line across the blunt heel, just above its end
  float u, v, hw, x0, y0, x1, y1;
  banana_arc(0.07f, u, v, hw);
  const float a = (FBANANA_A0 + (FBANANA_A1 - FBANANA_A0) * 0.07f) * PI_F / 180;
  where(b, u - cosf(a) * (hw + 1), v - sinf(a) * (hw + 1), x0, y0);
  where(b, u + cosf(a) * (hw + 1), v + sinf(a) * (hw + 1), x1, y1);
  lbar(p, x0, y0, x1, y1, 2, false);
}
static const float BN_CUT = 0.46f;                           // where the peel splits (along the arc)
inline void banana(Pen &p, int32_t t, float out) {
  const int dl = -ri(130 * (1 - sg(t, 0, 700, E_BACK))) - ri(140 * outk(out, 0, 1));
  const int dr = ri(140 * (1 - sg(t, 80, 700, E_BACK))) + ri(140 * outk(out, 0, 1));
  const int dy = 0;
  Blit l = pv(ART_F_BANANA, SPAN_F_BANANA, BN_PIV_U, BN_PIV_V, BN_LX + BN_PIV_U + dl, BN_PIV_V + dy);
  blit(p, l);
  heel_mark(p, l);
  // right: leans (clockwise, the tip going down to the right) under its own weight, wobbles, the flaps flop at 1400,
  // it stands up again with an overshoot
  float ang = 0.16f * sg(t, 960, 380, E_IN) + 0.03f * bump(t, 1200, 200);
  if (t >= 1400) ang = 0.19f * (1 - sg(t, 1400, 500, E_BACK));
  Blit r = pv(ART_F_BANANA, SPAN_F_BANANA, BN_PIV_U, BN_PIV_V, BN_RX + BN_PIV_U + dr, BN_PIV_V + dy, ang);
  if (t < 1400) {
    blit(p, r);
    heel_mark(p, r);
    return;
  }
  // peeled (drawn by code, standing up straight): the flesh rising out of the lower peel, hooked to the right at
  // the top, with a black edge; the two broad flaps hinged at the peel's rim, flopping from up along the flesh to
  // hanging down outside, a little bounce
  const float cx = BN_RX + 33 + dr, up = 1 - sg(t, 1400, 500, E_BACK);    // up: 1 still leaning, settles to 0
  const float lean = 10 * up;                                             // the top still leaning right at first
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i <= 10; i++) {
      const float s = (float) i / 10, r = 1 - s;
      // quadratic from the peel (cx, 48) up to the hooked top (cx + 9 + lean, 6)
      const float x = r * r * cx + 2 * r * s * (cx - 5) + s * s * (cx + 9 + lean);
      const float y = r * r * 48 + 2 * r * s * 20 + s * s * (6 + lean * 0.6f);
      const float w = 6.5f - 2.5f * s * s;
      disc(p, ri(x), ri(y), ri(w + (pass ? 0 : 2)), pass == 1);
    }
  // the lower peel: a cup round the bottom of the flesh, a black rim line
  rbox(p, ri(cx - 11), 45, ri(cx + 11), 63, 5, false);
  rbox(p, ri(cx - 9), 47, ri(cx + 9), 62, 4);
  const float k = sg(t, 1400, 300, E_IN), bo = 0.16f * wob(t, 1700, 400, 1.0f);
  for (int side = 0; side < 2; side++) {
    const float sgn = side ? 1.0f : -1.0f;
    const float hx = cx + 7 * sgn, hy = 48;
    // up along the flesh (-90 deg, a little out) to hanging down and out (90 deg -/+ 45 deg)
    const float a0 = -PI_F / 2 + 0.25f * sgn, a1 = PI_F / 2 - 0.8f * sgn;
    const float a = a0 + (a1 - a0) * k + sgn * bo;
    const float ex = hx + cosf(a) * 14, ey = hy + sinf(a) * 14;
    bar(p, hx, hy, ex, ey, 13, false);
    bar(p, hx, hy, ex, ey, 9);
    bar(p, ex, ey, ex + cosf(a) * 4, ey + sinf(a) * 4, 5);
  }
}

// ---------------------------------------------------------------- 14 orange
// A whole ball and a cut wheel roll in on the left; a loose wedge waits peel-down on the right. The wheel rocks
// back, rolls through the gap and jams against its own wedge like a wheel chock.
static const int OR_BALL_X = 46, OR_BALL_R = 20, OR_WX0 = 97, OR_WX1 = 216, OR_WY = 36, OR_WEDGE_X = 260;
inline void orange_ball(Pen &p, float x, int y, float a) {
  disc(p, ri(x), y, OR_BALL_R);
  // the peel's pores: dots turning with the ball; a shine on the upper left
  for (int i = 0; i < 6; i++) {
    const float b = a + i * 1.0472f, r = (i & 1) ? 9.0f : 14.0f;
    box(p, ri(x + cosf(b) * r), ri(y + sinf(b) * r), 2, 2, false);
  }
  for (int i = 0; i < 5; i++) {                                // shine: a short black arc
    const float b = 3.6f + i * 0.17f;
    box(p, ri(x + cosf(b) * 15) - 1, ri(y + sinf(b) * 15) - 1, 2, 2, false);
  }
}
// the cut wheel drawn by code (the same as its stamp: rind 4 px, black 2 px, six segments, black core) so it stays
// crisp while it turns; at rest (angle 0) the stamp itself is drawn
inline void orange_wheel(Pen &p, float x, float y, float a) {
  if (fabsf(a) < 0.001f) {
    blit(p, pv(ART_F_ORANGE, SPAN_F_ORANGE, 31.5f, 31.5f, x, y));
    return;
  }
  const int cx = ri(x - 0.5f), cy = ri(y - 0.5f);
  disc(p, cx, cy, 27);
  disc(p, cx, cy, 23, false);
  disc(p, cx, cy, 21);
  for (int k = 0; k < 3; k++) {
    const float b = a + PI_F / 2 + k * PI_F / 3, c = cosf(b) * 21, s = sinf(b) * 21;
    bar(p, cx - c, cy - s, cx + c, cy + s, 3, false);
  }
  disc(p, cx, cy, 4, false);
}
inline void wedge(Pen &p, int x, int y) {
  // a half slice lying on its peel: the lower half of a wheel, the cut face up (bottom at y)
  const int cy = y - 18;
  disc(p, x, cy, 18);
  disc(p, x, cy, 14, false);
  disc(p, x, cy, 12);
  bar(p, x, cy, x - 7, cy + 11, 3, false);
  bar(p, x, cy, x + 7, cy + 11, 3, false);
  disc(p, x, cy, 3, false);
  box(p, x - 19, cy - 19, 39, 19, false);
  box(p, x - 18, cy - 2, 37, 3);
}
inline void orange(Pen &p, int32_t t, float out) {
  const int dy = fall(out, 0, 0.9f);
  const float in = 150 * (1 - sg(t, 0, 760, E_OUT));                    // rolling in from the left
  // the wheel: rocks back, then rolls across (speeding up), jams and bounces off the wedge
  float wx = OR_WX0 - in;
  wx -= 7 * sg(t, 960, 220, E_OUT) * (1 - sg(t, 1180, 120, E_IN));
  wx += (OR_WX1 - OR_WX0) * sg(t, 1180, 440, E_IN);
  const float hit = wob(t, 1620, 420, 1.5f);
  wx -= 4 * (t >= 1620 ? (1 - sg(t, 1620, 400, E_OUT)) * fabsf(hit) : 0);
  // turned by the distance rolled; 0 where it rests at the end (the still picture is the stamp)
  const float wa = (wx - OR_WX1) / FORANGE_R;
  const int wd = t >= 1620 ? ri(3 * bump(t, 1620, 220)) : 0;             // the chock nudged by the hit
  wedge(p, OR_WEDGE_X + wd, 63 + rise(t, 100, 660) + dy);
  orange_wheel(p, wx + 0.5f, OR_WY + 0.5f + dy, wa);
  orange_ball(p, OR_BALL_X - in, 63 - OR_BALL_R + dy, -in / OR_BALL_R);
}

// ---------------------------------------------------------------- 15 strawberry
// A spoonful of cream on the right, its handle reaching onto the left. Above it hangs the berry by its cap; the cap
// stretches, the berry drops point-first into the cream, the handle kicks up; held waist-deep in a cream collar.
static const int SB_X = 226, SB_RIM = 55, SB_PIV_X = 203;
inline void spoon_bowl(Pen &p, int cx, int y, int rx, int ry) {
  oval(p, cx, y, (float) rx, (float) ry);
  box(p, cx - rx - 1, y - ry - 1, 2 * rx + 3, ry + 1, false);
  box(p, cx - rx, y - 1, 2 * rx + 1, 2);
}
inline void strawberry(Pen &p, int32_t t, float out) {
  const int ds = rise(t, 0, 700) + fall(out, 0, 1);                       // the spoon (and the berry once in it)
  // the handle: from the bowl's left end up to the left screen; kicks up when the berry lands
  const float kick = 0.10f * bump(t, 1600, 260) - 0.03f * bump(t, 1860, 200);
  const float ha = 0.075f + kick;                                         // rises toward the left
  const float hx = SB_PIV_X - cosf(ha) * 150, hy = SB_RIM + 1 + ds - sinf(ha) * 150;
  lbar(p, SB_PIV_X, SB_RIM + 1 + ds, hx, hy, 4);
  disc(p, ri(hx), ri(hy), 3);
  const int dip = ri(2 * bump(t, 1600, 260));
  // the berry (0.85 of its stamp): hangs by a stalk from the top, the cap just on the screen; the cap stretches;
  // it drops point first into the cream, waist-deep
  const float K = 0.85f;
  float y, sy = 1;                                                        // y: the top of the cap
  if (t < 1440) {
    y = 3 + lower(t, 60, 700);
    sy = 1 + 0.16f * sg(t, 960, 420, E_IN);
    lbar(p, SB_X, 0, SB_X, y + 2, 3);                                     // the stalk it hangs by
  } else {
    y = lerp(3, 10, sg(t, 1440, 160, E_IN)) + ds + dip;
    sy = 1 + 0.16f * (1 - sg(t, 1440, 120, E_OUT)) - 0.08f * bump(t, 1600, 180);
  }
  blit(p, pv(ART_F_STRAWBERRY, SPAN_F_STRAWBERRY, 32, FSTRAWBERRY_T, SB_X, y, 0, K * (1 - (sy - 1) * 0.5f), K * sy));
  // the bowl and the cream: a dome before, a scalloped collar round the berry after, edged in black
  spoon_bowl(p, SB_X, SB_RIM + ds + dip, 24, 9);
  const int cy = SB_RIM - 2 + ds + dip;
  if (t < 1600) {
    oval(p, SB_X, cy, 19, 6, false);
    oval(p, SB_X, cy, 17, 5);
    return;
  }
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < 5; i++) {
      const int x = SB_X - 18 + 9 * i, yy = cy - 3 + ((i == 0 || i == 4) ? 2 : 0);
      disc(p, x, yy, pass ? 5 : 7, pass == 1);
    }
  box(p, SB_X - 22, cy - 1, 45, 4);                                       // the cream filling the bowl below the scallops
}

// ---------------------------------------------------------------- 16 grapes
// A bunch on the right, three over two, room for one more. A leaf ramp on the left with one loose grape; the leaf
// sags and tips, the grape rolls off, behind the gap, and clicks into place as the point of the bunch.
static const int GR_X = 196, GR_Y = -4;                       // the bunch stamp's top-left
static const int GR_SPOT_X = GR_X + 32, GR_SPOT_Y = GR_Y + 57; // the sixth grape's place
static const int GL_BX = 52, GL_BY = 44, GL_LEN = 60;         // the leaf's base, its length
inline void grapes(Pen &p, int32_t t, float out) {
  const int db = lower(t, 0, 700) - ri(70 * outk(out, 0, 1));             // the bunch
  const int dl = rise(t, 80, 700) - ri(70 * outk(out, 0.1f, 1));          // the leaf (lifted out too)
  // the leaf's angle: slightly up, sags, tips, springs back after the grape has gone
  float a = -0.1f + 0.30f * sg(t, 960, 360, E_IN) + 0.22f * sg(t, 1320, 160, E_IN);
  if (t >= 1500) a = lerp(0.42f, 0.08f, sg(t, 1500, 400, E_BACK));
  // stem from below, the leaf on it
  lbar(p, GL_BX, GL_BY + dl + 22, GL_BX, GL_BY + dl, 3);
  leaf_at(p, GL_BX, GL_BY + dl, a, GL_LEN, 12);
  {                                                            // two side veins
    const float c = cosf(a), s = sinf(a);
    for (int k = 0; k < 2; k++) {
      const float d = 20.0f + 14 * k, x = GL_BX + c * d, y = GL_BY + dl + s * d;
      lbar(p, x, y, x + c * 7 + s * 6, y + s * 7 - c * 6, 2, false);
      lbar(p, x, y, x + c * 7 - s * 6, y + s * 7 + c * 6, 2, false);
    }
  }
  // the bunch: a little jump when the grape clicks in
  const int click = t >= 1800 ? -ri(2 * bump(t, 1800, 160)) : 0;
  blit(p, at(ART_F_GRAPES, SPAN_F_GRAPES, GR_X, GR_Y + db + click));
  // the loose grape: on the leaf, rolling down it, off the tip, an arc behind the gap, into its place
  const float c = cosf(a), s = sinf(a);
  float gx, gy;
  if (t < 1500) {
    const float d = 18 + 34 * sg(t, 1220, 280, E_IN);
    gx = GL_BX + c * d + s * 12;
    gy = GL_BY + dl + s * d - c * 12;
  } else {
    const float d = 52, u = sg(t, 1500, 300, E_LIN);
    const float x0 = GL_BX + c * d + s * 12, y0 = GL_BY + s * d - c * 12;
    gx = lerp(x0, GR_SPOT_X, u);
    gy = lerp(y0, GR_SPOT_Y, u) - 22 * sinf(PI_F * u);
    if (t >= 1800) gy = GR_SPOT_Y + click - ri(1 * bump(t, 1800, 160));
    gy += db;
  }
  grape(p, gx, gy);
}

// ---------------------------------------------------------------- 17 pear
// A long platter across the gap. One pear upright on the left; its twin lying on its side on the right. It rocks
// up as if to stand on its stalk, overbalances and plants its bottom beside its twin. Both upright.
static const int PR_LX = 92, PR_RX = 214, PR_TOP = 59;        // pear centres, the platter's top
static const float PR_BU = 32, PR_BV = 50;                    // the pivot in the stamp: the middle of the round bottom
inline float pear_low(float ang) {
  // how far below the pivot the lowest point of the pear is, turned by ang: the bottom (r 14), the neck, the stalk
  const float c = cosf(ang), s = sinf(ang);
  float lo = 13.5f;
  const float ny = s * -3 + c * -20 + 7, sy = s * -8 + c * -36 + 1;
  if (ny > lo) lo = ny;
  if (sy > lo) lo = sy;
  return lo;
}
inline void pear(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 720) + fall(out, 0, 1);
  // the platter, with its ends turned up
  lbar(p, 34, PR_TOP + 1 + dy, 268, PR_TOP + 1 + dy, 3);
  disc(p, 33, PR_TOP - 1 + dy, 2);
  disc(p, 268, PR_TOP - 1 + dy, 2);
  blit(p, pv(ART_F_PEAR, SPAN_F_PEAR, PR_BU, PR_BV, PR_LX, PR_TOP - 0.5f - 13.5f + dy));
  // the twin's angle: lying (stalk to the right), rocks up onto its stalk, overbalances back, plants its bottom
  float a = PI_F / 2 + 0.85f * sg(t, 960, 360, E_OUT);
  a += 0.06f * bump(t, 1320, 120);
  if (t >= 1420) a = lerp(PI_F / 2 + 0.85f, 0, sg(t, 1420, 380, E_IN));
  if (t >= 1800) a = -0.16f * wob(t, 1800, 500, 1.0f);
  const float x = PR_RX - 10 * clampf(a / (PI_F / 2), 0, 1.6f);
  blit(p, pv(ART_F_PEAR, SPAN_F_PEAR, PR_BU, PR_BV, x, PR_TOP - 0.5f - pear_low(a) + dy, a));
}

// ---------------------------------------------------------------- 18 watermelon
// A slice on the left, a smaller slice on the right. The big one rocks hard on its rind and spits a pip over the
// gap; it sticks point-down in the small one's flesh.
static const int WM_X = 56, WM_RX = 222;                     // the slice's stamp left; the small slice's centre
inline void pip(Pen &p, float x, float y, float a, bool on) {
  // a teardrop, point along a (radians, 0 = right)
  const float c = cosf(a), s = sinf(a);
  disc(p, ri(x), ri(y), 3, on);
  tri(p, ri(x - s * 3.2f), ri(y + c * 3.2f), ri(x + s * 3.2f), ri(y - c * 3.2f), ri(x + c * 7.5f), ri(y + s * 7.5f), on);
}
inline void watermelon(Pen &p, int32_t t, float out) {
  const float k = outk(out, 0, 1);
  const float dl = -140 * (1 - sg(t, 0, 700, E_BACK)) - 150 * k, dr = 140 * (1 - sg(t, 80, 700, E_BACK)) + 150 * k;
  // rocks back, then hard forward (the spit at 1360), then back upright with a wobble
  float a = -0.16f * sg(t, 960, 220, E_OUT) * (1 - sg(t, 1180, 160, E_IN)) + 0.26f * bump(t, 1200, 360);
  a += 0.12f * wob(t, 1560, 600, 1.5f) * (t >= 1560 ? 1 : 0);
  Blit b = pv(ART_F_MELON, SPAN_F_MELON, 32, 63, WM_X + 32 + dl, 63.5f, a);
  blit(p, b);
  float px, py;
  where(b, FMELON_PIP2_U, FMELON_PIP2_V, px, py);
  // the catcher: a second, smaller slice on the right
  const float K2 = 0.72f;
  Blit c = pv(ART_F_MELON, SPAN_F_MELON, 32, 63, WM_RX + dr, 63.5f, 0, K2, K2);
  blit(p, c);
  if (t < 1360) {
    pip(p, px, py - 1, PI_F / 2 + a + 0.3f, false);                       // still in the flesh, black
    return;
  }
  // in flight: white, spinning, on an arc; then stuck point-down in the small slice's flesh (black on white)
  float tx, ty;
  where(c, 38, 42, tx, ty);
  const float u = sg(t, 1360, 420, E_LIN);
  if (u < 1) {
    const float x = lerp(px, tx, u), y = lerp(py, ty - 10, u) - 34 * sinf(PI_F * u);
    pip(p, x, y, PI_F / 2 + 6 * PI_F * u, true);
    return;
  }
  const float sink = 10 * sg(t, 1780, 120, E_OUT);
  const float tilt = 0.25f * wob(t, 1780, 400, 1.5f);
  pip(p, tx, ty - 10 + sink, PI_F / 2 + tilt, false);
}

// ---------------------------------------------------------------- 19 lemon
// A long lemon lowered onto a press on the left; the press's spout on the right above a tiny glass. The press
// bears down until one enormous drop swells at the spout and fills the glass in one plop.
static const int LM_X = 84, LM_TRAY = 47, LM_SP_X = 202, LM_GL_Y = 49;    // lemon centre, tray top, spout, glass top
static const float LM_K = 1.0f;
inline void lemon(Pen &p, int32_t t, float out) {
  const int ds = rise(t, 0, 680) + fall(out, 0, 1);                       // the press and the glass
  const int dg = rise(t, 100, 680) + fall(out, 0.1f, 1);
  // the plate: comes down at 960, squeezes, goes back up from 1700
  const float press = sg(t, 960, 400, E_IN) * (1 - sg(t, 1700, 300, E_OUT));
  const float sq = 1 - 0.24f * press + (t >= 1700 ? 0.06f * wob(t, 1850, 450, 1.0f) : 0);
  const int lt = lower(t, 0, 640);                                        // the lemon comes down onto the tray
  const float lh = (FLEMON_B + 1 - FLEMON_T) * LM_K;                      // lemon height
  blit(p, pv(ART_F_LEMON, SPAN_F_LEMON, 32, FLEMON_B + 1, LM_X, LM_TRAY - 2 + ds + lt, 0, LM_K * (1 + (1 - sq) * 0.45f),
             LM_K * sq));
  // the press: tray, pedestal, foot; plate on its screw rod from the top
  rbox(p, LM_X - 30, LM_TRAY + ds, LM_X + 30, LM_TRAY + 3 + ds, 1);
  box(p, LM_X - 3, LM_TRAY + 4 + ds, 7, 20, true);
  rbox(p, LM_X - 14, 61 + ds, LM_X + 14, 63 + ds, 1);
  const int py = ri(LM_TRAY - 2 - lh * sq) - 6 + ds + lt;
  rbox(p, LM_X - 22, py, LM_X + 22, py + 3, 1);
  box(p, LM_X - 2, 0, 5, py > 0 ? py : 0);
  // the spout: a pipe from the tray across the gap, turning down above the glass
  lbar(p, LM_X + 30, LM_TRAY + 1 + ds, LM_SP_X, LM_TRAY + 1 + ds, 3);
  box(p, LM_SP_X - 2, LM_TRAY + ds, 4, 5);
  // the glass: a tiny tumbler, empty (black inside) until the drop lands, then full
  const int gx = LM_SP_X, gy = LM_GL_Y + dg;
  box(p, gx - 10, gy, 3, 15);
  box(p, gx + 8, gy, 3, 15);
  box(p, gx - 10, gy + 12, 21, 3);
  const float fill = sg(t, 1640, 100, E_OUT);                             // the juice: inside the walls, a black line between
  if (fill > 0) box(p, gx - 5, ri(gy + 10 - 8 * fill), 11, ri(8 * fill));
  // the drop: swells at the spout, falls, plops; a little splash
  if (t >= 1300 && t < 1640) {
    const float sw = sg(t, 1300, 220, E_OUT), f = sg(t, 1520, 120, E_IN);
    const float r = 1 + 4 * sw, y = LM_TRAY + 6 + ds + r + f * (gy + 6 - (LM_TRAY + 6 + ds + r));
    disc(p, LM_SP_X, ri(y), ri(r));
    tri(p, ri(LM_SP_X - r * 0.8f), ri(y - r * 0.5f), ri(LM_SP_X + r * 0.8f), ri(y - r * 0.5f), LM_SP_X, ri(y - r * 1.9f));
  }
  if (t >= 1640 && t < 1960) {
    const float u = sg(t, 1640, 320, E_LIN), h = 12 * sinf(PI_F * u);
    disc(p, ri(gx - 7 - 8 * u), ri(gy - h), 1);
    disc(p, ri(gx + 7 + 8 * u), ri(gy - h), 1);
  }
}

// ---------------------------------------------------------------- 20 cherry
// Two cherries on joined stalks hanging over a peg; the fork at x 185. The long stalk reaches a big cherry on the
// left (behind the gap), the short one a small cherry on the right. The heavy one pulls the fork askew until its
// little partner hangs high in the air.
static const int CH_FX = 185, CH_FY = 13;
static const float CH_BIG = 0.8f, CH_SMALL = 0.46f;
static const int CH_DIMPLE_V = 15;                            // where a stalk meets a cherry (stamp row)
inline void cherry_fork(Pen &p, float k, int dy, float bx, float by, float sx, float sy, bool clue) {
  // the stalks from the fork to the two cherries, a little leaf at the fork; k = how askew (leaf turns)
  const float fx = CH_FX, fy = CH_FY + dy;
  if (!clue) curve(p, fx, fy, 150, fy - 12 + 8 * k, bx, by, 3, 10);
  else curve(p, fx, fy, 150, fy - 12, bx, by, 3, 10, 0, 0.2f);
  curve(p, fx, fy, fx + 12 - 4 * k, fy - 4 - 4 * k, sx, sy, 3, 5);
  leaf_at(p, fx + 1, fy - 1, -0.45f - 0.35f * k, 17, 5.5f);
}
inline void cherry(Pen &p, int32_t t, float out) {
  const int dy = lower(t, 0, 760) - ri(70 * outk(out, 0, 1));
  // askew: 0 balanced, 1 the big one down, the small one high; with an overshoot and a dangle
  const float k = sg(t, 960, 500, E_BACK) + 0.08f * wob(t, 1460, 700, 2.0f) * (t >= 1460 ? 1 : 0);
  const float bx = 104 - 3 * k, by = 22 + 9 * k + dy, sx = 216 - 8 * k, sy = 27 - 15 * k + dy;
  // the peg: a round knob under the fork, seen end on
  disc(p, CH_FX, CH_FY + 6 + dy, 4);
  cherry_fork(p, k, dy, bx, by, sx, sy, false);
  const float swing = 0.15f * wob(t, 1300, 900, 2.0f) * (t >= 1300 ? 1 : 0);
  blit(p, pv(ART_F_CHERRY, SPAN_F_CHERRY, 32, CH_DIMPLE_V, bx, by, -swing * 0.5f, CH_BIG, CH_BIG));
  blit(p, pv(ART_F_CHERRY, SPAN_F_CHERRY, 32, CH_DIMPLE_V, sx, sy, swing, CH_SMALL, CH_SMALL));
}

// ---------------------------------------------------------------- 21 pineapple
// A squat pineapple on the left, three stacked pineapple rings on the right. The body squashes under its crown,
// springs upright and sends the crown across the gap; it lands cockeyed on the rings.
static const int PN_X = 90, PN_RX = 224;                      // body centre, rings centre
static const int PN_RING_TOP = 41;                            // centre of the top ring
inline void ring_slice(Pen &p, int x, int y) {
  oval(p, x, y, 21, 8, false);
  oval(p, x, y, 19, 6);
  oval(p, x, y - 1, 7, 2.5f, false);
}
inline void pineapple(Pen &p, int32_t t, float out) {
  const int dy = rise(t, 0, 720) + fall(out, 0, 1);
  const int dr = rise(t, 100, 700) + fall(out, 0.1f, 1);
  // the body a little larger than its stamp; squash, spring up (overshoot), settle
  const float K = 1.1f;
  float sy = 1 - 0.18f * sg(t, 960, 340, E_IN);
  if (t >= 1300) sy = 0.82f + 0.18f * sg(t, 1300, 300, E_BACK);
  const float sx = 1 + (1 - sy) * 0.6f;
  blit(p, pv(ART_F_PINE_BODY, SPAN_F_PINE_BODY, 32, 63, PN_X, 63.5f + dy, 0, K * sx, K * sy));
  for (int i = 0; i < 3; i++) ring_slice(p, PN_RX, PN_RING_TOP + 16 - 8 * i + dr);
  // the crown: on the body (follows the squash); the spring sends it straight up at 1360, it flips once and lands
  // back on its own body with a bounce and a wobble: a whole pineapple in the held picture
  const float body_top = 63.5f - (63 - FPINE_T) * K * sy + dy;
  float cx = PN_X, cy = body_top + 4, ca = 0;
  if (t >= 1360 && t < 1780) {
    const float u = sg(t, 1360, 420, E_LIN);
    cx = PN_X + 8 * sinf(PI_F * u);
    cy = body_top + 4 - 44 * sinf(PI_F * u);
    ca = -2 * PI_F * (1 - u);
  } else if (t >= 1780) {
    cy = body_top + 4 - 2 * bump(t, 1780, 160);
    ca = 0.16f * wob(t, 1780, 420, 1.0f);              // lands with a wobble, then sits straight (crisp)
  }
  blit(p, pv(ART_F_PINE_CROWN, SPAN_F_PINE_CROWN, 32, 61, cx, cy, ca));
}

// ---------------------------------------------------------------- 22 blueberry
// A squat berry with an enormous black blossom star rolls in on the left; white toast rises on the right. The
// berry rocks back, turns and presses its blossom into the toast, recoils to the left: its matching black print.
static const int BB_X0 = 88, BB_Y = 41;                       // berry centre on the left
static const int TS_X = 236, TS_Y = 40;                       // toast centre
inline void toast(Pen &p, int x, int y) {
  // a slice of bread: a domed top wider than the body; white crust, a black line, the white crumb
  for (int k = 0; k < 3; k++) {
    const int in = k == 0 ? 0 : (k == 1 ? 3 : 5);
    oval(p, x, y - 9, 27.0f - in, 12.5f - in, k != 1);
    rbox(p, x - 22 + in, y - 9, x + 22 - in, y + 21 - in, k == 0 ? 4 : 2, k != 1);
  }
}
inline Blit berry_print(float x, float y, float sx) {
  Blit b = pv(ART_F_BLUEBERRY, SPAN_F_BLUEBERRY, 31.5f, 34, x, y, 0, sx, 1);
  b.u0 = 18;
  b.u1 = 45;
  b.v0 = 15;
  b.v1 = 44;
  return b;
}
inline void blueberry(Pen &p, int32_t t, float out) {
  const int dy = fall(out, 0, 1), dt = rise(t, 80, 700) + fall(out, 0.1f, 1);
  toast(p, TS_X, TS_Y + dt);
  if (t >= 1500) print_holes(p, berry_print(TS_X, TS_Y + 6 + dt, 1));
  // the berry: rolls in, rocks back, slides over (turning its back to us), presses, recoils (turning back)
  float x = BB_X0 - 150 * (1 - sg(t, 0, 760, E_OUT)), ang = 0.12f * sinf(t * 0.02f) * (1 - sg(t, 0, 760));
  float turn = 0, sc = 1;
  ang -= 0.14f * bump(t, 960, 300);
  if (t >= 1140) {
    x = lerp(BB_X0, TS_X, sg(t, 1140, 300, E_IN));
    turn = PI_F * sg(t, 1140, 300, E_SMOOTH);
  }
  if (t >= 1440) sc = 1 - 0.08f * bump(t, 1440, 200);
  if (t >= 1600) {
    x = lerp(TS_X, BB_X0, sg(t, 1600, 520, E_BACK));
    turn = PI_F + PI_F * sg(t, 1600, 360, E_SMOOTH);
  }
  const float c = cosf(turn), w = fabsf(c) < 0.06f ? 0.06f : fabsf(c);
  oval(p, ri(x), BB_Y + 1 + dy, (27 * w + 2) * sc, 24 * sc, false);              // black edge (reads on the toast)
  if (c < 0) {
    oval(p, ri(x), BB_Y + 1 + dy, 27 * w * sc, 22 * sc);                          // its back: plain
  } else {
    blit(p, pv(ART_F_BLUEBERRY, SPAN_F_BLUEBERRY, 31.5f, 34, x, BB_Y + 0.5f + dy, ang, w * sc, sc));
  }
}

// ---------------------------------------------------------------- 23 kiwi
// A kiwi half on the left, cut face forward. A teaspoon comes in from the right, digs under the flesh and levers
// the whole middle out in one big spoonful: the empty skin on the left, the seed face upright on the spoon right.
static const int KW_X = 92, KW_SX = 226, KW_SY = 58;          // kiwi centre; the spoon's bowl at the end
inline void teaspoon(Pen &p, float x, float y, float a) {
  // the bowl (x, y) and the handle going up and to the right at angle a
  const float c = cosf(a), s = sinf(a);
  oval(p, ri(x), ri(y), 10, 4);
  lbar(p, x + 8 * c, y + 8 * s, x + 44 * c, y + 44 * s, 3);
}
inline void kiwi(Pen &p, int32_t t, float out) {
  const int dk = rise(t, 0, 720) + fall(out, 0, 0.9f), dm = fall(out, 0.1f, 1);
  // the spoon: in from the right to the edge of the flesh, digs in, scoops out one spoonful and carries it across
  const float ex = KW_X + 13, ey = 37 + dk;                              // where the spoon digs (the right edge)
  float bx = 340, by = 40, ha = -0.55f;
  bool scoop = false;
  if (t < 1240) {
    const float u = sg(t, 960, 280, E_OUT);
    bx = lerp(340, ex + 4, u);
    by = lerp(30, ey + 2, u);
  } else if (t < 1400) {
    const float u = sg(t, 1240, 160, E_IN);
    bx = ex + 4 - 5 * u;
    by = ey + 2 + 3 * u;
    ha = -0.55f - 0.35f * u;
  } else {
    const float u = sg(t, 1400, 440, E_SMOOTH);
    bx = lerp(ex - 1, KW_SX, u);
    by = lerp(ey + 5, KW_SY, u) - 30 * sinf(PI_F * u);
    ha = -0.9f + 0.35f * u;
    if (t >= 1840) {
      bx = KW_SX;
      by = KW_SY - 2 * bump(t, 1840, 200);
    }
    by += dm;
    scoop = true;
  }
  // the cut face, big, in its skin; once the spoonful is out, a bite-shaped hollow at its right edge (the skin is
  // drawn after it, so its rim stays whole)
  blit(p, pv(ART_F_KIWI_MID, SPAN_F_KIWI_MID, 32, 33, KW_X, 33 + dk));
  if (t >= 1400) {
    disc(p, ri(ex), ri(ey - 5), 5, false);
    disc(p, ri(ex), ri(ey + 4), 5, false);
  }
  blit(p, pv(ART_F_KIWI_SHELL, SPAN_F_KIWI_SHELL, 32, 32, KW_X, 33 + dk));
  if (t < 960) return;
  teaspoon(p, bx, by, ha);
  if (scoop) {                                                           // the spoonful: green flesh and a seed
    oval(p, ri(bx), ri(by - 4), 11, 6, false);
    oval(p, ri(bx), ri(by - 4), 9, 5);
    disc(p, ri(bx - 3), ri(by - 5), 2, false);
    disc(p, ri(bx + 4), ri(by - 4), 1, false);
  }
}

// ---------------------------------------------------------------- clue
// The named part at drawing size, still, two pixels from an inner edge; k = 1 shown, toward 0 it slides into the gap.
struct FClue {
  const uint8_t *art;
  const uint8_t *span;
  uint8_t u0, v0, u1, v1;
  bool right;
  int8_t y;             // stage y of the stamp's top row
  float s;              // scale
};
inline bool fruit_clue_win(uint8_t a, FClue &w) {
  switch (a) {
    case APPLE: w = {ART_F_APPLE, SPAN_F_APPLE, 11, 12, 53, 36, true, 2, 1}; return true;
    case BANANA: w = {ART_F_BANANA, SPAN_F_BANANA, 36, 1, 61, 34, false, 8, 1}; return true;
    case ORANGE: w = {ART_F_ORANGE, SPAN_F_ORANGE, 30, 5, 58, 58, false, 4, 1}; return true;
    case STRAWBERRY: w = {ART_F_STRAWBERRY, SPAN_F_STRAWBERRY, 11, 17, 52, 38, true, 2, 1}; return true;
    case GRAPES: w = {ART_F_GRAPES, SPAN_F_GRAPES, 6, 3, 58, 37, true, GR_Y, 1}; return true;
    case PEAR: w = {ART_F_PEAR, SPAN_F_PEAR, 17, 14, 40, 46, false, -5, 1}; return true;
    case WATERMELON: w = {ART_F_MELON, SPAN_F_MELON, 11, 36, 36, 63, false, 0, 1}; return true;
    case LEMON: w = {ART_F_LEMON, SPAN_F_LEMON, FLEMON_L, FLEMON_T, 33, FLEMON_B, true, 8, LM_K}; return true;
    case PINEAPPLE: w = {ART_F_PINE_CROWN, SPAN_F_PINE_CROWN, FCROWN_L, FCROWN_T, FCROWN_R, FCROWN_B, false, -10, 1}; return true;
    case BLUEBERRY: w = {ART_F_BLUEBERRY, SPAN_F_BLUEBERRY, 5, 12, 46, 52, false, 7, 1}; return true;
    case KIWI: w = {ART_F_KIWI_MID, SPAN_F_KIWI_MID, 17, 9, 46, 34, true, 6, 1}; return true;
    default: return false;
  }
}
inline void more_draw(Pen &p, uint8_t a, int32_t t, float out);   // zoo_more.h (things 24..35, included at the end)
inline void more_clue(Pen &p, uint8_t a, float k);
inline void fruit_clue(Pen &p, uint8_t a, float k) {
  if (a >= 24) { more_clue(p, a, k); return; }
  const float in = 40 * (1 - k);
  if (a == CHERRY) {                                           // the forked stalk with its leaf, beside the gap
    const int dx = GAP_R + 6 - CH_FX - ri(in);
    Pen q{p.it, p.ox - dx};                                    // the same drawing, moved left by dx
    if (p.ox != RIGHT0) return;
    disc(q, CH_FX, CH_FY + 6 + 8, 4);
    cherry_fork(q, 0, 8, 104, 27, 216, 30, true);
    return;
  }
  FClue w;
  if (!fruit_clue_win(a, w)) return;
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
}

// ---------------------------------------------------------------- the turn
inline void fruit_draw(Pen &p, uint8_t a, int32_t t, float out) {
  switch (a) {
    case APPLE: apple(p, t, out); break;
    case BANANA: banana(p, t, out); break;
    case ORANGE: orange(p, t, out); break;
    case STRAWBERRY: strawberry(p, t, out); break;
    case GRAPES: grapes(p, t, out); break;
    case PEAR: pear(p, t, out); break;
    case WATERMELON: watermelon(p, t, out); break;
    case LEMON: lemon(p, t, out); break;
    case CHERRY: cherry(p, t, out); break;
    case PINEAPPLE: pineapple(p, t, out); break;
    case BLUEBERRY: blueberry(p, t, out); break;
    case KIWI: kiwi(p, t, out); break;
    default: more_draw(p, a, t, out); break;
  }
}

}  // namespace zoo

#include "zoo_more.h"
