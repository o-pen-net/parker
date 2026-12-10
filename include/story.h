// The picture engine of the screens: sets, sprites, actors, effects. The animals game (zoo2.h, zoo3.h) and the
// William Tell screens (story_tell.h) draw with it; their pictures are in animals_art.h (included at the end of
// this file) and in their own art files.
//
// Everything here is a function of the time t_ms alone (plus tables): the firmware's clock follows the sound, a
// frame may come late or twice, and a PC harness can render any moment directly. There is no state between frames.
// No dynamic allocation. Every triangle goes through stage::tri() (ESPHome's own filler can hang on a degenerate
// triangle).
//
// Coordinates: each screen ("panel") is drawn on its own, x 0..127 from the viewer's left, y 0..63 down. A draw
// function is called once for the left panel and once for the right one with the same t. Nothing is drawn across
// the post: an actor is whole on one panel, and a crossing hides it for CROSS_MS (eleven 12 Hz frames).
//
// Parts of the engine, in the order they appear:
//   timing     eased segments, frames, breathing, a repeatable pseudo-random number
//   pictures   plates (128 x 64, packed) for a set's night plate and its lit-detail plane; masked sprites (art +
//              opaque mask) with mirror, offset, squash, integer zoom, breathing, a clip box and a night look
//   actors     named poses and timed moves (hold, glide, walk with the two planted poses, hop on an arc)
//   effects    bubbles, ripples, falling straw, zzz, window panes, lamp glow and reflections, stars
#pragma once
#include <cmath>
#include <cstdint>
#include "stage.h"

#define STORY_KEEP __attribute__((noinline))
// The PC harness defines STORY_CHOP to count actors drawn partly off their panel (a chopped animal); on the
// board it does nothing.
#ifndef STORY_CHOP
#define STORY_CHOP(x0, x1) ((void) 0)
#endif

namespace story {

using esphome::display::Display;
using esphome::display::COLOR_ON;
using esphome::display::COLOR_OFF;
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
using stage::tri;

static const int32_t FRAME_MS = 83;                // one 12 Hz frame
static const int32_t CROSS_MS = 917;               // a crossing: the actor is hidden for eleven 12 Hz frames
static const int W = 128, H = 64;
static const float PI_F = 3.14159265f;

// ================================================================ timing helpers (all from t)
// 0..1 over [t0, t0 + d], eased (stage::ease kinds)
inline float sg(int32_t t, int32_t t0, int32_t d, uint8_t e = stage::E_SMOOTH) { return stage::seg(t, t0, d, e); }
// the frame index of t (12 Hz): use it to step things in whole frames
inline int32_t frame_of(uint32_t t) { return (int32_t) (t / FRAME_MS); }
// breathing after the farewell: the sleeping flank rises 2 px over 1.6 s and sinks over 1.6 s (0 at the farewell)
inline float breath(uint32_t t, uint32_t bye, float px = 2.0f) {
  if (t < bye) return 0;
  const float ph = (float) ((t - bye) % 3200) / 3200.0f;
  return px * 0.5f * (1 - cosf(2 * PI_F * ph));
}
// a cheap repeatable pseudo-random number 0..1 for (a, b): particles from t alone
inline float hash01(uint32_t a, uint32_t b = 0) {
  uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2));
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  return (float) (h & 0xffff) / 65535.0f;
}

// ================================================================ pictures
// A plate: one 128 x 64 one-bit picture (row-major, MSB = leftmost, 16 bytes a row) packed with PackBits: a control
// byte c < 128 is followed by c + 1 literal bytes; c >= 128 repeats the next byte c - 126 times (2..129).
struct Plate {
  const uint8_t *d;
  uint16_t n;
};
// A set: a night plate (always drawn) and a lit-detail plane drawn over it while the lamp is on (bulb core, the
// broad reflected patches, the readable floor). On the farewell the lit plane goes in one frame.
struct Set {
  Plate night, lit;
};
// A sprite: a crop (x, y, w, h) of a cw x ch canvas; art = white pixels, mask = the opaque shape (art included),
// both one bit, ((w + 7) / 8) bytes a row. mask == nullptr: no black, only the art is drawn.
// All poses of one animal share the canvas, so the same (x, y) puts its feet on the same floor.
struct Spr {
  uint8_t cw, ch, x, y, w, h;
  const uint8_t *art, *mask;
};

