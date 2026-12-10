// Game3: four of the newer animals of the animals game, things 24 (lion), 25 (elephant), 28 (owl) and 29 (fish),
// drawn on the picture engine (story.h) in the manner of zoo2.h (the first twelve). Monkey and bee (26, 27) stay in
// zoo_more.h.
//
// The same turn as zoo2.h, with zoo2.h's helpers and clock (zoo.h hands these four to draw() below and runs them
// on game2::clock / keep): a lit set on each screen, the animal whole on one screen at every moment,
//   0 .. 800      whole at its entrance mark, a step into the light
//   960           its one action (the firmware plays the roar, the trumpet, the hoot, the bubbles)
//   1500 .. 2417  the crossing, hidden (story::CROSS_MS), back whole at the inner edge of the other screen
//   2640          the name; the prop changes at contact on this beat
//   by 4800       settled: the held picture, alive, in game2's loop of LOOP ms
//   leave()       out through the doorway at the inner edge in zoo::EXIT_MS (game2::act)
// Panel coordinates (x 0..127, y 0..63, a Pen with ox = 0); every triangle through stage::tri() (bar, disc, oval,
// rbox use it). Everything from t alone; no state, no allocation. Pictures: zoo3_art.h (the lion, the elephant
// and the owl, PixelLab designs cleaned at native size) and the
// engine's fish and pond (animals_art.h) by name.
#pragma once
#include <cmath>
#include <cstdint>
#include "stage.h"
#include "story.h"
#include "zoo2.h"
#include "zoo3_art.h"

