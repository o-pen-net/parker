// "One Wheel Short": what the two screens show during the William Tell show (44.0 s), on the picture engine
// (story.h) with its pony and chick.
//
// A chick has a soapbox car with a wheel missing (right screen); a pony bowls a spare wheel across to him (left
// screen, then through the tyre arch at the inner edges), pushes it up the ramp, seats it on the big chord (35.18),
// the car drives, and they touch noses on the last glint (43.0). The show's lights and its door and gate moves are
// not here: they stay in the show's own score (make_shows.py, score_william_tell).
//
// Everything is a function of t_ms alone (plus tables), no state, no dynamic allocation, every triangle through
// stage::tri() (the engine's bar, disc and box). Nothing is drawn across the post: an actor is whole on its panel
// and the crossing at 25.12 hides pony and wheel for story::CROSS_MS (eleven refreshes). Every cut, pose change
// and landing sits on a time of the track (the direction's marks).
#pragma once
#include <cmath>
#include <cstdint>
#include "story.h"
#include "story_tell_art.h"

namespace tell {
static const uint32_t LENGTH_MS = 44042;          // the track's length

namespace detail {
using story::Actor;
using story::Breath;
using story::Fx;
using story::Key;
using story::Placed;
using story::Spr;
using story::place;
using story::sprite;
using story::GLIDE;
using story::HOLD;
using story::HOP;
using story::WALK;
using story::MIR;
using story::OFF;
using story::PL;
using story::PR;
using stage::Pen;
using stage::bar;
using stage::box;
using stage::disc;
using stage::lerp;
using stage::ri;

static const float TELL_PI = 3.14159265f;
static const uint32_t END_MS = 44000;              // black from the end of the last chord
static const uint32_t CUT_LANE = 16340, CROSS_T = 25120, CUT_BACK = 26020, CUT_WIDE = 32000, CHORD = 35180;
static const uint32_t CUT_DRIVE = 36360, LEFT_BLACK = 42180, TOUCH = 43000;
static const uint32_t REVEAL = CROSS_T + story::CROSS_MS;   // 26037: the pony lands inside the right-hand arch
static const int PY = 57 - 62;                     // canvas y that stands a 64 px animal on the floor (row 58)
static const float WR = 11.0f;                     // the wheel's radius

// ---------------------------------------------------------------- the pony (animals_art.h + four new poses)
enum PonyPose : uint8_t { P_AWAKE = 0, P_READY, P_NEIGH, P_STEP, P_STEP2, P_GATHER, P_REACH, P_LAND, P_PUSH, P_LIFT };
static const Spr *const PONY[] = {&story::pony_awake, &story::pony_ready, &story::pony_neigh, &story::pony_step,
                                  &story::pony_step2, &tpony_gather, &tpony_reach, &tpony_land, &tpony_push,
                                  &tpony_lift};
// x moves only while he is in the air or walking: a LAND key glides in, the bearing hoof is then pinned (HOLD)
static const Key PONY_KEYS[] = {
    // 0 to 5.42, the trumpet call: feet planted beside the rack, head low; 2.58 the head comes up to listen
    {0, P_READY, PL, -2, PY, HOLD},
    {2580, P_AWAKE, PL, -2, PY, HOLD},
    // 5.42 to 10.5, the horns: the neigh, two hoof stamps, he noses the spare free and follows it
    {5420, P_NEIGH, PL, -2, PY, HOLD},
    {6420, P_STEP, PL, -2, PY, HOLD},              // left hoof
    {6620, P_STEP2, PL, 1, PY, GLIDE},             // right hoof
    {7180, P_PUSH, PL, 6, PY, GLIDE},              // noses the tyre free
    {7400, P_AWAKE, PL, 6, PY, HOLD},
    {7780, P_AWAKE, PL, 6, PY, HOLD},
    {8740, P_PUSH, PL, 24, PY, WALK},              // walks after it; 8.74 catches it with his muzzle
    // 10.5 to 11.71 the held breath: on 10.5 one forehoof lifts (black beneath it), nose to rim, still
    {10500, P_LIFT, PL, 24, PY, HOLD},
    // 11.71 to 16.33 the quiet gallop; on each landing the rim rolls on ahead of his muzzle
    {11710, P_LAND, PL, 24, PY, HOLD},             // push off
    {12110, P_STEP, PL, 26, PY, GLIDE},
    {12480, P_STEP2, PL, 28, PY, GLIDE},
    {12860, P_GATHER, PL, 28, PY, HOLD},           // gathers his knees
    {13060, P_REACH, PL, 28, PY - 3, HOLD},        // stretches out
    {13260, P_LAND, PL, 34, PY, GLIDE},            // lands
    {13630, P_STEP, PL, 34, PY, HOLD},
    {14020, P_STEP2, PL, 34, PY, HOLD},
    {14420, P_GATHER, PL, 34, PY, HOLD},
    {14600, P_REACH, PL, 34, PY - 3, HOLD},
    {14820, P_LAND, PL, 40, PY, GLIDE},
    {15200, P_STEP, PL, 40, PY, HOLD},
    {15580, P_STEP2, PL, 40, PY, HOLD},
    {15960, P_GATHER, PL, 40, PY, HOLD},
    // 16.34 to 26.02, the full gallop along the lane (the camera follows him: posts and ground go by). A stride
    // is two beats: he lands on one beat, gathers on the attack between if there is one, is in the air on the next
    {16340, P_LAND, PL, 6, PY, HOLD},
    {16540, P_GATHER, PL, 6, PY, HOLD},
    {16750, P_REACH, PL, 6, PY - 3, HOLD},
    {17140, P_LAND, PL, 6, PY, GLIDE},
    {17320, P_GATHER, PL, 6, PY, HOLD},
    {17520, P_REACH, PL, 6, PY - 3, HOLD},
    {17930, P_LAND, PL, 6, PY, GLIDE},
    {18320, P_REACH, PL, 6, PY - 3, HOLD},
    {18720, P_LAND, PL, 6, PY, GLIDE},
    {19100, P_REACH, PL, 6, PY - 3, HOLD},         // the wheel runs a whole tyre ahead, down the dip
    {19500, P_LAND, PL, 10, PY, GLIDE},
    {19890, P_REACH, PL, 10, PY - 3, HOLD},
    {20270, P_LAND, PL, 16, PY, GLIDE},
    {20670, P_REACH, PL, 16, PY - 3, HOLD},
    {21060, P_LAND, PL, 22, PY, GLIDE},
    {21480, P_REACH, PL, 28, PY - 3, GLIDE},       // catches up
    {21860, P_LAND, PL, 28, PY, GLIDE},
    {22260, P_PUSH, PL, 30, PY, GLIDE},            // one good shove
    {22630, P_LAND, PL, 30, PY, HOLD},
    {23050, P_REACH, PL, 30, PY - 3, HOLD},
    {23440, P_LAND, PL, 34, PY, GLIDE},
    {23840, P_REACH, PL, 34, PY - 3, HOLD},
    {24240, P_LAND, PL, 38, PY, GLIDE},
    {24650, P_REACH, PL, 38, PY - 3, HOLD},
    {CROSS_T, P_REACH, OFF, 38, PY - 3, HOLD},     // into the arch with the wheel: hidden for eleven refreshes
    // right screen, close on the foot of the ramp
    {REVEAL, P_LAND, PR, 0, PY, HOLD},             // lands inside the matching arch, wheel ahead
    {26400, P_STEP, PR, 0, PY, HOLD},
    {26800, P_STEP2, PR, 4, PY, GLIDE},
    {27210, P_STEP, PR, 8, PY, GLIDE},
    {27620, P_STEP2, PR, 12, PY, GLIDE},
    {28020, P_STEP, PR, 14, PY, GLIDE},
    {28800, P_AWAKE, PR, 14, PY, HOLD},            // the wheel rolls back against his chest
    {29200, P_PUSH, PR, 14, PY, HOLD},             // nose low, he pushes
    {CUT_WIDE, P_PUSH, PR, 33, PY, GLIDE},
    // the wide: the chick waits at the top
    {CUT_WIDE, P_PUSH, PR, -1, PY, HOLD},
    {34640, P_PUSH, PR, 2, PY, GLIDE},             // the spoke upright, three px short of the peg; held
    {CHORD, P_PUSH, PR, 6, PY, HOLD},              // one push seats the wheel
    // the drive: the camera follows the car; he runs alongside for four footfalls, then walks
    {CUT_DRIVE, P_REACH, PR, 0, PY - 3, HOLD},
    {36680, P_LAND, PR, 0, PY, HOLD},
    {37000, P_REACH, PR, 0, PY - 3, HOLD},
    {37400, P_LAND, PR, 0, PY, HOLD},
    {37790, P_REACH, PR, 0, PY - 3, HOLD},
    {38200, P_LAND, PR, 0, PY, HOLD},              // the car coasts
    {38580, P_STEP, PR, 1, PY, HOLD},
    {39000, P_STEP2, PR, 2, PY, GLIDE},
    {39380, P_STEP, PR, 3, PY, GLIDE},
    {39790, P_STEP2, PR, 4, PY, GLIDE},
    {40210, P_STEP, PR, 5, PY, GLIDE},
    {40600, P_STEP2, PR, 6, PY, GLIDE},
    {40980, P_AWAKE, PR, 6, PY, HOLD},             // stops with the car
    {42180, P_READY, PR, 10, PY, HOLD},            // lowers his head to the open cockpit; from 43.0 the head
                                                   // alone reaches the last 4 px (feet stay: pony_reach())
};
static const Actor PONY_ACT = {PONY, PONY_KEYS, sizeof PONY_KEYS / sizeof PONY_KEYS[0], P_STEP, P_STEP2, P_GATHER,
                               P_REACH, 380, 4};

// ---------------------------------------------------------------- the marked wheel
// Where the spare is (centre, panel) and which way its one fat spoke points. Keys as the actors' (GLIDE eases
// from the previous key's place), the angle is worked out from the distance rolled (`turn` for an extra turn).
struct WKey {
  uint32_t t;
  uint8_t panel;
  int16_t x, y;                                    // the centre
  uint8_t how;                                     // HOLD or GLIDE
};
static const int RACK_X = 74, SHED_Y = 46;         // in the rack: centre, standing on the floor (bottom row 57)
static const WKey WHEEL_KEYS[] = {
    {0, PL, RACK_X, SHED_Y, HOLD},
    {7180, PL, RACK_X, SHED_Y, HOLD},
    {7400, PL, 79, SHED_Y, GLIDE},                 // nosed free
    {7780, PL, 79, SHED_Y, HOLD},
    {7960, PL, 85, SHED_Y, GLIDE},                 // a quarter turn (7.78 to the attack at 7.96)
    {8160, PL, 85, SHED_Y, HOLD},
    {8540, PL, 91, SHED_Y, GLIDE},                 // and another (8.16 to the beat at 8.54)
    {11710, PL, 91, SHED_Y, HOLD},
    {12110, PL, 94, SHED_Y, GLIDE},
    {12480, PL, 97, SHED_Y, GLIDE},
    {13060, PL, 97, SHED_Y, HOLD},
    {13260, PL, 101, SHED_Y, GLIDE},
    {13630, PL, 106, SHED_Y, GLIDE},               // rolls on ahead of his muzzle after the landing
    {14600, PL, 106, SHED_Y, HOLD},
    {14820, PL, 109, SHED_Y, GLIDE},
    {15200, PL, 113, SHED_Y, GLIDE},
    {CUT_LANE, PL, 76, SHED_Y, HOLD},              // the lane (rolling on the spot while the ground goes by)
    {19100, PL, 76, SHED_Y, HOLD},
    {19500, PL, 96, SHED_Y + 3, GLIDE},            // a whole tyre ahead, down the dip
    {22260, PL, 96, SHED_Y + 3, HOLD},
    {22640, PL, 110, SHED_Y, GLIDE},               // shoved out of it
    {24650, PL, 113, SHED_Y, GLIDE},
    {CROSS_T, OFF, 113, SHED_Y, HOLD},
    {REVEAL, PR, 68, SHED_Y, HOLD},                // close view: ahead of him on the floor
    {28020, PR, 96, 42, GLIDE},                    // up the ramp
    {28410, PR, 96, 42, HOLD},
    {28800, PR, 71, SHED_Y, GLIDE},                // rolls back against his chest
    {29200, PR, 71, SHED_Y, HOLD},
    {29400, PR, 83, 45, GLIDE},                    // one shove with his nose
    {CUT_WIDE, PR, 102, 41, GLIDE},                // pushed up the ramp
    {CUT_WIDE, PR, 64, 41, HOLD},                  // the wide: near the top of the short ramp
    {32400, PR, 66, 40, GLIDE},                    // over the lip
    {34640, PR, 69, 40, GLIDE},                    // spoke upright, rim three px from the peg (tail held high)
};
static const int N_WHEEL = sizeof WHEEL_KEYS / sizeof WHEEL_KEYS[0];
struct WPlaced {
  bool vis;
  uint8_t panel;
  float x, y;
};
inline WPlaced wheel_at(uint32_t t) {
  WPlaced w{false, OFF, 0, 0};
  int i = -1;
  for (int k = 0; k < N_WHEEL; k++)
    if (WHEEL_KEYS[k].t <= t) i = k;
  if (i < 0) return w;
  const WKey &A = WHEEL_KEYS[i];
  w.panel = A.panel;
  w.x = A.x;
  w.y = A.y;
  if (i + 1 < N_WHEEL && WHEEL_KEYS[i + 1].how == GLIDE && WHEEL_KEYS[i + 1].panel == A.panel) {
    const WKey &B = WHEEL_KEYS[i + 1];
    const float k = stage::seg((int32_t) (t - A.t), 0, (int32_t) (B.t - A.t));
    w.x = lerp(A.x, B.x, k);
    w.y = lerp(A.y, B.y, k);
  }
  w.vis = w.panel != OFF;
  return w;
}

// ---------------------------------------------------------------- scrolling ground (the camera follows)
// how far the ground has gone by, px: the lane (60 px a second from 16.34 to the crossing) and the drive (up to
// 70 px a second from 36.36, coasting from 38.2 to a stop at 40.98)
inline float lane_scroll(uint32_t t) {
  if (t < CUT_LANE) return 0;
  const uint32_t e = (t < CROSS_T ? t : CROSS_T) - CUT_LANE;
  return 0.060f * (float) e;
}
static const float DRIVE_V = 0.070f;               // px a ms at full speed
inline float drive_dist(uint32_t t) {
  if (t < CUT_DRIVE) return 0;
  const float a = 300;                             // the first 0.3 s: speeding up
  float e = (float) (t - CUT_DRIVE);
  const float t1 = (float) (38200 - CUT_DRIVE), t2 = (float) (40980 - CUT_DRIVE);
  float d;
  if (e < a) d = 0.5f * DRIVE_V * e * e / a;
  else if (e < t1) d = 0.5f * DRIVE_V * a + DRIVE_V * (e - a);
  else {
    const float d1 = 0.5f * DRIVE_V * a + DRIVE_V * (t1 - a), T = t2 - t1;
    const float u = e < t2 ? e - t1 : T;
    d = d1 + DRIVE_V * (u - 0.5f * u * u / T);       // slowing evenly to a stop at 40.98
  }
  return d;
}

// the spoke's angle (0 = pointing right, clockwise positive on the screen; -pi/2 = upright)
inline float spoke_angle(uint32_t t, const WPlaced &w) {
  const float up = -TELL_PI / 2;
  if (t < 7180) return up;
  if (t < 11710) {                                 // nudged, a quarter turn on 7.78 and another on 8.16
    float a = up + 0.45f * stage::seg((int32_t) t, 7180, 220);
    a += TELL_PI / 2 * stage::seg((int32_t) t, 7780, 180);
    a += TELL_PI / 2 * stage::seg((int32_t) t, 8160, 380);
    return a;
  }
  if (t < CUT_LANE) return up + 0.45f + TELL_PI + (w.x - 91) / WR;
  if (t < CROSS_T) return (w.x + lane_scroll(t)) / WR;
  if (t < CUT_WIDE) return (w.x - 71) / WR;
  if (t < CHORD) return up + (w.x - 69) / WR;      // upright beside the peg at 34.64
  if (t < CUT_DRIVE) return up + 6 / WR;
  return up + (drive_dist(t) - drive_dist(40980)) / WR;   // the last turn stops upright on 40.98
}

STORY_KEEP inline void tyre(Pen &p, float cx, float cy, float ang, bool spoke) {
  sprite(p, twheel, ri(cx) - 11, ri(cy) - 11);
  if (spoke) {
    const float c = cosf(ang), s = sinf(ang);
    bar(p, cx + 0.5f + 3 * c, cy + 0.5f + 3 * s, cx + 0.5f + 7.5f * c, cy + 0.5f + 7.5f * s, 3);
  }
}

// ---------------------------------------------------------------- the car
// Wide (on the platform): body canvas top-left (CAR_X, CAR_Y), axles 34 px apart, the front one the pivot when the
// tail sits low. drop = how far the back axle is below level (4 on the block, below 0 up on the jack).
static const int CAR_X = 71, CAR_Y_WIDE = 20, CAR_Y_DRIVE = 26;
static const float AXLE_BACK = 12, AXLE_FRONT = 46, AXLE_V = 20;
static const uint32_t DIPS[] = {13630, 15200, 19100, 21480, 22260};
static const float DIP_DROP[] = {6, 4, 2, -1, -4, -7};          // on the block, then after each push
inline float dip_k(uint32_t t, uint32_t t0) { return stage::seg((int32_t) t, (int32_t) t0, 150, stage::E_OUT); }
inline float car_drop(uint32_t t) {
  if (t >= CHORD) return 0;                        // the jack folds: the car drops level onto both tyres
  // until 2.38 the tail sits a little low (3 px); on 2.38 it slams down about the good front wheel onto the
  // block, rocks, and settles on 3.16 (6 px low): the empty place is plain to see
  if (t < 2380) return 3;
  if (t < 3160) {
    const float u = (float) (t - 2380) / 780.0f;
    return 6 + 2.5f * cosf(3 * TELL_PI * u) * (1 - u);
  }
  float d = DIP_DROP[0];
  for (int k = 0; k < 5; k++)
    if (t >= DIPS[k]) d = lerp(DIP_DROP[k], DIP_DROP[k + 1], dip_k(t, DIPS[k]));
  return d;
}
// a car point (body canvas u, v) on the panel, for a body tilted about its front axle
inline void car_pt(float u, float v, float drop, int cy, float &x, float &y) {
  const float s = drop / (AXLE_FRONT - AXLE_BACK), c = sqrtf(1 - s * s);
  const float du = u - AXLE_FRONT, dv = v - AXLE_V;
  x = CAR_X + AXLE_FRONT + c * du + s * dv;
  y = cy + AXLE_V - s * du + c * dv;
}
// the body drawn tilted (sample each panel pixel back into the canvas: no gaps)
STORY_KEEP inline void body(Pen &p, float drop, int cy, float sy) {
  const Spr &s = tcar_body;
  const float sn = drop / (AXLE_FRONT - AXLE_BACK), c = sqrtf(1 - sn * sn);
  const float px = CAR_X + AXLE_FRONT, py = cy + AXLE_V;
  const int bpr = (s.w + 7) / 8;
  for (int Y = cy - 3; Y <= cy + s.ch + 3; Y++) {
    if (Y < 0 || Y > 63) continue;
    for (int X = CAR_X - 2; X <= CAR_X + s.cw + 1; X++) {
      if (X < 0 || X > 127) continue;
      const float dx = X + 0.5f - px, dy = Y + 0.5f - py;
      // inverse of (u, v) -> (px + c du + sn dv, py - sn du + c dv)
      const float du = c * dx - sn * dy, dv = sn * dx + c * dy;
      const float v = AXLE_V + 2 + (dv - 2) / sy;  // squash about the wheels' bottom line
      const int u = (int) floorf(AXLE_FRONT + du), r = (int) floorf(v);
      const int uu = u - s.x, vv = r - s.y;
      if (uu < 0 || vv < 0 || uu >= s.w || vv >= s.h) continue;
      if (!story::sbit(s.mask ? s.mask : s.art, bpr, uu, vv)) continue;
      p.it.draw_pixel_at(X, Y, story::sbit(s.art, bpr, uu, vv) ? esphome::display::COLOR_ON : esphome::display::COLOR_OFF);
    }
  }
}

// ---------------------------------------------------------------- the trolley jack
// Inboard, under the middle of the tub (it covers what would be a wheel-sized patch of black round the bare peg). Its long
// handle slides out to the left when the chick hops on it (11.71) and is put away again before the wide at 32.
static const float JACK_PX = 97, JACK_PY = 48;     // the pivot where the handle and the lifting arm meet
static const float HANDLE_L = 50.2f, HANDLE_A0 = -2.921f;   // to the handle's tip (48, 37)
inline float handle_len(uint32_t t) {
  if (t < 11710 || t >= REVEAL) return 0;
  return HANDLE_L * stage::seg((int32_t) t, 11710, 400);
}
// the handle's angle: each push bears it down (fast) and it comes back up (slow)
inline float handle_angle(uint32_t t) {
  float a = HANDLE_A0;
  for (int k = 0; k < 5; k++) {
    if (t >= DIPS[k] && t < DIPS[k] + 420) {
      const float e = (float) (t - DIPS[k]);
      a -= 0.12f * (e < 150 ? stage::ease(stage::E_OUT, e / 150) : 1 - stage::ease(stage::E_SMOOTH, (e - 150) / 270));
    }
  }
  return a;
}
inline void handle_tip(uint32_t t, float &x, float &y) {
  const float a = handle_angle(t), l = handle_len(t);
  x = JACK_PX + l * cosf(a);
  y = JACK_PY + l * sinf(a);
}
STORY_KEEP inline void jack(Pen &p, uint32_t t, float sx, float sy) {
  box(p, 95, 48, 10, 3);                            // the low body on its casters
  disc(p, 97, 50, 1, false);
  disc(p, 102, 50, 1, false);
  if (t >= CHORD) sy = lerp(sy, 47, stage::seg((int32_t) t, CHORD, 220));   // folds after the chord
  bar(p, JACK_PX, JACK_PY, sx, sy + 1, 3);          // the lifting arm
  box(p, ri(sx) - 3, ri(sy), 7, 2);                 // its saddle under the tub
  if (handle_len(t) > 1) {
    float hx, hy;
    handle_tip(t, hx, hy);
    bar(p, JACK_PX, JACK_PY, hx, hy, 2);            // the long handle
  }
}

// ---------------------------------------------------------------- the chick
enum ChickPose : uint8_t { C_AWAKE = 0, C_PEEP, C_STEP, C_TUCK, C_ASLEEP, C_PECK };
// Keys are the FEET (canvas (17, 31) facing right, (14, 31) mirrored) in the wide's level-car coordinates; the
// scene adds the car's tilt while he sits in it and the handle's movement while he stands on it.
static const int SEAT_X = CAR_X + 14, SEAT_Y = CAR_Y_WIDE + 16;           // seated, behind the tub's side
static const int HORN_U = 22, HORN_V = -5;                                 // the horn on the rim (car canvas)
static const Key CHICK_KEYS[] = {
    {0, C_AWAKE, PR, SEAT_X, SEAT_Y, HOLD},
    {340, C_PECK, PR, SEAT_X, SEAT_Y, HOLD},       // pecks the horn bulb on 0.34, 0.54, 0.72
    {720, C_PECK, PR, SEAT_X, SEAT_Y, HOLD},
    {900, C_AWAKE, PR, CAR_X + 25, CAR_Y_WIDE, HOP},      // 0.90: jumps on it with both feet, squashed flat
    {1460, C_AWAKE, PR, CAR_X + 25, CAR_Y_WIDE, HOLD},
    {1800, C_AWAKE, PR, SEAT_X, SEAT_Y, HOP},      // back into his seat
    {5420, C_AWAKE, PR, SEAT_X, SEAT_Y, HOLD | MIR},        // turns toward the pony
    {7780, C_AWAKE, PR, SEAT_X, SEAT_Y, HOLD | MIR},
    {8160, C_AWAKE, PR, 63, 51, HOP | MIR},        // hops down by the empty peg
    {8540, C_PECK, PR, 67, 51, HOLD},              // taps the empty peg with his beak
    {8740, C_AWAKE, PR, 63, 51, HOLD},             // beak drawn back: the bare peg in plain view (the catch)
    {11710, C_AWAKE, PR, 63, 51, HOLD},
    {12110, C_AWAKE, PR, 48, 36, HOP},             // onto the jack's long handle
    {25620, C_AWAKE, PR, 48, 36, HOLD | MIR},      // looks into the empty entrance
    {REVEAL, C_AWAKE, OFF, SEAT_X, SEAT_Y, HOLD | MIR},     // (out of the close view)
    {CUT_WIDE, C_AWAKE, PR, SEAT_X, SEAT_Y, HOLD | MIR},    // waiting at the top, in his seat
    {35580, C_AWAKE, PR, SEAT_X, SEAT_Y, HOLD | MIR},
    {35960, C_AWAKE, PR, SEAT_X, SEAT_Y, HOP | MIR},        // bounces clear of his seat, lands back in it
    {CUT_DRIVE, C_AWAKE, PR, SEAT_X, SEAT_Y + 6, HOLD},     // the drive (the car 6 px lower in this view)
    {41380, C_TUCK, PR, SEAT_X, SEAT_Y + 6, HOLD | MIR},    // turns to the pony, low in his seat
    {42600, C_AWAKE, PR, SEAT_X, SEAT_Y + 4, HOLD | MIR},   // stretches up, beak clear of the cockpit
};
static const Actor CHICK_ACT = {story::CHICK_POSES, CHICK_KEYS, sizeof CHICK_KEYS / sizeof CHICK_KEYS[0], C_AWAKE,
                                C_STEP, C_TUCK, C_PEEP, 240, 10};
inline bool in_seat(uint32_t t) { return t < 900 || (t >= 1800 && t < 7780) || (t >= CUT_WIDE && t < CUT_DRIVE); }

// ---------------------------------------------------------------- code-drawn scenery
// a tall fence post going by behind the pony (two of them, 16.34 to about 21)
STORY_KEEP inline void posts(Pen &p, uint32_t t) {
  if (t < CUT_LANE || t >= 21500) return;
  const float s = lane_scroll(t);
  for (int k = 0; k < 2; k++) {
    const int x = ri(132 + 70 * k - s);
    if (x < -4 || x > 127) continue;
    box(p, x, 18, 4, 27);
    box(p, x, 47, 4, 11);                           // (the low rail at rows 45 and 46 stays in front)
    box(p, x + 1, 17, 2, 1);
  }
}
// pebbles in the ground going by (rows 61 and 62)
STORY_KEEP inline void pebbles(Pen &p, float s, int x0, int x1) {
  const int off = ((int) s) % 16;
  for (int x = x0 + 15 - off; x <= x1; x += 16) {
    if (x < x0) continue;
    box(p, x, 61, 3, 1);
    box(p, x + 7, 62, 2, 1);
  }
}
// the drive: a plain floor and the ground going by; a passing post every 90 px
STORY_KEEP inline void drive_set(Pen &p, uint32_t t) {
  const float d = drive_dist(t);
  box(p, 0, 58, 128, 2);
  pebbles(p, d, 0, 127);
  for (int k = 0; k < 4; k++) {
    const int x = ri(170 + 90 * k - d);            // (none in front of the car when it stops)
    if (x < -3 || x > 127) continue;
    box(p, x, 24, 3, 34);
  }
}
// the block under the car's tail, the peg in its empty well
STORY_KEEP inline void block(Pen &p) {             // inboard, under the middle of the tub
  box(p, 97, 40, 8, 12);
  box(p, 99, 43, 4, 1, false);                      // the grain
  box(p, 99, 46, 3, 1, false);
}

// The last glint: the pony's head alone reaches `reach` px toward the chick, his feet stay planted. The READY
// picture is drawn in three parts: everything left of the neck as it is, the head and neck (canvas columns 41
// on, rows above the chest) moved right, the forelegs below them as they are; the neck stretches to fill.
STORY_KEEP inline void pony_reach(Pen &p, uint32_t t, int reach) {
  const Placed q = place(PONY_ACT, t);
  if (!q.vis || q.panel != PR) return;
  const Spr &s = *PONY[q.pose];
  const int split_c = 41, split_r = 42;
  Fx a;
  a.actor = true;
  a.x1 = q.x + split_c - 1;
  sprite(p, s, q.x, q.y, a);                        // body, tail, hind legs
  Fx b;
  b.actor = true;
  b.y0 = q.y + split_r;
  b.x0 = q.x + split_c;
  sprite(p, s, q.x, q.y, b);                        // the forelegs, planted
  Fx c;
  c.actor = true;
  c.y1 = q.y + split_r - 1;
  c.x0 = q.x + split_c;
  for (int k = 0; k <= reach; k++) sprite(p, s, q.x + k, q.y, c);   // the neck stretched, the head reaching
}

// ---------------------------------------------------------------- the two screens
STORY_KEEP inline void left_screen(Pen &p, uint32_t t) {
  if (t >= LEFT_BLACK) return;
  const bool lane = t >= CUT_LANE && t < CUT_BACK;
  story::plate(p, lane ? tset_lane : tset_shed);
  if (lane) {
    posts(p, t);                                   // (they leave the rail's rows black: the rail stays in front)
    pebbles(p, lane_scroll(t), 0, 100);
  }
  // the spare and the pony
  const WPlaced w = wheel_at(t);
  if (w.vis && w.panel == PL) tyre(p, w.x, w.y, spoke_angle(t, w), true);
  story::actor(p, true, t, PONY_ACT);
}

STORY_KEEP inline void right_screen(Pen &p, uint32_t t) {
  if (t >= END_MS) return;
  const bool close = t >= REVEAL && t < CUT_WIDE;
  const bool drive = t >= CUT_DRIVE;
  const WPlaced w = wheel_at(t);
  if (close) {
    story::plate(p, tset_close);
    story::actor(p, false, t, PONY_ACT);
    if (w.vis && w.panel == PR) tyre(p, w.x, w.y, spoke_angle(t, w), true);
    return;
  }
  int cy = CAR_Y_WIDE;
  float drop = car_drop(t), squash = 1;
  if (drive) {
    drive_set(p, t);
    cy = CAR_Y_DRIVE;
    drop = 0;
  } else {
    story::plate(p, tset_bay);
    block(p);
  }
  if (t >= CHORD && t < CHORD + 200) squash = 1 - 0.10f * stage::bump((int32_t) t, CHORD, 200);   // lands with a squash
  float pgx, pgy, fx, fy;
  car_pt(AXLE_BACK, AXLE_V, drop, cy, pgx, pgy);
  car_pt(AXLE_FRONT, AXLE_V, drop, cy, fx, fy);
  if (!drive) {
    float sx, sy;
    car_pt(25, 16, drop, cy, sx, sy);
    jack(p, t, sx, sy);
  }
  // the pony (behind the car)
  if (t >= TOUCH) pony_reach(p, t, 4);
  else if (t >= CUT_WIDE) story::actor(p, false, t, PONY_ACT);
  // the chick: in his seat (behind the tub's side), on the horn, by the peg, on the handle
  Placed c = place(CHICK_ACT, t);
  bool chick_front = false;
  int ox = 0, oy = 0;
  if (in_seat(t) || drive) {
    float sx, sy;
    car_pt(14, 16, drop, cy, sx, sy);
    oy = ri(sy - (cy + 16));
    ox = ri(sx - (CAR_X + 14));
  } else if (t >= 900 && t < 1800) {
    float hx, hy;
    car_pt(25, 0, drop, cy, hx, hy);
    oy = ri(hy - CAR_Y_WIDE);
    chick_front = true;
  } else if (t >= 12110 && t < REVEAL) {
    float hx, hy;
    handle_tip(t, hx, hy);
    ox = ri(hx - 48);
    oy = ri(hy - 37);
    chick_front = true;
  } else {
    chick_front = true;
  }
  auto draw_chick = [&](bool clipped) {
    if (!c.vis || c.panel != PR) return;
    Fx f;
    f.mir = c.mir;
    f.actor = true;
    if (clipped) {
      float rx, ry;
      car_pt(14, 6, drop, cy, rx, ry);
      f.y1 = ri(ry) + 1;                           // the tub's side hides his lower half
    }
    if (c.pose == C_PECK && t >= 8540 && t < 8740) f.sy = 0.8f;   // bent right down to the peg
    // bearing down on the handle: a small squash
    if (t >= 12110 && t < REVEAL) {
      for (int k = 0; k < 5; k++)
        if (t >= DIPS[k] && t < DIPS[k] + 420) f.sy = 1 - 0.12f * stage::bump((int32_t) t, (int32_t) DIPS[k], 420);
    }
    if (t >= 340 && t < 900) {                     // the pecks: down on each attack, up between
      const uint32_t at[3] = {340, 540, 720};
      bool down = false;
      for (int k = 0; k < 3; k++)
        if (t >= at[k] && t < at[k] + 110) down = true;
      if (!down) oy -= 2;
    }
    sprite(p, *story::CHICK_POSES[c.pose], c.x + ox - (c.mir ? 14 : 17), c.y + oy - 31, f);
  };
  // the body, the horn, the wheels
  body(p, drop, cy, squash);
  float hx, hy;
  car_pt(HORN_U, HORN_V, drop, cy, hx, hy);
  Fx hf;
  float hsq = 1;
  const uint32_t at[3] = {340, 540, 720};
  for (int k = 0; k < 3; k++)
    if (t >= at[k] && t < at[k] + 110) hsq = 0.75f;
  if (t >= 900 && t < 1460) hsq = 0.45f;            // squashed flat under both feet
  hf.sy = hsq;
  sprite(p, thorn, ri(hx), ri(hy), hf);
  draw_chick(!chick_front);
  // the front wheel (the good one, no mark); the peg in its empty well, or the mended wheel on it
  tyre(p, fx, fy, 0, false);
  const bool seated = t >= CHORD;
  if (seated) {
    tyre(p, pgx, pgy, spoke_angle(t, w), true);
  } else {
    disc(p, ri(pgx), ri(pgy), 3);
    if (w.vis && w.panel == PR) tyre(p, w.x, w.y, spoke_angle(t, w), true);
  }
}
}  // namespace detail

// One screen at one moment of the track; `left` = the viewer's left screen. A function of t_ms alone.
inline void draw(esphome::display::Display &it, bool left, uint32_t t_ms) {
  if (t_ms >= LENGTH_MS) return;
  stage::Pen p{it, 0};
  if (left) detail::left_screen(p, t_ms);
  else detail::right_screen(p, t_ms);
}
}  // namespace tell