STORY_KEEP inline void put8(Display &it, int pos, uint8_t v, bool on) {
  const int y = pos >> 4, x0 = (pos & 15) * 8;
  for (int k = 0; k < 8; k++)
    if (v & (0x80 >> k)) it.draw_pixel_at(x0 + k, y, on ? COLOR_ON : COLOR_OFF);
}
// one packed byte of a plate moved by (dx, dy), clipped to the panel
STORY_KEEP inline void put8_at(Display &it, int pos, uint8_t v, bool on, int dx, int dy) {
  const int y = (pos >> 4) + dy, x0 = (pos & 15) * 8 + dx;
  if (y < 0 || y >= H || x0 <= -8 || x0 >= W) return;
  for (int k = 0; k < 8; k++)
    if ((v & (0x80 >> k)) && x0 + k >= 0 && x0 + k < W) it.draw_pixel_at(x0 + k, y, on ? COLOR_ON : COLOR_OFF);
}
// a plate drawn moved by (dx, dy) px (a set sliding in, settling, parting leaves); added 2026-12-06 (part 3)
STORY_KEEP inline void plate_at(Pen &p, const Plate &pl, int dx, int dy, bool on = true) {
  if (!pl.d) return;
  if (!dx && !dy) {
    const uint8_t *s = pl.d, *e = pl.d + pl.n;
    int pos = 0;
    while (s < e && pos < 1024) {
      const uint8_t c = *s++;
      if (c < 128) {
        for (int k = 0; k <= c && s < e && pos < 1024; k++) put8(p.it, pos++, *s++, on);
      } else {
        if (s >= e) break;
        const uint8_t v = *s++;
        const int n = c - 126;
        if (!v) { pos += n; continue; }
        for (int k = 0; k < n && pos < 1024; k++) put8(p.it, pos++, v, on);
      }
    }
    return;
  }
  const uint8_t *s = pl.d, *e = pl.d + pl.n;
  int pos = 0;
  while (s < e && pos < 1024) {
    const uint8_t c = *s++;
    if (c < 128) {
      for (int k = 0; k <= c && s < e && pos < 1024; k++) put8_at(p.it, pos++, *s++, on, dx, dy);
    } else {
      if (s >= e) break;
      const uint8_t v = *s++;
      const int n = c - 126;
      if (!v) { pos += n; continue; }
      for (int k = 0; k < n && pos < 1024; k++) put8_at(p.it, pos++, v, on, dx, dy);
    }
  }
}
// draw a plate: its white pixels white (on = false: its white pixels black, to cut a shape out)
STORY_KEEP inline void plate(Pen &p, const Plate &pl, bool on = true) {
  plate_at(p, pl, 0, 0, on);
}
// a set: night plate, and the lit plane while lit
inline void set(Pen &p, const Set &s, bool lit) {
  plate(p, s.night);
  if (lit) plate(p, s.lit);
}