namespace zoo {
namespace game3 {

using story::Actor;
using story::Breath;
using story::Fx;
using story::Key;
using story::Placed;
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
using game2::act;
using game2::blink;
using game2::breath;
using game2::call;
using game2::here;
using game2::held;
using game2::jamb;
using game2::px_of;
using game2::py_of;
using game2::sg;
using game2::DY;
using game2::FLOOR;
using game2::LOOP;
using game2::T_BACK;
using game2::T_CROSS;
using game2::T_NAME;
using game2::T_SET;
using game2::T_SOUND;

// the ground: a 2 px line with its top at FLOOR, and a dotted fringe under it (as the sets' lit floors)
inline void ground(Pen &p) {
  box(p, 0, FLOOR, story::W, 2);
  for (int x = 1; x < story::W; x += 4) box(p, x, FLOOR + 3, 1, 1);
}
// an arch 0..1..0 over u 0..1
inline float arc01(float u) { return u <= 0 || u >= 1 ? 0 : sinf(stage::PI_F * u); }
// a quadrilateral (corners in order) as two triangles
inline void quad(Pen &p, float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, bool on = true) {
  tri(p, ri(ax), ri(ay), ri(bx), ri(by), ri(cx), ri(cy), on);
  tri(p, ri(ax), ri(ay), ri(cx), ri(cy), ri(dx), ri(dy), on);
}

// ================================================================ 24 LION (right to left, backwards)
// Right: a striped garden parasol in its stand (code). The lion walks up with his muzzle beside the dome and
// roars into it: the canopy blows inside out (its ribs up, the handle still in the stand) and the roar's recoil
// sends him scooting backwards on his bottom, out through the doorway. Left: a round floor cushion (code). He
// scoots in backwards and plops onto it on "The lion": it squashes flat and puffs. Held: he sits on it facing the
// parasol across the post, breathing, blinking; across the post the inside-out canopy flaps now and then.
namespace lion {
enum Pose : uint8_t { AWAKE = 0, SIT, ROAR, HEAVY, STEP };
static const int MU = 56, MV = 31;                 // the roaring mouth on the canvas
static const int UX = 86, UBASE = FLOOR - 4, UHUB = 35, UW = 25;   // the parasol: pole, stand top, hub, half width
static const int CX = 50, CTOP = FLOOR - 9, CW = 19;   // the cushion: centre, top (un-squashed), half width
static const int SY = CTOP + 4 - 1 - 62;           // his canvas y sitting on the squashed cushion
static const Key KEYS[] = {
    {0, AWAKE, PR, -4, DY, HOLD},
    {700, AWAKE, PR, 6, DY, WALK},                 // up to the parasol, muzzle beside the dome
    {700, AWAKE, PR, 6, DY, HOLD},
    {T_SOUND, ROAR, PR, 6, DY, HOLD},              // the roar
    {1200, ROAR, PR, 0, DY, GLIDE},                // its recoil
    {1200, SIT, PR, 0, DY, HOLD},                  // sat down by it
    {T_CROSS, SIT, PR, -8, DY, GLIDE},             // scoots backwards to the doorway
    {T_CROSS, SIT, OFF, -8, DY, HOLD},             // crossing right to left
    {T_BACK, SIT, PL, 73, DY, HOLD},
    {2570, SIT, PL, 40, DY, GLIDE},                // scoots in backwards
    {T_NAME, SIT, PL, 31, SY, GLIDE},              // and plops onto the cushion
};
static const Actor ACTOR = {story::G3LION_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, SIT, ROAR, 260, 0};

// the parasol. k = 0 an open dome, 1 inside out (the canopy a bowl above the hub, its ribs sticking up); tilt:
// the pole leans (radians, + to the right); flap 0..1: the loose end panel lifts. Striped: white and black panels
// under a white edge, so it stays cloth on a pole (one-colour radial panels read as a flower).
inline void parasol(Pen &p, float k, float tilt, float flap) {
  const float s = sinf(tilt), c = cosf(tilt);
  const float hx = UX + s * (UBASE - UHUB), hy = UBASE - c * (UBASE - UHUB);
  auto X = [&](float u, float w) { return hx + c * u - s * w; };     // local (u across, w down from the hub)
  auto Y = [&](float u, float w) { return hy + s * u + c * w; };
  // the stand: a heavy foot on the floor, the pole up from it to the hub
  rbox(p, UX - 9, UBASE, UX + 9, FLOOR - 1, 2);
  bar(p, UX, UBASE, hx, hy, 4, false);
  bar(p, UX, UBASE + 1, hx, hy, 2);
  // the canopy's curve w(u), u -1..1: the crown at the middle, the rim at the ends; the fan centre on the chord
  const float top = -12 + 14 * k, rim = 2 - 15 * k;
  const int N = 6, SUB = 2;
  auto W = [&](float u, int i) { return top + (rim - top) * u * u + (i == N - 1 ? -9 * flap * (u - 1.0f / 3) * 1.5f : 0); };
  const float fx = X(0, rim), fy = Y(0, rim);
  // the panels (nothing stands behind it, so no black margin is drawn)
  for (int pass = 1; pass < 2; pass++)
    for (int i = 0; i < N; i++)
      for (int j = 0; j < SUB; j++) {
        const float u0 = -1 + 2.0f * (i * SUB + j) / (N * SUB), u1 = -1 + 2.0f * (i * SUB + j + 1) / (N * SUB);
        const float g = pass ? 1.0f : 1.12f, e = pass ? 0 : (k > 0.5f ? -2.0f : -2.0f);
        const float ax = X(u0 * UW * g, W(u0, i) + e), ay = Y(u0 * UW * g, W(u0, i) + e);
        const float bx = X(u1 * UW * g, W(u1, i) + e), by = Y(u1 * UW * g, W(u1, i) + e);
        tri(p, ri(fx), ri(fy), ri(ax), ri(ay), ri(bx), ri(by), pass ? (i & 1) == 0 : false);
      }
  // the white edge along the curve, and the ribs: hub to the curve between panels, tips beyond it
  for (int i = 0; i < N * SUB; i++) {
    const int pi = i / SUB;
    const float u0 = -1 + 2.0f * i / (N * SUB), u1 = -1 + 2.0f * (i + 1) / (N * SUB);
    bar(p, X(u0 * UW, W(u0, pi)), Y(u0 * UW, W(u0, pi)), X(u1 * UW, W(u1, pi)), Y(u1 * UW, W(u1, pi)), 2);
  }
  for (int i = 0; i <= N; i++) {
    const int pi = i < N ? i : N - 1;
    const float u = -1 + 2.0f * i / N, w = W(u, pi);
    if (k <= 0.5f) {                               // open: ribs inside the dome, knobs at the two rim ends
      bar(p, hx, hy, X(u * UW, w), Y(u * UW, w), 1);
      if (i == 0 || i == N) box(p, ri(X(u * UW, w + 2)) - 1, ri(Y(u * UW, w + 2)) - 1, 2, 2);
      continue;
    }
    // inside out: a striped bowl; the ribs' ends stick up out of its top edge, the cloth dips between them
    const float ew = rim + (i == N ? -9 * flap * (1 - 1.0f / 3) * 1.5f : 0);
    const float ex = X(u * UW, ew), ey = Y(u * UW, ew);
    bar(p, ex, ey, X(u * (UW + 1), ew - 3), Y(u * (UW + 1), ew - 3), 2);
    if (i < N) {
      const float v = -1 + 2.0f * (i + 1) / N, m = (u + v) / 2;
      const float fw = rim + (i + 1 == N ? -9 * flap : 0);
      bar(p, ex, ey, X(m * UW, rim + 2), Y(m * UW, rim + 2), 2);   // the top edge, dipping between two ribs
      bar(p, X(m * UW, rim + 2), Y(m * UW, rim + 2), X(v * UW, fw), Y(v * UW, fw), 2);
    }
  }
  // the finial: on the crown (open) or poking up through the hub (inside out)
  bar(p, X(0, top), Y(0, top), X(0, top - 4), Y(0, top - 4), 2);
}
// the cushion: a fat round floor cushion with two black seams; squash 0..1 (1 flat), puff: the air pushed out
inline void cushion(Pen &p, float squash, float puff) {
  const float hgt = (FLOOR - CTOP) - 4 * squash, w = CW + 3 * squash;
  const int top = ri(FLOOR - hgt);
  oval(p, CX, ri(FLOOR - hgt / 2), ri(w + 1), ri(hgt / 2 + 1), false);
  rbox(p, ri(CX - w), top, ri(CX + w), FLOOR - 1, 3);
  bar(p, CX - w + 3, top + hgt / 2, CX + w - 3, top + hgt / 2, 1, false);   // the seam round its middle
  box(p, CX - 1, top + 1, 2, 2, false);                                     // the button
  if (puff > 0 && puff < 1) {                      // two puffs of air from its ends
    const float d = 4 + 8 * puff;
    for (int s = -1; s <= 1; s += 2) {
      bar(p, CX + s * (w + d), FLOOR - 3, CX + s * (w + d + 4), FLOOR - 5, 1);
      bar(p, CX + s * (w + d), FLOOR - 7, CX + s * (w + d + 3), FLOOR - 10, 1);
    }
  }
}
// the roar: three arcs flying from the mouth towards the dome
inline void roar(Pen &p, int x, int y, int32_t t) {
  if (t < T_SOUND || t >= 1240) return;
  for (int k = 0; k < 3; k++) {
    const float r = 4 + ((t - T_SOUND) / 6 + k * 7) % 21;
    for (int j = -2; j <= 2; j++) {
      const float a0 = j * 0.28f, a1 = a0 + 0.2f;
      bar(p, x + r * cosf(a0), y + r * sinf(a0), x + r * cosf(a1), y + r * sinf(a1), 2);
    }
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  ground(p);
  jamb(p, left, 20);
  if (!left) {
    // the canopy blows inside out on the roar; held, its loose panel flaps up now and then
    const float k = sg(t, 1010, 230, stage::E_BACK);
    // held: the stand rocks a little now and then (the canopy still catching the last of the roar)
    const float rock = h < 0 ? 0 : 0.06f * arc01((float) ((h + 600) % 4800) / 1200.0f);
    parasol(p, k, 0.12f * k + rock, 0);
  } else {
    const float sq = sg(t, T_NAME - 40, 160, stage::E_BACK);
    cushion(p, sq, t >= T_NAME - 40 ? (float) (t - T_NAME + 40) / 400.0f : 0);
  }
  Fx f;
  Breath br = {breath(t), 22, 46, 34, 52};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t, 900) ? HEAVY : SIT;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!here(q, left) || out > 0) return;
  if (!left && q.pose == ROAR) roar(p, px_of(q, MU), py_of(q, MV), t);
}
}  // namespace lion

// ================================================================ 25 ELEPHANT (right to left)
// Right: a sack of peanuts (code), one peanut on the floor in front of her. She trumpets (trunk up, a forefoot
// raised) and stamps: the peanut jumps and rolls away through the doorway; she lumbers after it. Left: a seesaw
// with a visible pivot (code), its short end up near the doorway, its long end on the ground. The peanut rolls in
// and stops on the long end. She comes in, lifts her forefoot high over the short end and on "The elephant"
// stamps it down: the long end flies up and the peanut lands in her curled trunk. Held: she stands with the peanut
// silhouetted in the curl; the seesaw stays tipped, the sack has a dent where she stamped.
namespace ele {
enum Pose : uint8_t { AWAKE = 0, TRUNK, HOLD_UP, HEAVY, STEP, STAMP };
static const int CU = 49, CV = 21;                 // the crook under the trunk's curled tip on the canvas (HOLD_UP)
static const int PNX = 36;                         // the peanut on the right floor (its centre)
static const int SX0 = 4, PIV = 56, SX1 = 76, PIVY = 48;   // the seesaw: long end, pivot, short end, pivot top
static const Key KEYS[] = {
    {0, AWAKE, PR, 50, DY, HOLD | MIR},
    {700, AWAKE, PR, 40, DY, WALK | MIR},          // a step to the peanut
    {700, AWAKE, PR, 40, DY, HOLD | MIR},
    {T_SOUND, TRUNK, PR, 40, DY, HOLD | MIR},      // the trumpet, a forefoot raised
    {1120, AWAKE, PR, 40, DY, HOLD | MIR},         // the stamp: the peanut jumps and rolls away
    {1220, AWAKE, PR, 40, DY, HOLD | MIR},
    {T_CROSS, AWAKE, PR, 12, DY, WALK | MIR},      // lumbers after it
    {T_CROSS, AWAKE, OFF, 30, DY, HOLD | MIR},     // crossing right to left
    {T_BACK, STEP, PL, 60, DY, HOLD | MIR},
    {2490, AWAKE, PL, 52, DY, WALK | MIR},         // up to the seesaw's short end
    {2490, STAMP, PL, 52, DY, HOLD | MIR},         // the forefoot high over it
    {T_NAME, HOLD_UP, PL, 52, DY, HOLD | MIR},     // stamps it down, trunk up for the catch
};
static const Actor ACTOR = {story::G3ELE_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], AWAKE, STEP, AWAKE, TRUNK, 320, 0};
// a peanut: two lobes with a waist, black-edged; a (radians) its long axis
inline void peanut(Pen &p, float x, float y, float a) {
  const float c = cosf(a) * 2.2f, s = sinf(a) * 2.2f;
  disc(p, ri(x - c), ri(y - s), 3, false);
  disc(p, ri(x + c), ri(y + s), 3, false);
  disc(p, ri(x - c), ri(y - s), 2);
  disc(p, ri(x + c), ri(y + s), 2);
  box(p, ri(x) , ri(y), 1, 1, false);              // the waist
}
// the seesaw at angle phi (radians, + : the short end down): the plank pivots on a triangle with a bolt
inline float plank_y(float x, float phi) { return PIVY - (x - PIV) * tanf(phi); }
inline void seesaw(Pen &p, float phi) {
  tri(p, PIV - 9, FLOOR, PIV + 9, FLOOR, PIV, PIVY - 1, false);
  tri(p, PIV - 7, FLOOR - 1, PIV + 7, FLOOR - 1, PIV, PIVY + 1);
  // the plank column by column (a long, nearly level bar is slow in the screen's triangle filler)
  for (int x = SX0 - 1; x <= SX1 + 1; x++) box(p, x, ri(plank_y(x, phi)) - 4, 1, 6, false);
  for (int x = SX0; x <= SX1; x++) box(p, x, ri(plank_y(x, phi)) - 3, 1, 3);
  disc(p, PIV, PIVY, 2, false);                    // the bolt
}
// the sack: a round sack with a tied neck and peanuts in its mouth; dent: the stamp's dent in the floor beside it
inline void sack(Pen &p, bool dent) {
  oval(p, 112, 46, 13, 12, false);
  oval(p, 112, 47, 11, 11);
  box(p, 101, 48, 23, FLOOR - 48);
  box(p, 104, 39, 17, 2, false);                // the folded mouth
  peanut(p, 108, 36, 0.4f);
  peanut(p, 116, 35, -0.5f);
  box(p, 106, 50, 13, 1, false);
  box(p, 106, 54, 13, 1, false);
  if (dent) {                                      // her footprint where she stamped
    box(p, 54, FLOOR, 12, 1, false);
    box(p, 55, FLOOR + 1, 10, 1, false);
  }
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  ground(p);
  jamb(p, left, 16);
  // the seesaw: short end up until the stamp, then the long end up
  const float phi0 = atanf((FLOOR - 3 - PIVY) / (float) (PIV - SX0)), phi1 = -atanf((FLOOR - 2 - PIVY) / (float) (SX1 - PIV));
  const float phi = phi0 + (phi1 - phi0) * sg(t, T_NAME - 40, 90, stage::E_IN);
  if (left) seesaw(p, phi);
  else sack(p, t >= 1120);
  // the peanut: on the right floor; jumps at the stamp and rolls out through the doorway; in on the left, along the
  // floor to the seesaw's long end; flung up at the stamp into the curl
  if (!left && t < T_CROSS) {
    float x = PNX, y = FLOOR - 3, a = 0;
    if (t >= 1120) {
      const float u = sg(t, 1120, T_CROSS - 1120, stage::E_IN);
      x = PNX - u * 60;
      y -= 7 * arc01(sg(t, 1120, 260, stage::E_LIN));
      a = -u * 9;
    }
    if (x > 6) peanut(p, x, y, a);
  }
  if (left && t >= 1560 && t < T_NAME) {
    const float u = sg(t, 1560, 640, stage::E_OUT);
    const float x = lerp(130, SX0 + 7, u);
    peanut(p, x, (x < PIV ? plank_y(x, phi0) - 5 : FLOOR - 3), -u * 12);
  }
  Fx f;
  Breath br = {breath(t), 10, 40, 30, 50};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t, 400) ? HEAVY : HOLD_UP;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  if (!here(q, left) || out > 0) return;
  if (!left && q.pose == TRUNK) call(p, px_of(q, 52), py_of(q, 9), -1, t, T_SOUND, 300);   // the trumpet
  if (left && t >= T_NAME) {                       // flung up from the long end into the curl
    const float tx = px_of(q, CU), ty = py_of(q, CV) - (h >= 0 ? ri(br.lift) : 0);
    // it rides the long end up, then flies low (under the corner sign) and rises into the crook of the curl
    const float u = sg(t, T_NAME + 60, 460, stage::E_LIN);
    const float x0 = SX0 + 7, y0 = plank_y(x0, phi) - 5;
    const float x = lerp(x0, tx, u), y = y0 + (ty - y0) * u * u - 4 * arc01(u);
    peanut(p, x, y, u < 1 ? u * 7.85f : 1.5708f);
  }
}
}  // namespace ele