// How a sprite is drawn.
enum Look : uint8_t {
  FULL = 0,     // art white, the rest of the mask black (covers what is behind)
  DIM,          // the lamp is out: mask edge and art kept on a 1-in-4 dot screen, edge solid (a dim animal)
  SIL,          // the whole mask white (a silhouette against the dark)
  ART_ONLY,     // only the art pixels, nothing black
};
// Breathing: the flank (canvas columns c0..c1, rows top..bot) is stretched upwards by lift px at its middle column,
// less towards c0 and c1; everything above the flank in those columns moves up with it; bot stays put (the edge
// that carries the weight and the cheek on the bed do not move).
struct Breath {
  float lift;
  uint8_t c0, c1, top, bot;
};
struct Fx {
  bool mir = false;              // mirrored left-right inside the canvas
  float sy = 1.0f;               // squash (< 1) or stretch (> 1), the canvas bottom stays put
  uint8_t zoom = 1;              // integer enlargement (close-ups), from the canvas top-left
  float zoomf = 0;               // if > 0: any enlargement (a push-in), used instead of zoom; added 2026-12-07
  uint8_t look = FULL;
  const Breath *br = nullptr;
  int x0 = 0, y0 = 0, x1 = W - 1, y1 = H - 1;   // clip box on the panel (a kennel door, a curtain)
  bool actor = false;            // an actor: must lie whole on its panel (the harness counts chops)
};
inline bool sbit(const uint8_t *b, int bpr, int u, int v) { return b[v * bpr + (u >> 3)] & (0x80 >> (u & 7)); }
// is canvas pixel (c, r) inside the sprite's mask (or art when there is no mask)
inline bool in_mask(const Spr &s, int c, int r) {
  const int u = c - s.x, v = r - s.y;
  if (u < 0 || v < 0 || u >= s.w || v >= s.h) return false;
  return sbit(s.mask ? s.mask : s.art, (s.w + 7) / 8, u, v);
}
// Draw sprite s with its canvas top-left at panel (x, y).
STORY_KEEP inline void sprite(Pen &p, const Spr &s, int x, int y, const Fx &f = Fx()) {
  const int bpr = (s.w + 7) / 8, ch = s.ch;
  const float z = f.zoomf > 0 ? f.zoomf : (float) (f.zoom ? f.zoom : 1);
  const float sy = f.sy > 0.05f ? f.sy : 0.05f;
  // horizontal extent of the art on the panel
  const int ca = f.mir ? s.cw - (s.x + s.w) : s.x;
  const int xa = x + (int) floorf(ca * z), xb = x + (int) ceilf((ca + s.w) * z) - 1;
  if (f.actor && (xa < 0 || xb > W - 1)) STORY_CHOP(xa, xb);
  int X0 = xa > f.x0 ? xa : f.x0, X1 = xb < f.x1 ? xb : f.x1;
  if (X0 < 0) X0 = 0;
  if (X1 > W - 1) X1 = W - 1;
  // vertical extent: from the top of the crop (squashed, lifted by breathing) to the canvas bottom
  const int lift = f.br ? (int) ceilf(f.br->lift) + 1 : 0;
  const int ytop = y + (int) floorf((ch - (ch - s.y) * sy) * z) - (int) ceilf(lift * z), ybot = y + (int) ceilf(ch * z) - 1;
  int Y0 = ytop > f.y0 ? ytop : f.y0, Y1 = ybot < f.y1 ? ybot : f.y1;
  if (Y0 < 0) Y0 = 0;
  if (Y1 > H - 1) Y1 = H - 1;
  if (X1 < X0 || Y1 < Y0) return;
  const uint8_t *mk = s.mask ? s.mask : s.art;
  for (int Y = Y0; Y <= Y1; Y++) {
    const float dr = ((float) (Y - y) + 0.5f) / z;                    // canvas row (continuous) of this panel row
    const float r_sq = ch - (ch - dr) / sy;                           // after the squash
    for (int X = X0; X <= X1; X++) {
      const int dc = (int) floorf(((float) (X - x) + 0.5f) / z);
      const int c = f.mir ? s.cw - 1 - dc : dc;
      float rr = r_sq;
      if (f.br && c >= f.br->c0 && c <= f.br->c1 && f.br->lift > 0) {
        const Breath &b = *f.br;
        const float l = b.lift * sinf(PI_F * (c - b.c0 + 0.5f) / (float) (b.c1 - b.c0 + 1));
        if (rr <= b.bot + 1) {
          const float top = b.top - l;
          if (rr >= top) rr = b.bot + 1 - (b.bot + 1 - rr) * (float) (b.bot + 1 - b.top) / (b.bot + 1 - top);
          else rr = rr + l;
        }
      }
      const int r = (int) floorf(rr);
      const int u = c - s.x, v = r - s.y;
      if (u < 0 || v < 0 || u >= s.w || v >= s.h) continue;
      if (!sbit(mk, bpr, u, v)) continue;
      bool on = sbit(s.art, bpr, u, v);
      switch (f.look) {
        case SIL: on = true; break;
        case ART_ONLY: if (!on) continue; break;
        case DIM: {
          const bool edge = !in_mask(s, c - 1, r) || !in_mask(s, c + 1, r) || !in_mask(s, c, r - 1) || !in_mask(s, c, r + 1);
          on = on && (edge || (((X & 1) == 0) && ((Y & 1) == 0)));
          break;
        }
        default: break;
      }
      p.it.draw_pixel_at(X, Y, on ? COLOR_ON : COLOR_OFF);
    }
  }
}

// ================================================================ actors
// An actor is a list of keys. Key i holds from keys[i].t until keys[i + 1].t. If key i + 1 has a motion other than
// HOLD, the actor travels from key i's place to key i + 1's place during [keys[i].t, keys[i + 1].t] (a key with the
// same place before it fixes the start of the move). Panel OFF hides it (a crossing: hide at tc, reveal at
// tc + CROSS_MS on the other panel).
enum Motion : uint8_t { HOLD = 0, GLIDE, WALK, HOP, BACKUP };   // BACKUP: walking backwards (facing as key i)
static const uint8_t MIR = 0x80;                   // or'ed into Key::how: mirrored (facing left for a right-facing art)
enum Panel : uint8_t { PL = 0, PR = 1, OFF = 2 };
struct Key {
  uint32_t t;
  uint8_t pose, panel;
  int16_t x, y;                                    // the canvas top-left on the panel
  uint8_t how;                                     // Motion | MIR
};
struct Actor {
  const Spr *const *poses;
  const Key *keys;
  uint8_t n;
  uint8_t walk_a, walk_b;                          // the two planted poses that carry a walk
  uint8_t crouch, air;                             // hop: the compressed pose and the pose in the air
  uint16_t step_ms;                                // one walking step
  uint8_t hop_px;                                  // height of a hop's arc
};
struct Placed {
  bool vis;
  uint8_t panel, pose;
  int x, y;
  bool mir;
  float k;                                         // progress of the current move 0..1 (1 when holding)
  uint8_t key;                                     // index of the key in force
};
STORY_KEEP inline Placed place(const Actor &a, uint32_t t) {
  Placed q{false, OFF, 0, 0, 0, false, 1, 0};
  int i = -1;
  for (int k = 0; k < a.n; k++)
    if (a.keys[k].t <= t) i = k;
  if (i < 0) return q;
  const Key &A = a.keys[i];
  q.key = (uint8_t) i;
  q.panel = A.panel;
  q.pose = A.pose;
  q.x = A.x;
  q.y = A.y;
  q.mir = A.how & MIR;
  if (i + 1 < a.n && (a.keys[i + 1].how & 0x7f) != HOLD && a.keys[i + 1].panel == A.panel) {
    const Key &B = a.keys[i + 1];
    const uint8_t m = B.how & 0x7f;
    const int32_t d = (int32_t) (B.t - A.t), e = (int32_t) (t - A.t);
    const float u = d > 0 ? (float) e / (float) d : 1;
    float k = m == WALK || m == BACKUP ? stage::ease(stage::E_LIN, u) : stage::ease(stage::E_SMOOTH, u);
    q.k = u;
    q.x = ri(lerp(A.x, B.x, k));
    q.y = ri(lerp(A.y, B.y, k));
    q.mir = m == BACKUP ? (A.how & MIR) : (B.how & MIR);
    if (m == WALK || m == BACKUP) {
      q.pose = ((e / (a.step_ms ? a.step_ms : 240)) & 1) ? a.walk_b : a.walk_a;
    } else if (m == HOP) {
      if (u < 0.2f || u > 0.88f) {
        q.pose = a.crouch;
        q.x = u < 0.2f ? A.x : B.x;
        q.y = u < 0.2f ? A.y : B.y;
      } else {
        const float v = (u - 0.2f) / 0.68f;
        q.pose = a.air;
        q.x = ri(lerp(A.x, B.x, v));
        q.y = ri(lerp(A.y, B.y, v) - a.hop_px * 4 * v * (1 - v));
      }
    } else {
      q.pose = A.pose;
    }
  }
  q.vis = q.panel != OFF;
  return q;
}
// draw an actor on this panel if it is there; returns where it was put (for props held in its mouth and the like)
inline Placed actor(Pen &p, bool left, uint32_t t, const Actor &a, Fx f = Fx()) {
  const Placed q = place(a, t);
  if (!q.vis || (q.panel == PL) != left) return q;
  f.mir = q.mir != f.mir;
  f.actor = true;
  sprite(p, *a.poses[q.pose], q.x, q.y, f);
  return q;
}