// ================================================================ 28 OWL (left to right)
// Left: a branch (code) from the outer edge and a lantern hanging from a bracket by the doorway, a moth circling
// it. The owl perches; at her hoot the moth flutters away through the doorway; she hops along the branch after it
// (a visible hop) and goes. Right: a stump (code), her second perch. She lands on it; on "The owl" the moth
// settles on her head between her ear tufts and folds its wings: a third tuft. Both big eyes look up at it. Held:
// she looks up, breathing, blinking; the new tuft flicks a wing now and then. Across the post the lantern hangs
// alone.
namespace owl {
enum Pose : uint8_t { PERCH = 0, HOP_UP, HEAVY, UP };
static const int BRY = FLOOR - 5;                  // the branch's top (a low bough)
static const int OY = BRY - 62;                    // her canvas y on the branch (feet on row 62)
static const int STY = FLOOR - 6;                  // the stump's top on the right
static const int SY = STY - 62;
static const int LX = 108, LY = 26;                // the lantern's centre
static const int HU = 32, HV = 19;                 // the top of her head (between the tufts) on the canvas
static const Key KEYS[] = {
    {0, PERCH, PL, 18, OY, HOLD},
    {700, PERCH, PL, 26, OY, GLIDE},               // sidles along the bough into the light
    {1080, PERCH, PL, 26, OY, HOLD},
    {1440, PERCH, PL, 46, OY, HOP},                // the hop after the moth, wings out
    {T_CROSS, PERCH, PL, 46, OY, HOLD},
    {T_CROSS, PERCH, OFF, 46, OY, HOLD},           // crossing left to right
    {T_BACK, HOP_UP, PR, -10, SY - 8, HOLD},
    {2560, HOP_UP, PR, 22, SY - 2, GLIDE},         // down onto the stump
    {2560, PERCH, PR, 22, SY, HOLD},
    {T_NAME + 100, UP, PR, 22, SY, HOLD},          // both eyes look up at the new tuft
};
static const Actor ACTOR = {story::G3OWL_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], PERCH, PERCH, PERCH, HOP_UP, 300, 6};
// the moth: a body and two wings, black-edged; flap 0..1 the wings' beat; fold 0..1 the wings close upright
inline void moth(Pen &p, float x, float y, float flap, float fold) {
  if (fold >= 1) {                                 // folded: a tuft, a white spike with a black line down it
    tri(p, ri(x - 5), ri(y + 3), ri(x + 5), ri(y + 3), ri(x), ri(y - 8), false);
    tri(p, ri(x - 3), ri(y + 2), ri(x + 3), ri(y + 2), ri(x), ri(y - 6));
    bar(p, x, y - 3, x, y + 2, 1, false);
    return;
  }
  const float up = (6 - 10 * flap) * (1 - fold) - 7 * fold, sp = 8 * (1 - fold) + 2;
  for (int s = -1; s <= 1; s += 2) {
    tri(p, ri(x), ri(y + 1), ri(x + s * (sp + 1)), ri(y - up - 1), ri(x + s * (sp - 1)), ri(y + 5), false);
    tri(p, ri(x), ri(y), ri(x + s * sp), ri(y - up), ri(x + s * (sp - 2)), ri(y + 4));
  }
  oval(p, ri(x), ri(y), 2, 4, false);
  oval(p, ri(x), ri(y), 1, 3);
}
// the branch from the outer edge, with a forked twig and two leaves
inline void branch(Pen &p) {
  // (boxes, not one long bar: a long, nearly level triangle costs the screen's filler thousands of pixel writes)
  box(p, 0, BRY - 1, 85, 6, false);
  box(p, 0, BRY, 84, 4);
  box(p, 6, BRY + 2, 70, 1, false);                // its grain
  bar(p, 84, BRY + 1, 92, BRY - 6, 2);             // the twig at its end
  oval(p, 93, BRY - 8, 4, 2);
}
// the lantern on its bracket by the doorway: a hook, a cap, a glass with a flame, a base; rays from the glass
inline void lantern(Pen &p, int32_t t) {
  bar(p, 125, 6, LX, 6, 2);                        // the bracket from the doorway post
  bar(p, LX, 6, LX, LY - 9, 1);
  tri(p, LX - 6, LY - 6, LX + 6, LY - 6, LX, LY - 10);
  rbox(p, LX - 5, LY - 6, LX + 5, LY + 6, 1, false);
  box(p, LX - 5, LY - 6, 2, 13);
  box(p, LX + 4, LY - 6, 2, 13);
  oval(p, LX, LY + (t / 200) % 2, 2, 3);          // the flame flickers
  box(p, LX - 6, LY + 6, 13, 2);
  for (int k = 0; k < 3; k++) {
    const float a = 2.4f + k * 0.7f;
    bar(p, LX + 9 * cosf(a), LY + 9 * sinf(a), LX + 12 * cosf(a), LY + 12 * sinf(a), 1);
  }
}
// the second perch on the right: a fat log lying on the ground, its sawn end towards us (rings), bark lines
inline void stump(Pen &p) {
  rbox(p, 26, STY - 1, 78, FLOOR - 1, 2, false);
  rbox(p, 27, STY, 76, FLOOR - 1, 2);
  box(p, 30, STY + 2, 37, 1, false);      // bark
  oval(p, 76, STY + 3, 4, 4, false);               // the sawn end with its rings
  oval(p, 76, STY + 3, 3, 3);
  box(p, 76, STY + 3, 1, 1, false);
}
// where the moth is: round the lantern, away through the doorway at the hoot; on the right fluttering in, onto
// her head on the naming beat
inline bool moth_at(bool left, int32_t t, const Placed &q, bool qhere, float &x, float &y, float &fold) {
  fold = 0;
  if (left) {
    if (t < T_SOUND) {                             // circling the lantern
      const float a = (float) t / 260.0f;
      x = LX + 11 * cosf(a);
      y = LY + 4 + 6 * sinf(a);
      return true;
    }
    if (t >= 1400) return false;
    const float u = sg(t, T_SOUND, 1400 - T_SOUND, stage::E_IN);
    x = lerp(LX - 8, 132, u);
    y = LY + 2 - 8 * sinf(u * 6);
    return x < 123;
  }
  if (t < 1900) return false;
  const float tx = qhere ? px_of(q, HU) : 54, ty = qhere ? py_of(q, HV) - 1 : 6;
  const float u = sg(t, 1900, T_NAME - 1900, stage::E_OUT);
  x = lerp(-4, tx, u) + 6 * sinf(u * 9) * (1 - u);
  y = lerp(20, ty, u) - 6 * sinf(u * stage::PI_F) + 3 * sinf(u * 13) * (1 - u);
  fold = sg(t, T_NAME, 160);
  return x > 3;
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  ground(p);
  jamb(p, left, 30);
  if (left) {
    branch(p);
    lantern(p, t);
  } else {
    stump(p);
  }
  Fx f;
  Breath br = {breath(t), 18, 46, 40, 58};
  if (h >= 0) f.br = &br;
  const int pose = h < 0 ? -1 : blink(t, 1500) ? HEAVY : UP;
  const Placed q = act(p, left, t, ACTOR, nullptr, f, out, pose);
  const bool qh = here(q, left) && out <= 0;
  if (left && qh) call(p, px_of(q, 40), py_of(q, 34), 1, t, T_SOUND, 300);   // the hoot
  float x, y, fold;
  if (out > 0 && !left) return;                    // leaving: she walks out through the doorway, tuft and all
  if (moth_at(left, t, q, qh, x, y, fold)) {
    // held: the folded moth flicks a wing open now and then
    if (fold >= 1 && h >= 0 && (h % 4800) >= 3000 && (h % 4800) < 3200) fold = 0.6f;
    const float flap = 0.5f + 0.5f * sinf((float) t / 45.0f);
    if (!left && qh && fold > 0) { x = px_of(q, HU); y = py_of(q, HV) - 1 - ri(f.br ? br.lift : 0); }
    moth(p, x, y, fold > 0 ? 0.5f : flap, fold);
  }
}
}  // namespace owl

// ================================================================ 29 FISH (right to left, backwards)
// The round fish and its pond (fish_L, fish_R lowered under a shared waterline drawn by code). Right: a
// lily pad lying low, tipped, its near edge under the water. The fish swims up beside it and blows a bubble (the
// puff's recoil sends it finning backwards across to the left, still facing the pad). The bubble rises and on
// "The fish" lodges under the pad's low edge: the pad tips level and stays. Left: a level pad with a water lily;
// the fish fins in backwards and stops under it. Held: the fish faces across the post towards its level pad, its
// tail beating, a small bubble now and then; the bubble under the pad wobbles.
namespace fish {
enum Pose : uint8_t { SWIM_A = 0, SWIM_B, BLOW, ASLEEP };
static const int WL = 16;                          // the shared waterline (both screens)
static const int RDY = 8;                          // fish_R is drawn lowered by RDY px (the coral below the water)
static const int FY = 8;                           // the fish's canvas y (its body under the water)
static const int PRX = 72, PLX = 74;               // the pads' centres (right: the low one; left: with the lily)
static const int BUB_R = 6;                           // the bubble's radius   (not BR: that is a macro on the ESP32)
static const Key KEYS[] = {
    {0, SWIM_A, PR, 4, FY, HOLD},
    {800, SWIM_A, PR, 10, FY, GLIDE},               // up beside the low pad
    {T_SOUND - 60, BLOW, PR, 10, FY, HOLD},         // the puff
    {1200, SWIM_A, PR, 10, FY, HOLD},
    {T_CROSS, SWIM_A, PR, -12, FY, BACKUP},        // its recoil: finning backwards
    {T_CROSS, SWIM_A, OFF, -12, FY, HOLD},         // crossing right to left
    {T_BACK, SWIM_A, PL, 76, FY, HOLD},
    {T_NAME, SWIM_A, PL, 40, FY, BACKUP},          // fins in backwards under the lily
    {T_NAME, SWIM_A, PL, 40, FY, HOLD},
};
static const Actor ACTOR = {story::FISH_POSES, KEYS, sizeof KEYS / sizeof KEYS[0], SWIM_A, SWIM_B, SWIM_A, SWIM_B, 160, 0};
// the surface: a wavy 2 px line at WL, its waves travelling (the same on both screens: one pond)
inline void surface(Pen &p, int32_t t, bool left) {
  const int off = left ? 0 : 173;                  // the right screen continues the left one's waves
  for (int x = 0; x < story::W; x += 6) {
    const float y0 = WL + 1.0f * sinf((x + off) * 0.2f + t / 400.0f), y1 = WL + 1.0f * sinf((x + off + 6) * 0.2f + t / 400.0f);
    bar(p, x, y0, x + 6, y1, 2);
  }
}
// a lily pad floating at (cx, cy) tipped by a (radians, + : its left edge down): a broad leaf seen a little from
// above (a flat oval), black-edged, a notch cut into its far side, its stem curling down into the water
inline void pad(Pen &p, float cx, float cy, float a) {
  const float c = cosf(a), s = sinf(a);
  const float RX = 16, RY = 4;
  bar(p, cx + 6, cy + 3, cx + 9, cy + 16, 4, false);
  bar(p, cx + 6, cy + 3, cx + 9, cy + 16, 2);      // the stem
  bar(p, cx + 9, cy + 16, cx + 6, cy + 24, 2);
  const int N = 10;
  for (int pass = 0; pass < 2; pass++) {           // a black rim, then the white leaf (a fan of triangles)
    const float gx = RX + (pass ? 0 : 1.5f), gy = RY + (pass ? 0 : 1.5f);
    for (int i = 0; i < N; i++) {
      const float t0 = 2 * stage::PI_F * i / N, t1 = 2 * stage::PI_F * (i + 1) / N;
      const float x0 = gx * cosf(t0), y0 = gy * sinf(t0), x1 = gx * cosf(t1), y1 = gy * sinf(t1);
      tri(p, ri(cx), ri(cy), ri(cx + c * x0 - s * y0), ri(cy + s * x0 + c * y0), ri(cx + c * x1 - s * y1),
          ri(cy + s * x1 + c * y1), pass == 1);
    }
  }
  // the notch: a black wedge from the middle to the far (upper) edge; and a vein
  tri(p, ri(cx), ri(cy), ri(cx + 4 * c + 4 * s), ri(cy + 4 * s - 4 * c), ri(cx + 9 * c + 3 * s), ri(cy + 9 * s - 3 * c), false);
  bar(p, cx - 11 * c, cy - 11 * s, cx - 3 * c, cy - 3 * s, 1, false);
}
// the water lily on the left pad: three white petals and a black heart
inline void lily(Pen &p, int x, int y) {
  tri(p, x - 6, y, x - 1, y, x - 4, y - 7);
  tri(p, x + 1, y, x + 6, y, x + 4, y - 7);
  tri(p, x - 3, y, x + 3, y, x, y - 9);
  bar(p, x - 4, y - 1, x + 4, y - 1, 1, false);
  bar(p, x, y - 5, x, y - 1, 1, false);
}
// the fish as an actor (game2::act) bobbing a pixel: the swim_a / swim_b beat; held, slower
inline Placed actor(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  int pose = -1;
  if (h >= 0) pose = blink(t, 2600) ? ASLEEP : ((h / 420) & 1) ? SWIM_B : SWIM_A;
  else if (t >= T_NAME && t < T_SET) pose = ((t / 300) & 1) ? SWIM_B : SWIM_A;
  else if (t < T_SOUND - 60 || (t >= 1200 && t < T_CROSS)) pose = ((t / 220) & 1) ? SWIM_B : SWIM_A;
  Fx f;
  return act(p, left, t, ACTOR, nullptr, f, out, pose);
}
inline void draw(Pen &p, bool left, int32_t t, float out) {
  const int32_t h = held(t);
  // the pond: the two sets, the right one lowered so its coral stays under the shared waterline
  // (their night plates only: the lit planes' dotted light shafts made the water too busy behind a fish this big)
  if (left) story::plate(p, story::fish_L.night);
  else story::plate_at(p, story::fish_R.night, 0, RDY);
  box(p, 0, 0, story::W, WL - 1, false);           // above the water: air (the reeds stand up out of it)
  if (left) {
    bar(p, 30, WL, 22, 4, 2); bar(p, 22, 4, 17, 9, 3);       // the reed's tops above the water
    bar(p, 116, WL, 118, 2, 2); bar(p, 122, WL, 121, 6, 2);
  } else {
    bar(p, 6, WL, 7, 2, 2); bar(p, 12, WL, 14, 5, 2);
  }
  surface(p, t, left);
  // the bubble: from the mouth at the puff, rising slowly; on the naming beat it lodges under the low pad
  const float lodge = sg(t, T_NAME - 60, 200, stage::E_BACK);
  const float a = left ? 0 : 0.26f * (1 - lodge);
  const float wob = h >= 0 ? 0.6f * sinf((float) h / 380.0f) : 0;
  if (left) {
    pad(p, PLX, WL, 0);
    lily(p, PLX - 2, WL - 3);
  } else {
    if (t >= T_SOUND) {
      const float g = sg(t, T_SOUND, 300), u = sg(t, 1150, T_NAME - 60 - 1150, stage::E_SMOOTH);
      const float bx = lerp(10 + 50 + BUB_R, PRX - 9, u), by = lerp(8 + 37, WL + BUB_R + 1, u) + wob;
      const int r = 2 + ri((BUB_R - 2) * g);
      disc(p, ri(bx), ri(by), r + 1, false);
      stage::ring(p, ri(bx), ri(by), r, 2);
      box(p, ri(bx) - 2, ri(by) - 2, 2, 1);        // its shine
    }
    pad(p, PRX, WL + 1 - 1 * lodge + (h >= 0 ? wob * 0.5f : 0), a);
  }
  const Placed q = actor(p, left, t, out);
  if (!here(q, left) || out > 0) return;
  if (left && h >= 0) story::bubbles(p, px_of(q, 50), py_of(q, 34), (uint32_t) h, 600, 1u << 30, 2400, 9, 2, 1800);
}
}  // namespace fish

// ================================================================ the dispatcher (called by zoo.h)
inline void draw(Pen &zp, uint8_t a, int32_t t, float out) {
  Pen p{zp.it, 0};
  const bool left = zp.ox == 0;
  switch (a) {
    case 24: lion::draw(p, left, t, out); break;
    case 25: ele::draw(p, left, t, out); break;
    case 28: owl::draw(p, left, t, out); break;
    case 29: fish::draw(p, left, t, out); break;
    default: break;
  }
}

}  // namespace game3
}  // namespace zoo