// ================================================================ code-drawn effects
// Bubbles rising from (x, y): one every gap ms from t0 to t1, each rises rise px a second, wobbles, grows from 2 to
// r px and pops after life ms. Ring bubbles (white ring, black inside) read on dark water.
STORY_KEEP inline void bubbles(Pen &p, int x, int y, uint32_t t, uint32_t t0, uint32_t t1, int gap, int rise, int r, int life) {
  if (t < t0) return;
  const int32_t e = (int32_t) (t - t0);
  for (int k = e / gap; k >= 0 && k > e / gap - (life / gap + 1); k--) {
    const int32_t born = k * gap, age = e - born;
    if (age < 0 || age > life || (uint32_t) born + t0 > t1) continue;
    const float a = (float) age / (float) life;
    const int bx = x + ri(2.5f * sinf(a * 6.0f + k * 1.7f) + (hash01(k, 7) - 0.5f) * 4);
    const int by = y - ri(rise * age / 1000.0f);
    const int rr = 2 + ri((r - 2) * a);
    stage::ring(p, bx, by, rr, rr > 2 ? 2 : 1);
  }
}
// A ripple: an ellipse ring that widens from r0 to r1 px over dur ms from t0 and then is gone (2 px line, flat 3:1).
STORY_KEEP inline void ripple(Pen &p, int cx, int cy, uint32_t t, uint32_t t0, int dur, int r0, int r1) {
  if (t < t0 || t > t0 + (uint32_t) dur) return;
  const float a = (float) (t - t0) / (float) dur, r = r0 + (r1 - r0) * a;
  oval(p, cx, cy, r, r / 3 + 1);
  oval(p, cx, cy, r - 2, r / 3 - 1, false);
}
// Falling straw: n stalks drop from (x0, y0) to the floor y1 between t0 and t0 + dur, spreading by spread px,
// tumbling; they stay where they landed. Each stalk is a 2 px bar 5 px long.
STORY_KEEP inline void straw_fall(Pen &p, int x0, int y0, int y1, uint32_t t, uint32_t t0, int dur, int n, int spread) {
  if (t < t0) return;
  for (int k = 0; k < n; k++) {
    const float d0 = k * 0.12f, a = clampf(((float) (t - t0) / dur - d0) / (1 - d0 * 1.0f), 0, 1);
    const float fx = x0 + (hash01(k, 3) - 0.5f) * spread * a, fy = y0 + (y1 - y0) * a * a;
    const float ang = a < 1 ? (hash01(k, 5) * 3 + a * 5) : hash01(k, 9) * 0.6f;
    const float dx = 2.5f * cosf(ang), dy = 2.5f * sinf(ang);
    bar(p, fx - dx, fy - dy, fx + dx, fy + dy, 2);
  }
}
// zzz: three Z letters drifting up from (x, y) in a 2.4 s loop, sizes 5, 7, 9 (strokes 2 px)
inline void zletter(Pen &p, int x, int y, int s) {
  box(p, x, y, s, 2);
  box(p, x, y + s - 2, s, 2);
  bar(p, x + s - 1.5f, y + 1.5f, x + 0.5f, y + s - 1.5f, 2);
}
STORY_KEEP inline void zzz(Pen &p, int x, int y, uint32_t t, uint32_t t0) {
  if (t < t0) return;
  const int32_t e = (int32_t) (t - t0);
  for (int k = 0; k < 3; k++) {
    const int32_t a = (e + k * 800) % 2400;
    if (e < k * 800) continue;
    const float u = a / 2400.0f;
    const int s = 5 + k;
    zletter(p, x + ri(u * 10 + 2 * sinf(u * 6)), y - ri(u * 16), s);
  }
}
// A window pane w x h at (x, y): lit = filled white with a 2 px black cross; dark = its sill only (a 2 px bar
// under it, 1 px wider each side), as the direction says. (Until part 3 a dark pane also had two corner dots:
// with the sill they read as a little face, so they went.)
STORY_KEEP inline void pane(Pen &p, int x, int y, int w, int h, bool lit) {
  box(p, x - 1, y + h + 1, w + 2, 2);                     // the sill, always (1 px wider each side: neighbours stay apart)
  if (lit) {
    box(p, x, y, w, h);
    box(p, x + w / 2 - 1, y, 2, h, false);
    box(p, x, y + h / 2 - 1, w, 2, false);
  }
}
// A hanging lamp's glow: the bulb core (disc r) and rays (n short bars) of a lit lamp at (cx, cy); and a broad
// reflected patch (a flat white oval) for the lit-detail plane drawn by code.
inline void bulb(Pen &p, int cx, int cy, int r, int rays) {
  disc(p, cx, cy, r);
  for (int k = 0; k < rays; k++) {
    const float a = PI_F * (0.15f + 0.7f * k / (rays > 1 ? rays - 1 : 1));
    bar(p, cx + (r + 3) * cosf(a), cy + (r + 3) * sinf(a), cx + (r + 6) * cosf(a), cy + (r + 6) * sinf(a), 2);
  }
}
inline void reflection(Pen &p, int cx, int cy, int rx, int ry) { oval(p, cx, cy, (float) rx, (float) ry); }
// stars: n twinkling points in the box (x, y, w, h); each is a dot that becomes a small cross for 400 ms now and then
STORY_KEEP inline void stars(Pen &p, int x, int y, int w, int h, int n, uint32_t t, uint32_t seed) {
  for (int k = 0; k < n; k++) {
    const int sx = x + ri(hash01(k, seed) * (w - 1)), sy = y + ri(hash01(k, seed + 1) * (h - 1));
    const uint32_t per = 2600 + (uint32_t) (hash01(k, seed + 2) * 2200);
    const bool tw = ((t + (uint32_t) (hash01(k, seed + 3) * per)) % per) < 400;
    box(p, sx, sy, 1, 1);
    if (tw) { box(p, sx - 1, sy, 3, 1); box(p, sx, sy - 1, 1, 3); }
  }
}

}  // namespace story

#include "animals_art.h"
