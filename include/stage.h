// Screen acts for five garage features: clock, weather, "borrow my engine", "last car home", door deliveries and
// counting.
// Each of the two 128 x 64 screens calls stage::draw() with its own side. White on black, nothing thinner than
// 3 px that carries meaning, no text except digits, the degree sign, "C" and the minus sign.
//
// Stage coordinates: x grows to the viewer's right, y grows down. The stage is 301 px wide: left screen x 0..127,
// the gap (the "tunnel", about 12 mm) x 128..172, right screen x 173..300. Things inside the gap are hidden.
// Time: every motion is computed from the now_ms passed in (never from a clock of its own), so the PC harness
// and the board agree. One static State, no dynamic allocation.
//
// ---- the acts, what each call means, and the timing ----
//
// CLOCK      hours on the left screen, minutes on the right (24 h), 30 px tall, in the upper 32 rows; a road at
//            y 57 and a tunnel lip at each inner edge. A little car is parked under one pair of digits, nose to the
//            tunnel. set_time() is called before every frame.
//            - every second the car's wiper flips between upright and diagonal (from the clock's seconds);
//            - when the minute changes, the changed digits drop in (bounce, 400 ms) and the car drives through
//              the tunnel to the other parking spot (CROSS_MS 4000: 3600 ms drive, eased start and stop, hidden in
//              the gap for about 3 frames, then a nose dip and a quick flip so the nose faces the tunnel again);
//            - at minute 0 of each hour (once per hour, only while CLOCK is the act) and on clock_hourly(): the
//              hourly act, CLOCK_HOURLY_MS 12000. The car drives into the tunnel (0 to 1.5 s), comes out on the other
//              side towing a bed with a pigeon under the blanket (2.1 to 4.9 s: car, then drawbar, then bed), the bed
//              rocks twice (to 6.3 s), the pigeon sits bolt upright (6.3), turns to look at the driver (6.9),
//              pulls the blanket over its head (8.0 to 8.8), the rig reverses into the tunnel (9.4 to 10.8) and the
//              car comes back out alone to its new spot, nose dip and flip (11.0 to 12.0). The car changes side.
//            - clock not set yet (valid = false): four fat dashes, the car parked left, the wiper still ticks.
// WEATHER    left screen: a pigeon standing on the garage gutter, sky above; right screen: the same gutter and the
//            temperature (about 30 px tall digits, a minus sign as heavy as a digit, a degree ring and a C).
//            set_weather(have, kind, day, temp) any time; the scene is a loop of WEATHER_LOOP_MS (8000): the
//            action takes the first 6 s, then a quiet 2 s. kinds: 0 clear (day: a patch of sun on the gutter, two
//            hops into it; night: crescent, the pigeon tucks its head in), 1 partly cloudy (a cloud covers the sun or
//            moon, pauses, uncovers it, the pigeon leans round it as it peeks out), 2 cloudy (two broad clouds, one
//            overtakes the other, the pigeon looks up twice), 3 fog (three ribbons drift in: feet go, then the body,
//            the beak pokes through), 4 drizzle (one drop hangs from the gutter lip, falls, one ring; the pigeon
//            follows it with its head), 5 rain (umbrella opens, drops run off its rim into puddles), 6 snow (two
//            fat flakes seesaw down, one lands on the pigeon's head like a hat, it shakes it off), 7 thunderstorm
//            (low cloud, a bolt grows in three strokes, the pigeon ducks under its wing, peeks as it retracts).
//            Sun by day, crescent by night, wherever the sky shows (not in fog or thunder). have = false: the
//            pigeon looks out over an empty gutter and the sign reads "--°C".
//            weather_shutter(true): a drawn roller shutter starts down and lifts across both screens in SHUTTER_MS
//            (640 = 8 frames), and the scene's loop restarts so the action plays under it. weather_shutter(false):
//            lowers it in SHUTTER_MS and it stays down. Idle weather keeps the shutter up.
// ENGINE     the little car on the left (parking spot x 68), a big ear on the right.
//            E_READY  bonnet shut, ear folded; four wheel nuts pop in under the ear (0.2 to 1.1 s), the car idles.
//            E_LISTEN bonnet flips open and the ear opens (250 ms, overshoot); engine_level() lifts 1 to 4 fat puffs
//                     out of the bonnet at once and they fall back over about 300 ms each; engine_progress(k) =
//                     part of the 4 s take used: four nuts minus one per second (each pops away in 240 ms).
//            E_PLAY   the ear folds and sinks away, the bonnet shuts, the vehicle (engine_vehicle) crosses from the
//                     left spot (x 68) to the right spot (x 232) by engine_progress (0..1, eased at both ends, so it
//                     follows the sound that is really playing); engine_level() lifts the body up to 3 px above
//                     its wheels (rises at once, settles over about 250 ms). Wheels turn with distance.
//                     Each PLAY start puts the vehicle back on the left spot (a replay).
//            E_INVITE the vehicle parked on the right; above it a five-point star inside a turning arrow (pops in
//                     in 400 ms, pulses once a second): tap the star pad.
//            E_QUIET  nothing was heard: the ear droops, the car shrugs twice, the bonnet closes (QUIET_MS 1600).
// LASTCAR    L_ARRIVE (LASTCAR_ARRIVE_MS 3000): the car pops in near the left tunnel lip while a house-shaped
//            opening with a big 3 above it rises on the right (0 to 0.8 s); 1.0 to 3.0 s the car rolls through the
//            gap and stops a car length before the opening; then it waits (the wiper ticks).
//            L_HOME (LASTCAR_SLEEP_MS 7000), allowed at any time (with or without ARRIVE, also mid-roll): from where
//            the car is (or from the driveway with the house drawn), 0 to 1 s the car noses into the dark opening;
//            1.0 to 2.2 s a door slides down over it and the 3 shrinks away; 2.2 to 2.7 s the house squashes into a
//            line; 2.7 to 3.3 s one eye opens on each screen, sleepy; lids half down at 5 s, closed to two curved
//            strokes at 6 s, the strokes sink, black from 7 s until the firmware changes the act.
// DELIVERY   delivery_call(door 0..4): the door number and the parcel large on the left (drops in, 0.45 s), the
//            place rises on the right (0.2 to 1.2 s), 1.0 to 1.5 s the parcel shrinks onto the roof of the waiting
//            car (the car dips on the landing); then it waits (the parcel gives a little hop every 2.5 s).
//            delivery_done(): the car drives through the gap (0 to 2 s), brakes with a nose dip (2.0 to 2.24 s),
//            tips the parcel off in an arc: it lands DELIVERY_LAND_MS (2700) after the call; the place's joke
//            plays and the finished picture holds from DELIVERY_DONE_MS (5000) until the firmware changes the act.
//            bakery: the sack drops into the oven, a loaf slides out on a peel; market: the apple rolls into the
//            empty space beside two others; park: the ball lands on the swing, it rocks forward and back once;
//            lake: the duck slips off the jetty, tips tail-up, bobs upright between two rings; railway station: a
//            carriage pulls up beside the clock, the suitcase goes in at the window and rolls away with it.
// COUNT      count_show(n 1..5): a big numeral drops in on the left with n fat dots under it (the new dot pops),
//            the place for door n rises on the right (600 ms). n = 5: all five dots do a wave for 2 s.
// NONE       nothing is drawn (the firmware draws its normal eyes).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "eyes.h"
#include "stage_art.h"

// Helpers are kept out of line: flash is tight and the calls are cheap.
#define STAGE_KEEP __attribute__((noinline))

namespace stage {

using esphome::display::Display;
using esphome::display::COLOR_ON;
using esphome::display::COLOR_OFF;

enum Act : uint8_t { NONE = 0, CLOCK, WEATHER, ENGINE, LASTCAR, DELIVERY, COUNT, N_ACTS };
enum EnginePhase : uint8_t { E_READY = 0, E_LISTEN, E_PLAY, E_INVITE, E_QUIET };
enum LastPhase : uint8_t { L_ARRIVE = 0, L_HOME };

// ---- durations the firmware may use (ms)
static const uint32_t SHUTTER_MS = 640;            // weather shutter up or down (8 frames)
static const uint32_t CLOCK_HOURLY_MS = 12000;     // the hourly act, from its start to the car parked again
static const uint32_t LASTCAR_ARRIVE_MS = 3000;    // ARRIVE: from the call to the car stopped on the driveway
static const uint32_t LASTCAR_SLEEP_MS = 7000;     // HOME: from the call to black screens
static const uint32_t DELIVERY_LAND_MS = 2700;     // delivery_done() to the parcel landing (wooden notes, bay swell)
static const uint32_t DELIVERY_DONE_MS = 5000;     // delivery_done() to the finished picture
static const uint32_t CROSS_MS = 4000;             // the clock car's crossing each minute
static const uint32_t QUIET_MS = 1600;             // the "too quiet" shrug
static const uint32_t WEATHER_LOOP_MS = 8000;      // one weather loop

static const int SW = 128, SH = 64, GAP = 45;
static const int RIGHT0 = SW + GAP;                // stage x of the right screen's column 0
static const int ROAD = 57;                        // top of the road (3 px thick)
static const int SPOT_L = 68, SPOT_R = 232;        // the two parking spots (car centre)
static const float PI_F = 3.14159265f;

// ---------------------------------------------------------------- small helpers
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline int ri(float v) { return (int) (v + 1024.5f) - 1024; }
inline int32_t since(uint32_t now, uint32_t t0) { return (int32_t) (now - t0); }

enum Ease : uint8_t { E_SMOOTH = 0, E_IN, E_OUT, E_LIN, E_BACK, E_TRAP };
// u in 0..1 -> 0..1. E_BACK overshoots by about 10 % and settles; E_TRAP speeds up over the first quarter,
// runs at constant speed, slows down over the last quarter (a vehicle).
STAGE_KEEP inline float ease(uint8_t e, float u) {
  u = clampf(u, 0, 1);
  switch (e) {
    case E_IN: return u * u;
    case E_OUT: return 1 - (1 - u) * (1 - u);
    case E_LIN: return u;
    case E_BACK: {
      const float c = 1.70158f, v = u - 1;
      return 1 + v * v * ((c + 1) * v + c);
    }
    case E_TRAP: {
      const float a = 0.25f, k = 1 / (1 - a);
      if (u < a) return k * u * u / (2 * a);
      if (u < 1 - a) return k * (u - a / 2);
      return 1 - k * (1 - u) * (1 - u) / (2 * a);
    }
    default: return u * u * (3 - 2 * u);
  }
}
// eased fraction of a segment that starts t0 ms into an act and lasts dur ms
inline float seg(int32_t t, int32_t t0, int32_t dur, uint8_t e = E_SMOOTH) { return ease(e, (float) (t - t0) / (float) dur); }
inline float lerp(float a, float b, float k) { return a + (b - a) * k; }
// a short bump 0 -> 1 -> 0 over dur ms (a hop, a dip)
inline float bump(int32_t t, int32_t t0, int32_t dur) {
  if (t < t0 || t > t0 + dur) return 0;
  return sinf(PI_F * (float) (t - t0) / (float) dur);
}

// ---------------------------------------------------------------- the pen: stage coordinates on one screen
struct Pen {
  Display &it;
  int ox;                                          // stage x of this screen's column 0
};
inline esphome::Color col(bool on) { return on ? COLOR_ON : COLOR_OFF; }

STAGE_KEEP inline void box(Pen &p, int x, int y, int w, int h, bool on = true) {
  int x0 = x - p.ox, x1 = x0 + w, y1 = y + h;
  if (x0 < 0) x0 = 0;
  if (x1 > SW) x1 = SW;
  if (y < 0) y = 0;
  if (y1 > SH) y1 = SH;
  if (x1 <= x0 || y1 <= y) return;
  p.it.filled_rectangle(x0, y, x1 - x0, y1 - y, col(on));
}
// box from corner to corner (inclusive), corners in any order
inline void box2(Pen &p, int xa, int ya, int xb, int yb, bool on = true) {
  if (xa > xb) { const int t = xa; xa = xb; xb = t; }
  if (ya > yb) { const int t = ya; ya = yb; yb = t; }
  box(p, xa, ya, xb - xa + 1, yb - ya + 1, on);
}
STAGE_KEEP inline void disc(Pen &p, int cx, int cy, int r, bool on = true) {
  if (r < 0) return;
  if (cx + r < p.ox || cx - r >= p.ox + SW || cy + r < 0 || cy - r >= SH) return;
  if (r == 0) { box(p, cx, cy, 1, 1, on); return; }
  p.it.filled_circle(cx - p.ox, cy, r, col(on));
}
STAGE_KEEP inline void tri(Pen &p, int x1, int y1, int x2, int y2, int x3, int y3, bool on = true) {
  const int lo = x1 < x2 ? (x1 < x3 ? x1 : x3) : (x2 < x3 ? x2 : x3);
  const int hi = x1 > x2 ? (x1 > x3 ? x1 : x3) : (x2 > x3 ? x2 : x3);
  if (hi < p.ox || lo >= p.ox + SW) return;
  // A triangle whose three corners lie on one row is drawn as that row. ESPHome's filled_triangle never returns
  // when two corners of such a triangle coincide (its line stepper subtracts zero for ever): the garage would hang
  // and restart. Rounded corners do coincide now and then (review 2026-12-05, G2-1).
  if (y1 == y2 && y2 == y3) { box(p, lo, y1, hi - lo + 1, 1, on); return; }
  p.it.filled_triangle(x1 - p.ox, y1, x2 - p.ox, y2, x3 - p.ox, y3, col(on));
}
// thick straight stroke with round ends, w px wide
STAGE_KEEP inline void bar(Pen &p, float x0, float y0, float x1, float y1, float w, bool on = true) {
  const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  const int r = ri(w / 2 - 0.5f);
  if (len > 0.5f) {
    const float nx = -dy / len * w / 2, ny = dx / len * w / 2;
    tri(p, ri(x0 + nx), ri(y0 + ny), ri(x0 - nx), ri(y0 - ny), ri(x1 + nx), ri(y1 + ny), on);
    tri(p, ri(x0 - nx), ri(y0 - ny), ri(x1 - nx), ri(y1 - ny), ri(x1 + nx), ri(y1 + ny), on);
  }
  disc(p, ri(x0), ri(y0), r, on);
  disc(p, ri(x1), ri(y1), r, on);
}
// rounded box, corners (x0, y0) .. (x1, y1) inclusive, corner radius r
STAGE_KEEP inline void rbox(Pen &p, int x0, int y0, int x1, int y1, int r, bool on = true) {
  if (x0 > x1) { const int t = x0; x0 = x1; x1 = t; }
  if (y0 > y1) { const int t = y0; y0 = y1; y1 = t; }
  const int w = x1 - x0 + 1, h = y1 - y0 + 1;
  if (r > (w - 1) / 2) r = (w - 1) / 2;
  if (r > (h - 1) / 2) r = (h - 1) / 2;
  if (r < 1) { box(p, x0, y0, w, h, on); return; }
  box(p, x0 + r, y0, w - 2 * r, h, on);
  box(p, x0, y0 + r, w, h - 2 * r, on);
  disc(p, x0 + r, y0 + r, r, on);
  disc(p, x1 - r, y0 + r, r, on);
  disc(p, x0 + r, y1 - r, r, on);
  disc(p, x1 - r, y1 - r, r, on);
}
// filled ellipse by rows (small ones only: ry up to about 8)
STAGE_KEEP inline void oval(Pen &p, int cx, int cy, float rx, float ry, bool on = true) {
  if (rx < 0.5f || ry < 0.5f) return;
  const int n = (int) ry;
  for (int dy = -n; dy <= n; dy++) {
    const float k = 1 - (float) (dy * dy) / (ry * ry);
    const int hw = ri(rx * sqrtf(k > 0 ? k : 0));
    box(p, cx - hw, cy + dy, 2 * hw + 1, 1, on);
  }
}
// a ring w px thick
inline void ring(Pen &p, int cx, int cy, int r, int w) {
  disc(p, cx, cy, r);
  disc(p, cx, cy, r - w, false);
}

// one-bit stamp (row-major, MSB first, bpr bytes a row), top-left at (x, y); rows r0..r1-1 only.
// mirror: flipped left-right inside its width w. lean: the top row is shifted lean px, the bottom row 0 (shear).
STAGE_KEEP inline void stamp(Pen &p, const uint8_t *bits, int w, int bpr, int x, int y, bool mirror, int r0, int r1,
                             int lean = 0, int lean_h = 32) {
  if (x + w + (lean > 0 ? lean : -lean) < p.ox || x - (lean > 0 ? lean : -lean) >= p.ox + SW) return;
  for (int r = r0; r < r1; r++) {
    const int yy = y + r;
    if (yy < 0 || yy >= SH) continue;
    const int dx = lean ? (lean * (lean_h - 1 - r)) / lean_h : 0;
    for (int b = 0; b < bpr; b++) {
      const uint8_t v = bits[r * bpr + b];
      if (!v) continue;
      for (int k = 0; k < 8; k++) {
        if (!(v & (0x80 >> k))) continue;
        const int c = b * 8 + k;
        const int xx = x + dx + (mirror ? w - 1 - c : c) - p.ox;
        if (xx >= 0 && xx < SW) p.it.draw_pixel_at(xx, yy, COLOR_ON);
      }
    }
  }
}

// ---------------------------------------------------------------- digits
// Rounded bubble digits: each stroke is a bar with round ends, s px thick; joined strokes give round corners.
// Segment bits: 1 top, 2 upper right, 4 lower right, 8 bottom, 16 lower left, 32 upper left, 64 middle.
enum Glyph : uint8_t { G_DASH = 10, G_C = 11, G_DEG = 12, G_BLANK = 13 };
static const uint8_t SEGS[12] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x40, 0x39};
inline void hstroke(Pen &p, int x0, int x1, int y, int s, bool on = true) {
  const int r = (s - 1) / 2;
  box(p, x0, y - r, x1 - x0 + 1, s, on);
  disc(p, x0, y, r, on);
  disc(p, x1, y, r, on);
}
inline void vstroke(Pen &p, int x, int y0, int y1, int s, bool on = true) {
  const int r = (s - 1) / 2;
  box(p, x - r, y0, s, y1 - y0 + 1, on);
  disc(p, x, y0, r, on);
  disc(p, x, y1, r, on);
}
// glyph g at top-left (x, y), w x h, stroke s (odd). Digits 0..9, G_DASH, G_C, G_DEG (a ring, w wide).
STAGE_KEEP inline void glyph(Pen &p, uint8_t g, int x, int y, int w, int h, int s) {
  if (g == G_BLANK || w < 3 || h < 3) return;
  const int r = (s - 1) / 2;
  const int L = x + r, R = x + w - 1 - r, T = y + r, B = y + h - 1 - r, M = y + (h - 1) / 2;
  if (g == G_DEG) {
    ring(p, x + w / 2, y + w / 2, w / 2, s);
    return;
  }
  if (g == 1) {                                     // a stem with a flag, no foot
    const int c = x + (w * 3) / 5;
    vstroke(p, c, T, B, s);
    bar(p, (float) c, (float) T, (float) (c - w / 3), (float) (T + w / 3), (float) s);
    return;
  }
  if (g == 7) {                                     // a top bar and a straight diagonal
    hstroke(p, L, R, T, s);
    bar(p, (float) R, (float) T, (float) (L + w / 4), (float) B, (float) s);
    return;
  }
  const uint8_t m = SEGS[g];
  if (m & 1) hstroke(p, L, R, T, s);
  if (m & 8) hstroke(p, L, R, B, s);
  if (m & 64) hstroke(p, L, R, M, s);
  if (m & 2) vstroke(p, R, T, M, s);
  if (m & 4) vstroke(p, R, M, B, s);
  if (m & 16) vstroke(p, L, M, B, s);
  if (m & 32) vstroke(p, L, T, M, s);
}

// ---------------------------------------------------------------- the one state
struct State {
  uint8_t act;
  uint32_t t0;                     // act start
  // clock
  int8_t hh, mm, ss;
  bool valid, prev_valid;
  int8_t ph, pm;                   // the time shown before the last change (for the digit drop)
  int8_t hour_done;                // the hour whose hourly act already ran (-1 none)
  bool pending_cross, pending_hourly;
  uint32_t chg_ms;                 // when the digits last changed
  uint32_t run_ms;                 // when the current crossing or hourly act started
  uint8_t run;                     // 0 parked, 1 crossing, 2 hourly
  uint8_t side;                    // 0 parked left, 1 parked right (the side it is driving to while running)
  // weather
  bool w_have, w_day;
  uint8_t w_kind;
  int16_t w_temp;
  uint32_t w_ms;                   // start of the scene loop
  uint32_t sh_ms;                  // shutter move start
  uint8_t sh;                      // 0 up (idle), 1 lifting, 2 lowering
  // engine
  uint8_t e_phase, e_vehicle;
  bool e_after_listen;             // PLAY right after LISTEN (the ear and the bonnet close as it starts)
  uint32_t e_ms;
  float e_level, e_prog;
  float e_lift, e_puff;            // smoothed body lift and puff level
  uint32_t e_smooth_ms;
  uint8_t e_nuts;                  // nuts still there
  uint32_t e_nut_ms[4];            // when each nut popped away
  // last car home
  uint8_t l_phase;
  bool l_arrived;                  // ARRIVE was started
  uint32_t l_arrive_ms, l_home_ms;
  float l_x0;                      // car x when HOME started
  // delivery and count
  uint8_t d_door;
  bool d_done;
  uint32_t d_call_ms, d_done_ms;
  uint8_t c_n;
  uint32_t c_ms;
};
inline State &st() {
  static State s;
  return s;
}

// ---------------------------------------------------------------- scenery
inline void road(Pen &p) { box(p, p.ox, ROAD, SW, 3); }
// the tunnel lip at each inner edge: a post and a cap; drawn after the vehicles so they pass behind it
inline void lips(Pen &p) {
  if (p.ox == 0) {
    box(p, 121, 33, 5, 24);
    hstroke(p, 115, 129, 34, 5);
  } else {
    box(p, RIGHT0 + 2, 33, 5, 24);
    hstroke(p, RIGHT0 - 2, RIGHT0 + 12, 34, 5);
  }
}

// a wheel of radius r with one black marking that turns (angle a, radians)
inline void wheel(Pen &p, int x, int y, int r, float a) {
  disc(p, x, y, r);
  const float k = r * 0.5f;
  disc(p, ri(x + k * cosf(a)), ri(y + k * sinf(a)), 1, false);
}

// ---------------------------------------------------------------- vehicles
// Vehicles are drawn in their own units u (forward = +u) and mapped to the stage by x = cx + u * sx, so sx = -1
// faces left and sx near 0 is the middle of a flip. lift: body above the wheels (px, up is positive).
// wiper: -1 none, 0 upright, 1 diagonal. bonnet: 0 shut .. 1 open. ang: wheel angle (radians).
struct Veh {
  Pen &p;
  float cx, sx;
  int lift;
  int X(float u) const { return ri(cx + u * sx); }
  void rb(float u0, int y0, float u1, int y1, int r, bool on = true) const { rbox(p, X(u0), y0 - lift, X(u1), y1 - lift, r, on); }
  void bx(float u0, int y0, float u1, int y1, bool on = true) const { box2(p, X(u0), y0 - lift, X(u1), y1 - lift, on); }
  void tr(float u1, int y1, float u2, int y2, float u3, int y3, bool on = true) const {
    tri(p, X(u1), y1 - lift, X(u2), y2 - lift, X(u3), y3 - lift, on);
  }
  void dc(float u, int y, int r, bool on = true) const { disc(p, X(u), y - lift, r, on); }
};

// the little car: 33 px long, roof at y 31, wheels on the road (y 56)
STAGE_KEEP inline void car(Pen &p, float cx, float sx, int lift, float ang, int wiper, float bonnet) {
  if (cx + 20 < p.ox || cx - 20 >= p.ox + SW) return;
  Veh v{p, cx, sx, lift};
  v.dc(-9, 51, 7, false);
  v.dc(9, 51, 7, false);
  v.rb(-16, 41, 16, 50, 3);                                   // body
  v.rb(-15, 31, 3, 44, 4);                                    // cabin
  v.tr(1, 31, 1, 42, 12, 42);                                 // windscreen slope
  v.rb(-12, 34, -5, 40, 1, false);                            // side window
  v.bx(-2, 34, 1, 40, false);                                 // windscreen (black, for the wiper)
  v.tr(1, 34, 1, 40, 7, 40, false);
  if (wiper == 0) v.bx(0, 35, 2, 40);                         // wiper upright, 3 px
  else if (wiper == 1) bar(p, (float) v.X(-1), (float) (39 - lift), (float) v.X(5), (float) (36 - lift), 3);
  v.bx(14, 43, 16, 45, false);                                // headlight notch
  if (bonnet > 0.02f) {                                       // engine bay and the bonnet hinged at the windscreen
    v.bx(4, 41, 15, 45, false);
    const float a = bonnet * 75 * PI_F / 180, L = 11;
    bar(p, (float) v.X(16), (float) (42 - lift), (float) v.X(16 - L * cosf(a)), 42 - lift - L * sinf(a), 3);
  }
  // wheels stay on the road
  wheel(p, v.X(-9), 51, 5, ang * (sx < 0 ? -1 : 1));
  wheel(p, v.X(9), 51, 5, ang * (sx < 0 ? -1 : 1));
}

// the big lorry: a tall square box over a short cab, 52 px long
STAGE_KEEP inline void lorry(Pen &p, float cx, float sx, int lift, float ang) {
  if (cx + 30 < p.ox || cx - 30 >= p.ox + SW) return;
  Veh v{p, cx, sx, lift};
  static const int8_t WU[3] = {-19, -8, 18};
  for (int8_t u : WU) v.dc(u, 51, 7, false);
  v.rb(-26, 20, 10, 46, 2);                                   // cargo box
  v.bx(-17, 24, -15, 42, false);                              // ribs
  v.bx(-5, 24, -3, 42, false);
  v.rb(13, 30, 25, 49, 3);                                    // cab
  v.bx(17, 33, 22, 39, false);                                // window
  v.bx(-26, 45, 25, 49);                                      // chassis
  v.bx(11, 33, 12, 49, false);                                // gap between box and cab
  v.bx(11, 45, 12, 49);
  for (int8_t u : WU) wheel(p, v.X(u), 51, 5, ang * (sx < 0 ? -1 : 1));
}

// the tiny scooter: two small separated wheels, a low deck, a tall bent handlebar, a seat
STAGE_KEEP inline void scooter(Pen &p, float cx, float sx, int lift, float ang) {
  if (cx + 18 < p.ox || cx - 18 >= p.ox + SW) return;
  Veh v{p, cx, sx, lift};
  v.rb(-10, 45, 7, 49, 2);                                    // deck
  v.rb(-14, 36, -2, 40, 2);                                   // seat
  v.bx(-9, 40, -7, 45);                                       // seat post
  bar(p, (float) v.X(9), (float) (47 - lift), (float) v.X(6), (float) (25 - lift), 3);     // stem
  bar(p, (float) v.X(6), (float) (25 - lift), (float) v.X(12), (float) (24 - lift), 3);    // handlebar
  v.rb(4, 44, 12, 47, 1);                                     // front fender
  wheel(p, v.X(-10), 52, 4, ang * (sx < 0 ? -1 : 1));
  wheel(p, v.X(11), 52, 4, ang * (sx < 0 ? -1 : 1));
}

inline void vehicle(Pen &p, uint8_t kind, float cx, float sx, int lift, float ang) {
  if (kind == 1) lorry(p, cx, sx, lift, ang);
  else if (kind == 2) scooter(p, cx, sx, lift, ang);
  else car(p, cx, sx, lift, ang, -1, 0);
}

// ---------------------------------------------------------------- small shapes
// five-pointed star, outer radius r
inline void star(Pen &p, float cx, float cy, float r, bool on = true) {
  static const int8_t P5[5][2] = {{0, -100}, {95, -31}, {59, 81}, {-59, 81}, {-95, -31}};
  const float k = r / 100, q = r * 0.42f / 100;
  for (int i = 0; i < 5; i++) {
    const float px = P5[i][0], py = P5[i][1];
    tri(p, ri(cx + k * px), ri(cy + k * py), ri(cx - q * py), ri(cy + q * px), ri(cx + q * py), ri(cy - q * px), on);
  }
  disc(p, ri(cx), ri(cy), ri(r * 0.44f), on);
}
// a fluffy puff with a black outline (so it reads over white)
inline void puff(Pen &p, int x, int y, int r) {
  if (r < 1) return;
  disc(p, x, y, r + 2, false);
  disc(p, x - r, y + r / 2, (r * 2) / 3 + 2, false);
  disc(p, x + r, y + r / 2, (r * 2) / 3 + 2, false);
  disc(p, x, y, r);
  disc(p, x - r, y + r / 2, (r * 2) / 3);
  disc(p, x + r, y + r / 2, (r * 2) / 3);
}
// a cloud: flat bottom at y, w px wide, three round bumps on a flat base; outline = black margin around it
STAGE_KEEP inline void cloud(Pen &p, int x, int y, int w, int outline) {
  const int h = w / 6;
  for (int pass = outline ? 0 : 1; pass < 2; pass++) {
    const int g = pass ? 0 : outline;
    const bool on = pass != 0;
    rbox(p, x - g, y - h - g, x + w + g, y + g, h / 2 + g, on);
    disc(p, x + w / 4, y - h, h + g, on);
    disc(p, x + w / 2 + w / 12, y - h - h / 3, (h * 3) / 2 + g, on);
    disc(p, x + (w * 4) / 5, y - h, (h * 4) / 5 + g, on);
  }
}
// sun with eight turning rays
inline void sun(Pen &p, int cx, int cy, float a) {
  for (int k = 0; k < 8; k++) {
    const float b = a + k * PI_F / 4, c = cosf(b), s = sinf(b);
    bar(p, cx + 11 * c, cy + 11 * s, cx + 14 * c, cy + 14 * s, 3);
  }
  disc(p, cx, cy, 8);
}
// crescent moon, opening to the upper right
inline void moon(Pen &p, int cx, int cy) {
  disc(p, cx, cy, 10);
  disc(p, cx + 5, cy - 4, 9, false);
}
// a small four-point twinkle star
inline void twinkle(Pen &p, int x, int y, int r) {
  box(p, x - 1, y - r, 3, 2 * r + 1);
  box(p, x - r, y - 1, 2 * r + 1, 3);
}

// ---------------------------------------------------------------- the pigeon
// The stored pigeon (ART_PIGEON, 40 x 32, facing right) without legs; the code adds the legs and can turn the head
// (rows 0..13) about the neck. (x, y) = top-left of the 40 x 32 picture; standing, the feet end at y + 35.
struct Pose {
  int16_t head = 0;            // head angle in degrees, + = beak up
  int8_t hdx = 0, hdy = 0;     // head offset
  int8_t lean = 0;             // the top of the bird shifted this many px forward (+) or back
  int8_t dy = 0;               // the body lowered by this (crouch)
  uint8_t legs = 0;            // 0 standing, 1 crouched (short legs), 2 none (sitting)
  bool mirror = false;         // facing left
  bool head_on = true;
  bool body_on = true;
  bool tuck = false;            // head tucked under the wing: no head, a round shoulder instead
};
static const int PIG_W = 40, PIG_NECK = 14, PIG_PX = 26, PIG_PY = 13;

// the head alone, rotated about the neck point and moved; drawn at the stamp origin (x, y)
STAGE_KEEP inline void pigeon_head(Pen &p, int x, int y, const Pose &q) {
  const int lean_dx = (q.lean * (31 - PIG_PY)) / 32;
  if (q.head == 0) {
    stamp(p, ART_PIGEON, PIG_W, 5, x + q.hdx + lean_dx, y + q.hdy + q.dy, q.mirror, 0, PIG_NECK);
    return;
  }
  // inverse mapping over a small square around the neck: each target pixel looks up its source pixel
  const float a = q.head * PI_F / 180;
  const int c = ri(cosf(a) * 256), s = ri(sinf(a) * 256);
  const int pxs = q.mirror ? PIG_W - 1 - PIG_PX : PIG_PX;
  const int bx = x + pxs + q.hdx + lean_dx, by = y + PIG_PY + q.hdy + q.dy;
  const int sg = q.mirror ? -1 : 1;
  for (int dv = -15; dv <= 15; dv++) {
    const int yy = by + dv;
    if (yy < 0 || yy >= SH) continue;
    for (int du = -15; du <= 15; du++) {
      const int xx = bx + du - p.ox;
      if (xx < 0 || xx >= SW) continue;
      // screen y grows down: a positive angle turns the beak up (counter-clockwise on screen)
      const int u = du * sg;
      const int su = (u * c - dv * s) / 256, sv = (u * s + dv * c) / 256;
      const int col = PIG_PX + su, row = PIG_PY + sv;
      if (row < 0 || row >= PIG_NECK || col < 0 || col >= PIG_W) continue;
      if (ART_PIGEON[row * 5 + (col >> 3)] & (0x80 >> (col & 7))) p.it.draw_pixel_at(xx, yy, COLOR_ON);
    }
  }
}

STAGE_KEEP inline void pigeon(Pen &p, int x, int y, const Pose &q) {
  if (x + 50 < p.ox || x - 10 >= p.ox + SW) return;
  const int m = q.mirror ? -1 : 1;
  auto PX = [&](int c) { return q.mirror ? x + PIG_W - 1 - c : x + c; };
  if (q.body_on) {
    // legs first, under the belly
    if (q.legs < 2) {
      const int top = y + 30 + q.dy, foot = y + 33 + (q.legs == 1 ? 1 : 0);
      static const int8_t LX[2] = {17, 24};
      for (int lx : LX) {
        box2(p, PX(lx), top, PX(lx + 2), foot);
        box2(p, PX(lx - 1), foot, PX(lx + 4), foot + 2);
      }
    }
    stamp(p, ART_PIGEON, PIG_W, 5, x, y + q.dy, q.mirror, PIG_NECK, 32, q.lean * m, 32);
    // neck: keeps head and body joined when the head moves
    const int lean_dx = (q.lean * m * (31 - PIG_PY)) / 32;
    if (q.tuck) disc(p, PX(28), y + 13 + q.dy, 6);
    else if (q.head_on) disc(p, PX(PIG_PX - 1) + q.hdx / 2 + lean_dx, y + PIG_PY + q.dy + q.hdy / 2, 5);
  }
  if (q.head_on && !q.tuck) {
    Pose h = q;
    h.lean = (int8_t) (q.lean * m);
    pigeon_head(p, x, y, h);
  }
}

// ---------------------------------------------------------------- parcels
// Five parcels, drawn standing on (cx, bottom), scale k (1 = big, about 28 px; 0.45 = on the car roof).
enum Parcel : uint8_t { P_SACK = 0, P_APPLE, P_BALL, P_DUCK, P_CASE };
STAGE_KEEP inline void parcel(Pen &p, uint8_t kind, float cx, float bottom, float k, bool outline = true) {
  if (k < 0.08f) return;
  const int x = ri(cx), b = ri(bottom);
  auto S = [&](float v) { return ri(v * k); };
  const bool detail = k > 0.7f;
  for (int pass = outline ? 0 : 1; pass < 2; pass++) {
    const bool on = pass == 1;
    const int g = on ? 0 : 2;
    switch (kind) {
      case P_SACK:                                                   // flour sack: round belly, tied neck, two ears
        rbox(p, x - S(12) - g, b - S(22) - g, x + S(12) + g, b + g, S(8) + g, on);
        rbox(p, x - S(6) - g, b - S(28) - g, x + S(6) + g, b - S(20) + g, S(2) + g, on);
        tri(p, x - S(5), b - S(26) - g, x - S(11) - g, b - S(32) - g, x - S(2), b - S(30), on);
        tri(p, x + S(5), b - S(26) - g, x + S(11) + g, b - S(32) - g, x + S(2), b - S(30), on);
        if (on) box(p, x - S(7), b - S(22), S(14) + 1, detail ? 3 : 1, false);     // the tie
        break;
      case P_APPLE:                                                  // apple: round, stem, leaf
        disc(p, x - S(4), b - S(11), S(10) + g, on);
        disc(p, x + S(4), b - S(11), S(10) + g, on);
        disc(p, x, b - S(9), S(10) + g, on);
        bar(p, (float) x, (float) (b - S(20)), (float) (x + S(2)), (float) (b - S(27)), detail ? 3 + 2 * g : 2 + 2 * g, on);
        if (detail) disc(p, x + S(8), b - S(25), S(4) + g, on);
        if (on && detail) disc(p, x - S(6), b - S(14), 2, false);                   // shine
        break;
      case P_BALL:                                                   // ball with a black band
        disc(p, x, b - S(12), S(12) + g, on);
        if (on) {
          if (detail) {
            bar(p, (float) (x - S(11)), (float) (b - S(16)), (float) (x + S(11)), (float) (b - S(8)), 3, false);
          } else {
            bar(p, (float) (x - S(11)), (float) (b - S(13)), (float) (x + S(11)), (float) (b - S(11)), 1, false);
          }
        }
        break;
      case P_DUCK:                                                   // rubber duck facing right
        rbox(p, x - S(13) - g, b - S(13) - g, x + S(11) + g, b + g, S(6) + g, on);
        tri(p, x - S(13) - g, b - S(7), x - S(17) - g, b - S(17) - g, x - S(6), b - S(11), on);     // tail
        disc(p, x + S(5), b - S(18), S(7) + g, on);                                // head
        tri(p, x + S(10), b - S(21) - g, x + S(19) + g, b - S(17), x + S(10), b - S(14) + g, on);  // beak
        if (on && detail) {
          disc(p, x + S(6), b - S(20), 1, false);                                  // eye
          bar(p, (float) (x - S(8)), (float) (b - S(8)), (float) (x + S(2)), (float) (b - S(6)), 3, false);  // wing
        }
        break;
      default:                                                       // suitcase: handle, two straps
        rbox(p, x - S(14) - g, b - S(19) - g, x + S(14) + g, b + g, S(3) + g, on);
        rbox(p, x - S(6) - g, b - S(25) - g, x + S(6) + g, b - S(17), S(3) + g, on);
        if (on) {
          box2(p, x - S(3), b - S(22), x + S(3), b - S(20), false);               // handle hole
          if (detail) {
            box2(p, x - S(8) - 1, b - S(17), x - S(8) + 1, b - S(2), false);
            box2(p, x + S(8) - 1, b - S(17), x + S(8) + 1, b - S(2), false);
          }
        }
        break;
    }
  }
}

// ---------------------------------------------------------------- the five places (right screen)
// Each place fills a 64 x 64 area whose top-left is (x, y); the ground is at y + 56 (the road top - 1).
// anim: per-place state of its joke (see delivery).
struct PlaceAnim {
  float swing = 0;          // park: swing angle (radians)
  float carriage = -1;      // station: carriage left edge, x in the place (-1 = none)
  int hand = 0;             // station: minute hand step
};
inline void swing_set(Pen &p, int x, int y, float a, bool ball) {
  // two A-frames and a top beam; ropes from the beam to a broad seat
  bar(p, x + 4, y + 56, x + 13, y + 10, 3);
  bar(p, x + 22, y + 56, x + 13, y + 10, 3);
  bar(p, x + 42, y + 56, x + 51, y + 10, 3);
  bar(p, x + 60, y + 56, x + 51, y + 10, 3);
  hstroke(p, x + 11, x + 53, y + 10, 5);
  const float L = 30, sa = sinf(a), ca = cosf(a);
  const float sx0 = x + 25 + L * sa, sx1 = x + 39 + L * sa, sy = y + 10 + L * ca;
  bar(p, x + 25, y + 12, sx0, sy, 3);
  bar(p, x + 39, y + 12, sx1, sy, 3);
  rbox(p, ri(sx0) - 4, ri(sy), ri(sx1) + 4, ri(sy) + 3, 1);
  if (ball) parcel(p, P_BALL, (sx0 + sx1) / 2, sy, 0.5f);
}
inline void lake(Pen &p, int x, int y) {
  // a plank jetty on two posts at the left, the water line (y 45) with crests, two ripple dashes under it,
  // three bent reeds with cattails at the right
  box2(p, x, y + 35, x + 20, y + 38);
  box2(p, x + 3, y + 39, x + 5, y + 50);
  box2(p, x + 15, y + 39, x + 17, y + 50);
  hstroke(p, x + 2, x + 62, y + 45, 3);
  for (int i = 0; i < 5; i++) disc(p, x + 8 + i * 12, y + 43, 2);
  static const int8_t R[3][4] = {{53, 16, 51, 4}, {57, 9, 58, 3}, {62, 19, 63, -3}};
  for (const auto &r : R) {
    bar(p, x + r[0], y + 44, x + r[2], y + r[1] + 8, 3);
    rbox(p, x + r[2] - 2, y + r[1], x + r[2] + 2, y + r[1] + 9, 2);
    bar(p, x + r[2], y + r[1], x + r[2] + r[3] / 2, y + r[1] - 5, 3);
  }
}
inline void carriage(Pen &p, int x, int y, bool suitcase) {
  // a train carriage: body with two black windows; drawn over the bench with a black margin
  rbox(p, x - 2, y + 22, x + 46, y + 49, 4, false);
  rbox(p, x, y + 24, x + 44, y + 47, 3);
  box2(p, x + 5, y + 28, x + 19, y + 37, false);
  box2(p, x + 25, y + 28, x + 39, y + 37, false);
  box2(p, x, y + 41, x + 44, y + 43, false);
  if (suitcase) parcel(p, P_CASE, x + 12, y + 37, 0.38f, false);
}
STAGE_KEEP inline void place(Pen &p, uint8_t door, int x, int y, const PlaceAnim &a) {
  if (x + 64 < p.ox || x >= p.ox + SW) return;
  switch (door) {
    case 0: stamp(p, ART_BAKERY, 64, 8, x, y - 1, false, 0, 64); break;
    case 1: stamp(p, ART_MARKET, 64, 8, x, y - 3, false, 0, 64); break;
    case 2: swing_set(p, x, y, a.swing, false); break;
    case 3: lake(p, x, y); break;
    default: {
      stamp(p, ART_STATION, 64, 8, x, y + 4, false, 0, 64);
      // clock hands (the ring is in the picture): hour hand at 10, minute hand steps from 12
      const int cx = x + 22, cy = y + 17;
      const float mh = a.hand * PI_F / 6;
      bar(p, cx, cy, cx + 6 * sinf(mh), cy - 6 * cosf(mh), 3);
      bar(p, cx, cy, cx - 4, cy - 2, 3);
      if (a.carriage > -1) carriage(p, x + ri(a.carriage), y, false);
      break;
    }
  }
}

// ---------------------------------------------------------------- act control
inline void set_act(uint8_t act, uint32_t now_ms) {
  State &S = st();
  S.act = act < N_ACTS ? act : (uint8_t) NONE;
  S.t0 = now_ms;
  switch (S.act) {
    case CLOCK:
      S.run = 0;
      S.pending_cross = S.pending_hourly = false;
      S.chg_ms = now_ms - 10000;
      break;
    case WEATHER:
      S.w_ms = now_ms;
      S.sh = 0;
      break;
    case ENGINE:
      S.e_phase = E_READY;
      S.e_ms = now_ms;
      S.e_level = S.e_prog = S.e_lift = S.e_puff = 0;
      S.e_smooth_ms = now_ms;
      S.e_nuts = 4;
      break;
    case LASTCAR:
      S.l_phase = L_ARRIVE;
      S.l_arrived = false;
      S.l_arrive_ms = S.l_home_ms = now_ms;
      break;
    case DELIVERY:
      S.d_door = 0;
      S.d_done = false;
      S.d_call_ms = now_ms - 100000;
      break;
    case COUNT:
      S.c_n = 1;
      S.c_ms = now_ms;
      break;
    default: break;
  }
}
inline bool active() { return st().act != NONE; }

inline void set_time(int hour, int minute, int second, bool valid) {
  State &S = st();
  if (valid && S.valid && (hour != S.hh || minute != S.mm)) {
    S.ph = S.hh;
    S.pm = S.mm;
    S.pending_cross = true;
    if (minute == 0 && hour != S.hour_done) {
      S.hour_done = (int8_t) hour;
      if (S.act == CLOCK) S.pending_hourly = true;
    }
  } else if (valid && !S.valid) {
    S.ph = -1;                                        // dashes to digits: everything drops in
    S.pm = -1;
    S.pending_cross = false;
    S.hour_done = minute == 0 ? (int8_t) hour : (int8_t) -1;
    if (S.act == CLOCK) S.chg_ms = 0xFFFFFFFF;        // marks "drop the digits at the next frame"
  }
  if (valid) {
    S.hh = (int8_t) hour;
    S.mm = (int8_t) minute;
    S.ss = (int8_t) second;
  }
  S.valid = valid;
}
inline void clock_hourly(uint32_t now_ms) {
  State &S = st();
  if (S.act != CLOCK) return;
  S.run = 2;
  S.run_ms = now_ms;
  S.pending_hourly = false;
  S.pending_cross = false;
}

inline void set_weather(bool have, uint8_t kind, bool day, int temp_c) {
  State &S = st();
  S.w_have = have;
  S.w_kind = kind < 8 ? kind : 2;
  S.w_day = day;
  S.w_temp = (int16_t) (temp_c < -99 ? -99 : (temp_c > 99 ? 99 : temp_c));
}
inline void weather_shutter(bool up, uint32_t now_ms) {
  State &S = st();
  S.sh = up ? 1 : 2;
  S.sh_ms = now_ms;
  if (up) S.w_ms = now_ms + SHUTTER_MS / 2;           // the action starts as the shutter clears the pigeon
}

inline void engine_phase(uint8_t phase, uint32_t now_ms) {
  State &S = st();
  if (phase == E_LISTEN && S.e_phase != E_LISTEN) {
    S.e_nuts = 4;
    S.e_prog = 0;
  }
  if (phase == E_PLAY) S.e_prog = 0;
  S.e_after_listen = phase == E_PLAY && S.e_phase == E_LISTEN;
  S.e_phase = phase;
  S.e_ms = now_ms;
}
inline void engine_level(float level) { st().e_level = clampf(level, 0, 1); }
inline void engine_progress(float k) { st().e_prog = clampf(k, 0, 1); }
inline void engine_vehicle(uint8_t v) { st().e_vehicle = v < 3 ? v : 0; }

// the last-car x at time now (ARRIVE)
inline float lastcar_x(uint32_t now) {
  const State &S = st();
  const int32_t t = since(now, S.l_arrive_ms);
  return lerp(96, 211, seg(t, 1000, 2000, E_TRAP));
}
inline void lastcar_phase(uint8_t phase, uint32_t now_ms) {
  State &S = st();
  if (phase == L_HOME) {
    if (S.l_phase == L_HOME) return;                  // a second tap during the ending changes nothing
    // from where the car is; without a visible car, from the driveway
    S.l_x0 = (S.l_arrived && since(now_ms, S.l_arrive_ms) >= 500) ? lastcar_x(now_ms) : 211;
    S.l_home_ms = now_ms;
  } else {
    S.l_arrived = true;
    S.l_arrive_ms = now_ms;
  }
  S.l_phase = phase;
}

inline void delivery_call(uint8_t door, uint32_t now_ms) {
  State &S = st();
  S.d_door = door < 5 ? door : 0;
  S.d_done = false;
  S.d_call_ms = now_ms;
}
inline void delivery_done(uint32_t now_ms) {
  State &S = st();
  if (S.d_done) return;
  S.d_done = true;
  S.d_done_ms = now_ms;
}
inline void count_show(uint8_t n, uint32_t now_ms) {
  State &S = st();
  S.c_n = n < 1 ? 1 : (n > 5 ? 5 : n);
  S.c_ms = now_ms;
}

// ---------------------------------------------------------------- CLOCK
// digits of one screen: two glyphs, each drops in when it changed (old one falls out below)
inline void clock_digits(Pen &p, bool left, uint32_t now) {
  State &S = st();
  const int W = 28, H = 30, ST = 7, X0 = p.ox + 31, X1 = p.ox + 69;
  uint8_t g[2], o[2];
  if (!S.valid) {
    g[0] = g[1] = o[0] = o[1] = G_DASH;
  } else {
    const int v = left ? S.hh : S.mm, pv = left ? S.ph : S.pm;
    g[0] = (uint8_t) (v / 10);
    g[1] = (uint8_t) (v % 10);
    o[0] = pv < 0 ? (uint8_t) G_DASH : (uint8_t) (pv / 10);
    o[1] = pv < 0 ? (uint8_t) G_DASH : (uint8_t) (pv % 10);
  }
  const int32_t t = since(now, S.chg_ms);
  for (int i = 0; i < 2; i++) {
    const int x = i ? X1 : X0;
    if (t < 600 && g[i] != o[i]) {
      // the old digit falls out below, then the new one drops in from above with a little bounce
      if (t < 200) glyph(p, o[i], x, 1 + ri(34 * seg(t, 0, 200, E_IN)), W, H, ST);
      else glyph(p, g[i], x, 1 + ri(-34 * (1 - seg(t, 200, 400, E_BACK))), W, H, ST);
    } else {
      glyph(p, g[i], x, 1, W, H, ST);
    }
  }
  box(p, p.ox, 32, SW, 32, false);                    // the digits never spill into the road area
}

// the hourly rig: the car towing a bed on two little wheels with a pigeon under the blanket.
// cx = car centre, dir = +1 driving right. pose: 0 lying (only the beak sticks out), 1 sitting bolt upright facing
// away from the car, 2 looking at the driver, 3 pulling the blanket over its head (pull 0..1). rock: bed tilt.
STAGE_KEEP inline void rig(Pen &p, float cx, int dir, float ang, int pose, float pull, float rock) {
  const float bc = cx - dir * 50;                    // bed centre
  const float xA = bc - dir * 22, xB = bc + dir * 22; // foot end, head end (near the car)
  bar(p, cx - dir * 16, 49, xB, 49, 3);              // drawbar
  const int r0 = ri(rock);
  const int yA = 50 + r0, yB = 50 - r0;
  wheel(p, ri(bc - 13), 53, 3, ang);
  wheel(p, ri(bc + 13), 53, 3, ang);
  bar(p, xA, (float) yA, xB, (float) yB, 4);        // frame
  bar(p, xA, (float) yA, xA, (float) (yA - 10), 4); // foot board
  bar(p, xB, (float) yB, xB, (float) (yB - 15), 4); // head board
  const int ym = (yA + yB) / 2;
  const int nx = ri(xB - dir * 10);                  // the pigeon's neck x
  const int top = ym - 6;                            // blanket top
  // head above the blanket (sitting up), or only the beak (lying)
  if (pose >= 1) {
    Pose q;
    q.mirror = (pose == 1) ? (dir > 0) : (dir < 0);
    const float pop = pose == 1 ? 1.0f : 1.0f;
    const int sink = ri(10 * pull);
    const int pxs = q.mirror ? PIG_W - 1 - PIG_PX : PIG_PX;
    const int ny = top - 1 + sink - ri(2 * pop);
    disc(p, nx, ny + 2, 7, false);                   // black margin so the head reads against the bed
    box2(p, nx - 9, ny - 12, nx + 9, ny, false);
    disc(p, nx, ny + 2, 5);                          // neck and chest
    pigeon_head(p, nx - pxs, ny - PIG_PY, q);
  } else {
    // the beak poking up from under the blanket at the pillow
    tri(p, nx - 6, top + 1, nx + 6, top + 1, nx + dir * 2, top - 10, false);
    tri(p, nx - 3, top + 1, nx + 3, top + 1, nx + dir * 2, top - 7);
  }
  // blanket: black margin, the mound, a fold near the head end; pulled up over the head in pose 3
  const int bx0 = ri(xA + dir * 3), bx1 = ri(xB - dir * 4);
  const int lo = bx0 < bx1 ? bx0 : bx1, hi = bx0 < bx1 ? bx1 : bx0;
  const int lump = pose == 3 ? ri(13 * pull) : 0;
  rbox(p, lo - 2, top - 2, hi + 2, ym + 1, 4, false);
  if (lump) disc(p, nx, top + 4 - lump / 2, 7 + 2, false);
  rbox(p, lo, top, hi, ym - 1, 3);
  if (lump) disc(p, nx, top + 4 - lump / 2, 7);
}

inline void draw_clock(Pen &p, bool left, uint32_t now) {
  State &S = st();
  // start pending motions at the first frame that sees them
  if (S.chg_ms == 0xFFFFFFFF) S.chg_ms = now;
  if (S.pending_cross) {
    S.pending_cross = false;
    S.chg_ms = now;
    if (S.run == 0) {
      S.run = S.pending_hourly ? 2 : 1;
      S.run_ms = now;
    }
    S.pending_hourly = false;
  }
  if (S.pending_hourly && S.run == 0) {
    S.pending_hourly = false;
    S.run = 2;
    S.run_ms = now;
  }
  const int32_t t = since(now, S.run_ms);
  if (S.run == 1 && t >= (int32_t) CROSS_MS) { S.run = 0; S.side ^= 1; }
  if (S.run == 2 && t >= (int32_t) CLOCK_HOURLY_MS) { S.run = 0; S.side ^= 1; }

  clock_digits(p, left, now);
  road(p);
  const int from = S.side ? SPOT_R : SPOT_L, to = S.side ? SPOT_L : SPOT_R;
  const int dir = to > from ? 1 : -1;
  const int wiper = S.valid ? (S.ss & 1) : (int) ((now / 1000) & 1);
  // a parked car faces the tunnel; the flip after a crossing turns it round
  if (S.run == 0) {
    const int spot = S.side ? SPOT_R : SPOT_L;
    car(p, (float) spot, S.side ? -1.0f : 1.0f, 0, 0, wiper, 0);
  } else if (S.run == 1) {
    const float x = lerp((float) from, (float) to, seg(t, 0, 3600, E_TRAP));
    int lift = 0;
    float sx = (float) dir;
    if (t >= 3600) {
      lift = -ri(2 * bump(t, 3600, 200));                      // nose dip
      const float k = seg(t, 3700, 240, E_SMOOTH);              // flip
      sx = dir * cosf(PI_F * k);
    }
    car(p, x, sx, lift, (x - from) / 5.0f, -1, 0);
  } else {
    // hourly: into the tunnel, out with the bed, the pigeon's gag, back in, out alone, flip
    const float gap = 150, enter = (float) (dir > 0 ? 150 + 30 : 150 - 30);
    float x;
    int pose = 0;
    float pull = 0, rock = 0;
    const float park = (float) (to + dir * 34);              // where the car stops with the bed behind it
    if (t < 1500) x = lerp((float) from, gap, seg(t, 0, 1500, E_IN));
    else if (t < 2100) x = 999;                                 // hidden in the tunnel
    else if (t < 4900) x = lerp(gap - dir * 60, park, seg(t, 2100, 2800, E_OUT));
    else if (t < 9400) x = park;
    else if (t < 10800) x = lerp(park, gap - dir * 70, seg(t, 9400, 1400, E_IN));
    else if (t < 11000) x = 999;
    else x = lerp(enter, (float) to, seg(t, 11000, 700, E_OUT));
    if (t >= 4900 && t < 6300) rock = 3.5f * sinf(2 * PI_F * (t - 4900) / 700.0f) * (1 - (t - 4900) / 1600.0f);
    if (t >= 6300) pose = 1;
    if (t >= 6900) pose = 2;
    if (t >= 8000) { pose = 3; pull = seg(t, 8000, 800, E_SMOOTH); }
    const float ang = x / 5.0f;
    if (x < 900) {
      if (t >= 2100 && t < 10800) {
        rig(p, x, dir, ang, pose, pull, rock);
        car(p, x, (float) dir, ri(-1.5f * bump(t, 4900, 220)), ang, -1, 0);
      } else {
        float sx = (float) dir;
        int lift = 0;
        if (t >= 11700) {
          lift = -ri(2 * bump(t, 11700, 160));
          sx = dir * cosf(PI_F * seg(t, 11760, 240, E_SMOOTH));
        }
        car(p, x, sx, lift, ang, -1, 0);
      }
    }
  }
  lips(p);
}

// ---------------------------------------------------------------- WEATHER
static const int GUTTER = 40;                        // top of the gutter
static const int PIG_X = 40, PIG_Y = GUTTER - 36;    // the pigeon's stamp origin, standing on the gutter

inline void gutter(Pen &p) {
  if (p.ox == 0) {
    hstroke(p, 6, 135, GUTTER + 2, 5);
    for (int x = 22; x < SW; x += 34) box(p, x, GUTTER + 5, 3, 3);
  } else {
    hstroke(p, RIGHT0 - 8, RIGHT0 + 121, GUTTER + 2, 5);
    for (int x = RIGHT0 + 20; x < RIGHT0 + SW; x += 34) box(p, x, GUTTER + 5, 3, 3);
  }
}

// the temperature sign on the right screen: [-]d[d]°C, or "--°C"
inline void temp_sign(Pen &p, bool have, int t) {
  const int H = 30, DW = 20, ST = 7, MW = 18, Y = 4;
  uint8_t g[5];
  int n = 0;
  if (!have) {
    g[n++] = G_DASH;
    g[n++] = G_DASH;
  } else {
    if (t < 0) g[n++] = 200;                         // the minus sign
    const int a = t < 0 ? -t : t;
    if (a >= 10) g[n++] = (uint8_t) (a / 10);
    g[n++] = (uint8_t) (a % 10);
  }
  g[n++] = G_DEG;
  g[n++] = G_C;
  int w = 0;
  for (int i = 0; i < n; i++) w += (g[i] == 200 ? MW : (g[i] == G_DEG ? 11 : DW)) + (i ? 4 : 0);
  int x = RIGHT0 + (SW - w) / 2;
  for (int i = 0; i < n; i++) {
    if (g[i] == 200) {
      hstroke(p, x + 3, x + MW - 4, Y + H / 2, ST);
      x += MW + 4;
    } else if (g[i] == G_DEG) {
      ring(p, x + 5, Y + 6, 6, 3);
      x += 11 + 4;
    } else {
      glyph(p, g[i], x, Y, DW, H, ST);
      x += DW + 4;
    }
  }
}

inline void shutter(Pen &p, int yb) {
  if (yb <= 0) return;
  box(p, p.ox, 0, SW, yb, false);                                                      // opaque
  for (int y = yb - 7; y > -7; y -= 6) box(p, p.ox, y, SW, 4);                         // slats
  box(p, p.ox, yb - 7, SW, 7);                                                         // bottom rail
  box(p, p.ox + 56, yb - 5, 16, 3, false);                                             // the handle slot
}

// one hop: up 7 px and forward dist px over 380 ms, a crouch before and after
inline void hop(int32_t t, int32_t t0, float dist, float &x, int &y, int &crouch) {
  if (t < t0 - 80) return;
  if (t < t0) { crouch = 1; return; }
  if (t < t0 + 380) {
    const float k = (float) (t - t0) / 380;
    x += dist * ease(E_SMOOTH, k);
    y -= ri(7 * sinf(PI_F * k));
    return;
  }
  x += dist;
  if (t < t0 + 460) crouch = 1;
}

inline void draw_weather_left(Pen &p, uint32_t now) {
  State &S = st();
  const int32_t t = since(now, S.w_ms) >= 0 ? since(now, S.w_ms) % (int32_t) WEATHER_LOOP_MS : 0;
  const bool day = S.w_day;
  const uint8_t kind = S.w_have ? S.w_kind : 255;
  Pose q;
  float px = PIG_X;
  int py = PIG_Y;
  int crouch = 0;
  bool sky = kind < 8 && kind != 2 && kind != 3 && kind != 7;   // sun or moon (not: no report, full cloud, fog, storm)
  int skyx = 16, skyy = 13;
  // ---- sky behind
  if (sky) {
    if (day) sun(p, skyx, skyy, now * 0.0006f);
    else {
      moon(p, skyx, skyy);
      if ((now / 700) % 3) twinkle(p, 100, 8, 3);
      if ((now / 900) % 4) twinkle(p, 70, 18, 2);
    }
  }
  int head_ang = 0, hdx = 0, hdy = 0, lean = 0;
  bool tuck = false;
  int umbrella_x = -1;
  switch (kind) {
    case 0:
      if (day) {
        // a patch of sun slides in along the gutter; two hops into it, basking, two hops back
        float sx = 104;
        if (t < 1200) sx = lerp(118, 91, seg(t, 0, 1200, E_OUT));
        else if (t < 5000) sx = 91;
        else sx = lerp(91, 130, seg(t, 5000, 900, E_IN));
        const float pr = t < 400 ? seg(t, 0, 400, E_BACK) : (t > 5400 ? 1 - seg(t, 5400, 500, E_IN) : 1);
        oval(p, ri(sx), GUTTER - 1, 13 * pr, 3 * pr);
        if (pr > 0.4f)
          for (int k = -1; k <= 1; k++) bar(p, sx + k * 8 * pr, GUTTER - 6 - (k ? 0 : 2), sx + k * 11 * pr, GUTTER - 6 - (k ? 0 : 2) - 5 * pr, 3);
        hop(t, 1300, 13, px, py, crouch);
        hop(t, 2100, 13, px, py, crouch);
        hop(t, 6000, -13, px, py, crouch);
        hop(t, 6800, -13, px, py, crouch);
        if (t > 2700 && t < 5000) head_ang = ri(25 * seg(t, 2700, 400) * (1 - seg(t, 4600, 400)));   // face to the sun
      } else {
        // looks at the moon, then tucks its head under its wing and sleeps, breathing; wakes at 7 s
        if (t < 1200) head_ang = ri(30 * seg(t, 200, 500));
        else if (t < 1600) { head_ang = ri(lerp(30, -50, seg(t, 1200, 400, E_IN))); hdx = (int8_t) ri(-3 * seg(t, 1200, 400)); }
        else if (t < 7000) { tuck = true; crouch = 1; if ((t / 1000) & 1) py += 1; }
        else { head_ang = ri(-50 * (1 - seg(t, 7000, 500))); }
      }
      break;
    case 1: {
      // a cloud covers the sun or moon, pauses, moves on; the pigeon leans round it as it peeks out
      float cx;
      if (t < 1500) cx = lerp(80, -14, seg(t, 0, 1500, E_OUT));
      else if (t < 3400) cx = -14;
      else cx = lerp(-14, -75, seg(t, 3400, 1600, E_IN));
      cloud(p, ri(cx), 26, 54, 3);
      lean = (int8_t) ri(-6 * bump(t, 2800, 2000));
      head_ang = ri(20 * bump(t, 2800, 2000));
      break;
    }
    case 2: {
      // two broad clouds, the near one overtakes the far one; the pigeon looks up through the sky twice
      const float a = lerp(-30, 10, (float) t / WEATHER_LOOP_MS), b = lerp(-80, 70, (float) t / WEATHER_LOOP_MS);
      cloud(p, ri(a), 14, 70, 0);
      cloud(p, ri(b), 21, 62, 3);
      head_ang = ri(20 * (bump(t, 1200, 1400) + bump(t, 3800, 1400)));
      hdx = (int8_t) ri(-2 * (bump(t, 1200, 1400) + bump(t, 3800, 1400)));
      hdy = (int8_t) ri(-2 * (bump(t, 1200, 1400) + bump(t, 3800, 1400)));
      break;
    }
    case 4: {
      // one drop hangs from the gutter lip, falls, one ring; the pigeon follows it with its head
      const int dx = 104;
      int dy = GUTTER + 7;
      float r = 0;
      bool show = true;
      if (t < 1400) r = 1 + 2.5f * seg(t, 200, 1200);
      else if (t < 2000) { r = 3.5f; dy = ri(lerp(GUTTER + 7, 59, seg(t, 1400, 600, E_IN))); }
      else show = false;
      if (show && r > 0) {
        disc(p, dx, dy + 2, ri(r + 0.5f));
        tri(p, dx - ri(r), dy + 1, dx + ri(r), dy + 1, dx, dy - ri(r * 1.6f));
      }
      if (t >= 2000 && t < 3000) {
        const float k = seg(t, 2000, 1000, E_OUT);
        oval(p, dx, 59, 7 + 14 * k, 3 + 1.5f * k);
        oval(p, dx, 59, 3 + 13 * k, 1 + 1.5f * k, false);
      }
      // head follows: up at the hanging drop, down with the fall
      if (t < 1400) head_ang = ri(15 * seg(t, 0, 600));
      else if (t < 2300) head_ang = ri(lerp(15, -45, seg(t, 1400, 600, E_IN)));
      else head_ang = ri(-45 * (1 - seg(t, 3200, 700)));
      break;
    }
    case 5: {
      // umbrella opens; slanted drops; three at a time run off its rim; puddles grow under the gutter
      const float open = seg(t, 200, 500, E_BACK);
      for (int i = 0; i < 9; i++) {                         // background rain, slanted
        const int phase = (int) ((now / 2 + i * 173) % 700);
        const int x0 = (i * 37 + 11) % 128, y0 = -8 + phase * 72 / 700;
        if (x0 > PIG_X - 2 && x0 < PIG_X + 46) continue;
        bar(p, x0 - y0 / 6, y0, x0 - y0 / 6 - 2, y0 + 5, 3);
      }
      const int ux = PIG_X + 36, uy = 0;                       // umbrella: canopy from y 1 to 11 over the head
      const int rw = ri(5 + 19 * open);
      crouch = 1;
      umbrella_x = ux;                                         // the handle, just in front of the beak
      if (rw > 6) {
        oval(p, ux, uy + 10, (float) rw, 9.5f);
        box(p, ux - rw - 1, uy + 11, 2 * rw + 3, 10, false);
        for (int k = -3; k <= 3; k += 2) disc(p, ux + k * rw / 4, uy + 11, 2, false);
      } else {
        box2(p, ux - 3, uy, ux + 3, uy + 12);
      }
      // drops running off both rim ends
      if (open > 0.9f) {
        for (int i = 0; i < 3; i++) {
          const int ph = (int) ((now + i * 233) % 700);
          const int side = (i & 1) ? 1 : -1;
          const int x = ux + side * (rw - 1), y = uy + 10 + ph * 50 / 700;
          box(p, x - 1, y, 3, 5);
        }
        const float g = clampf((float) t / 5000, 0, 1);
        oval(p, ux - rw - 2, 61, 4 + 6 * g, 1.5f + g);
        oval(p, ux + rw + 2, 61, 4 + 6 * g, 1.5f + g);
      }
      break;
    }
    case 6: {
      // two fat flakes seesaw down; one lands on the head like a hat, stays, is shaken off
      auto flake = [&](int x, int y) {
        for (int k = 0; k < 3; k++) {
          const float a = (90 + 60 * k) * PI_F / 180;
          bar(p, x - 8 * cosf(a), y - 8 * sinf(a), x + 8 * cosf(a), y + 8 * sinf(a), 3);
        }
      };
      // flake A: to the head (lands at 2.2 s, worn to 3.6, shaken off)
      const int hx = PIG_X + 28, hy = PIG_Y;
      if (t < 2200) {
        const float k = (float) t / 2200;
        flake(ri(hx + 10 * sinf(k * 3 * PI_F) * (1 - k)), ri(lerp(-8, hy, k)));
      } else if (t < 3600) {
        flake(hx + ri(2 * bump(t, 2200, 200)), hy + 1);
      } else if (t < 4400) {
        const float k = seg(t, 3600, 800, E_OUT);
        flake(ri(hx + 30 * k), ri(hy - 10 * sinf(PI_F * k) + 30 * k * k));
      }
      // flake B: falls in front of the right side to the gutter and melts
      if (t > 800 && t < 4200) {
        const float k = clampf((t - 800) / 2600.0f, 0, 1);
        flake(ri(100 + 9 * sinf(k * 4 * PI_F)), ri(lerp(-8, GUTTER - 6, k)));
      }
      if (t >= 2200 && t < 3600) head_ang = 8;
      if (t >= 3600 && t < 4200) head_ang = ri(25 * sinf(PI_F * (t - 3600) / 100.0f) * (1 - (t - 3600) / 600.0f));
      if (t >= 2200 && t < 2400) crouch = 1;
      break;
    }
    case 7: {
      // low cloud, a crooked bolt grows in three strokes and retracts; the pigeon ducks, then peeks
      cloud(p, 70, 15, 58, 0);
      static const int8_t BOLT[4][2] = {{102, 15}, {91, 26}, {104, 29}, {94, 40}};
      int n = 0;
      if (t >= 600 && t < 2000) n = t < 750 ? 1 : (t < 900 ? 2 : 3);
      if (t >= 2000 && t < 2500) n = t < 2160 ? 2 : (t < 2320 ? 1 : 0);
      for (int i = 0; i < n; i++) bar(p, BOLT[i][0], BOLT[i][1], BOLT[i + 1][0], BOLT[i + 1][1], 5);
      // ducks under its wing on the first stroke, peeks out as the strokes retract, comes back up at 3.4 s
      if (t >= 650 && t < 3900) {
        crouch = 1;
        tuck = true;
        if (t >= 2050 && t < 2900) {                          // peeks: the head comes half out, looking up
          tuck = false;
          head_ang = 20;
          hdx = -3;
          hdy = 5;
        }
        if (t >= 3400) { tuck = false; head_ang = ri(-30 * (1 - seg(t, 3400, 500))); }
      }
      break;
    }
    case 255:
      // no report: the pigeon looks out over the empty gutter, one way, then the other
      q.mirror = (t / 2500) & 1;
      head_ang = ri(-15 * bump(t % 2500, 600, 1400));
      break;
    default: break;
  }
  if (kind == 3) {
    // fog: the pigeon is drawn first, three ribbons drift in front of it; feet go first, then the body
  }
  q.head = (int16_t) head_ang;
  q.hdx = (int8_t) hdx;
  q.hdy = (int8_t) hdy;
  q.lean = (int8_t) lean;
  q.legs = crouch ? 1 : 0;
  q.dy = (int8_t) (crouch ? 2 : 0);
  q.tuck = tuck;
  // a black margin so the bird reads over the sun patch and the clouds (two discs around body and head)
  if (kind == 1 || kind == 2) {
    const int bx = ri(px), mx = q.mirror ? PIG_W - 1 : 0, sg = q.mirror ? -1 : 1;
    disc(p, bx + mx + sg * 21, py + q.dy + 21, 17, false);
    disc(p, bx + mx + sg * (27 + q.hdx), py + q.dy + q.hdy + 8, 11, false);
  }
  pigeon(p, ri(px), py, q);
  if (umbrella_x >= 0) {
    bar(p, (float) umbrella_x, 13, (float) umbrella_x, (float) (PIG_Y + 26), 5, false);
    bar(p, (float) umbrella_x, 6, (float) umbrella_x, (float) (PIG_Y + 26), 3);
    bar(p, (float) umbrella_x, (float) (PIG_Y + 26), (float) (umbrella_x - 4), (float) (PIG_Y + 28), 3);   // the hook
  }
  if (kind == 3) {
    // ribbons: low (feet) at 0.4 s, middle (body) at 1.3 s, high (head) at 2.2 s; the beak pokes out at 3.4 s;
    // they drift away from 5.2 s
    static const int8_t RY[3] = {GUTTER - 4, GUTTER - 16, GUTTER - 28};
    static const int16_t RT[3] = {400, 1300, 2200};
    for (int i = 0; i < 3; i++) {
      const float in = seg(t, RT[i], 900, E_OUT), out = seg(t, 5200 + i * 250, 1200, E_IN);
      const int dir = (i & 1) ? -1 : 1;
      const int x0 = ri(-dir * 150 * (1 - in) + dir * 160 * out);
      const int y = RY[i] + ri(1.5f * sinf(now * 0.002f + i * 2));
      if (in <= 0) continue;
      // a puffy ribbon: a row of overlapping discs on a thick band, with a black margin
      const int a = x0 - 8 + i * 6, b = x0 + 112 + i * 8;
      rbox(p, a - 2, y - 8, b + 2, y + 6, 5, false);                      // one black margin box (cheap)
      rbox(p, a, y - 3, b, y + 4, 3);
      for (int x = a + 6; x < b - 4; x += 11) disc(p, x, y - 1 + ((x / 11 + i) & 1), 5);
    }
    if (t > 3400 && t < 5400) {                                  // the beak pokes through the top ribbon
      const int bx = ri(px) + 33 + ri(3 * seg(t, 3400, 250, E_BACK)), by = PIG_Y + 10;
      tri(p, bx - 3, by - 5, bx - 3, by + 6, bx + 10, by, false);
      tri(p, bx - 1, by - 2, bx - 1, by + 3, bx + 6, by);
    }
  }
}

inline void draw_weather(Pen &p, bool left, uint32_t now) {
  State &S = st();
  // The loop's start is moved along with the clock (whichever screen is drawn), so the time since it never grows
  // past a few loops: left alone as the idle picture for 25 days, a signed count of milliseconds would turn negative
  // and freeze the scene (review G2-12).
  if (since(now, S.w_ms) >= (int32_t) (4 * WEATHER_LOOP_MS)) S.w_ms += 2 * WEATHER_LOOP_MS;
  if (left) draw_weather_left(p, now);
  else {
    temp_sign(p, S.w_have, S.w_temp);
  }
  gutter(p);
  // the shutter
  int yb = 0;
  const int32_t ts = since(now, S.sh_ms);
  // a finished move is settled once (1 lifting -> 0 up; 2 lowering -> 3 down), so its start time is not needed again
  if (S.sh == 1 && ts >= (int32_t) SHUTTER_MS) st().sh = 0;
  if (S.sh == 2 && ts >= (int32_t) SHUTTER_MS) st().sh = 3;
  if (S.sh == 1) yb = ri(SH * (1 - seg(ts, 0, SHUTTER_MS, E_SMOOTH)));
  if (S.sh == 2) yb = ri(SH * seg(ts, 0, SHUTTER_MS, E_SMOOTH));
  if (S.sh == 3) yb = SH;
  shutter(p, yb);
}

// ---------------------------------------------------------------- ENGINE
static const int EAR_X = RIGHT0 + 64, EAR_Y = 21;

// the ear, listening toward the car on the left: drawn as thick strokes like a hearing pictogram, an outer rim
// over the top and down into the lobe, and an inner curl. open = its height (0 gone, 1 open, above 1 the overshoot);
// sink: moved down (it drops away below the road).
STAGE_KEEP inline void ear(Pen &p, float open, int sink) {
  const float k = clampf(open, 0, 1.25f);                       // vertical scale about the lobe
  if (k < 0.12f) return;
  const float cx = EAR_X, base = EAR_Y + 20 + sink;
  auto P = [&](float r, float deg, float ox, float oy, float &x, float &y) {
    const float a = deg * PI_F / 180;
    x = cx + ox + r * cosf(a);
    y = base + (oy - 20 - r * sinf(a)) * k;
  };
  float x0, y0, x1, y1;
  // outer rim: from the front, over the top, down the back
  P(14, 205, 0, -4, x0, y0);
  for (int d = 180; d >= -50; d -= 23) {
    P(14, (float) d, 0, -4, x1, y1);
    bar(p, x0, y0, x1, y1, 6);
    x0 = x1;
    y0 = y1;
  }
  // down into the lobe and curling forward
  bar(p, x0, y0, cx + 2, base - 4 * k, 6);
  bar(p, cx + 2, base - 4 * k, cx - 5, base - 2 * k, 6);
  if (k > 0.5f) {
    // inner curl
    P(5, 170, 0, -6, x0, y0);
    for (int d = 130; d >= -70; d -= 40) {
      P(5, (float) d, 0, -6, x1, y1);
      bar(p, x0, y0, x1, y1, 4);
      x0 = x1;
      y0 = y1;
    }
    bar(p, x0, y0, x0 - 3, y0 + 6 * k, 4);
  }
  if (sink > 0) box(p, p.ox, ROAD, SW, SH - ROAD, false);   // hidden below the road
}

// a hex wheel nut, s = scale (1 = 12 px wide)
inline void nut(Pen &p, int x, int y, float s) {
  if (s < 0.1f) return;
  const int a = ri(3 * s), b = ri(5 * s), c = ri(6 * s);
  box2(p, x - a, y - b, x + a, y + b);
  tri(p, x - a, y - b, x - a, y + b, x - c, y);
  tri(p, x + a, y - b, x + a, y + b, x + c, y);
  if (s > 0.6f) disc(p, x, y, 2, false);
}

// the star inside a turning arrow (tap the star pad): a ring 4 px thick with a gap and a big arrowhead at the
// gap's end, turning slowly; s = scale for the pop-in, a = angle of the gap (radians), pulse = extra star size
inline void invite(Pen &p, int cx, int cy, float s, float a, float pulse) {
  if (s < 0.05f) return;
  const int R = ri(17 * s);
  ring(p, cx, cy, R, 4);
  const float g0 = a, g1 = a + 0.85f;
  tri(p, cx, cy, ri(cx + 26 * s * cosf(g0)), ri(cy + 26 * s * sinf(g0)), ri(cx + 26 * s * cosf(g1)), ri(cy + 26 * s * sinf(g1)), false);
  // arrowhead at g0 pointing along the turning direction (toward the gap)
  const float hx = cx + (R - 2) * cosf(g0), hy = cy + (R - 2) * sinf(g0);
  const float nx = cosf(g0), ny = sinf(g0), tx = sinf(g0), ty = -cosf(g0);
  const float w = 7 * s, l = 8 * s;
  tri(p, ri(hx + w * nx), ri(hy + w * ny), ri(hx - w * nx), ri(hy - w * ny), ri(hx + l * -tx), ri(hy + l * -ty));
  star(p, (float) cx, (float) cy, (10.0f + pulse) * s);
}

inline void draw_engine(Pen &p, bool left, uint32_t now) {
  State &S = st();
  const int32_t t = since(now, S.e_ms);
  // smoothing of the body lift and puffs: rise at once, settle slowly; once per frame (both screens share it)
  const int32_t dt = since(now, S.e_smooth_ms);
  if (dt > 0) {
    const float lvl = S.e_level;
    const float target_lift = S.e_phase == E_PLAY ? 3 * lvl : 0;
    S.e_lift = target_lift > S.e_lift ? target_lift : S.e_lift + (target_lift - S.e_lift) * clampf(dt / 250.0f, 0, 1);
    const float target_puff = S.e_phase == E_LISTEN ? lvl : 0;
    S.e_puff = target_puff > S.e_puff ? target_puff : S.e_puff - clampf(dt / 1200.0f, 0, 1);
    if (S.e_puff < 0) S.e_puff = 0;
    S.e_smooth_ms = now;
  }
  // nuts: one pops away per second of the take used
  if (S.e_phase == E_LISTEN) {
    const int want = 4 - (int) (S.e_prog * 4 + 0.02f);
    while (S.e_nuts > want && S.e_nuts > 0) {
      S.e_nuts--;
      S.e_nut_ms[S.e_nuts] = now;
    }
  }
  road(p);
  const uint8_t ph = S.e_phase;
  // ---- the vehicle
  float x = SPOT_L, bonnet = 0;
  int lift = 0;
  uint8_t kind = 0;
  if (ph == E_READY) {
    lift = (int) ((now / 120) & 1);                           // the engine idles: a 1 px shiver
    lift = -lift;
  } else if (ph == E_LISTEN) {
    bonnet = seg(t, 0, 250, E_BACK);
  } else if (ph == E_PLAY) {
    kind = S.e_vehicle;
    x = lerp(SPOT_L, SPOT_R, ease(E_TRAP, S.e_prog));
    lift = ri(S.e_lift) + ri(2 * bump(t, 0, 240));
    if (kind == 0 && S.e_after_listen) bonnet = 1 - seg(t, 0, 200, E_IN);
    if (bonnet < 0) bonnet = 0;
  } else if (ph == E_INVITE) {
    kind = S.e_vehicle;
    x = SPOT_R;
  } else {                                                    // QUIET: two shrugs, bonnet closes
    lift = ri(3 * (bump(t, 150, 300) + bump(t, 600, 300)));
    bonnet = 1 - seg(t, 1000, 300, E_IN);
  }
  if (kind == 0) car(p, x, 1, lift, (x - SPOT_L) / 5, -1, bonnet);
  else vehicle(p, kind, x, 1, lift, (x - SPOT_L) / 5);
  // ---- puffs out of the bonnet while listening
  if (ph == E_LISTEN && bonnet > 0.5f) {
    const float lv = S.e_puff * 4;
    for (int i = 0; i < 4; i++) {
      const float f = clampf(lv - i, 0, 1);
      if (f <= 0) break;
      static const int8_t PX[4] = {16, 24, 32, 41}, PY[4] = {31, 21, 12, 4}, PR[4] = {5, 6, 6, 7};
      const int y = PY[i] - ri(1.5f * sinf(now * 0.01f + i));
      const int px = SPOT_L + PX[i] + ri(1.5f * sinf(now * 0.007f + i * 1.7f));
      puff(p, px, ri(y + 6 * (1 - f)), ri(PR[i] * (0.4f + 0.6f * f)));
    }
  }
  // ---- the ear and the nuts (right screen)
  if (!left) {
    float open = 0;
    int sink = 0;
    if (ph == E_LISTEN) open = seg(t, 0, 300, E_BACK);
    else if (ph == E_PLAY && S.e_after_listen) open = 1 - seg(t, 0, 300, E_IN);
    else if (ph == E_QUIET) { open = 1 - 0.35f * seg(t, 100, 400, E_OUT); sink = ri(3 * seg(t, 100, 400)); }
    ear(p, open, sink);
    if (ph == E_READY || ph == E_LISTEN) {
      for (int i = 0; i < 4; i++) {
        const int nx = RIGHT0 + 22 + i * 28, ny = 50;
        float s = 1;
        if (ph == E_READY) s = seg(t, 200 + i * 300, 300, E_BACK);
        else if (i >= S.e_nuts) {
          const int32_t g = since(now, S.e_nut_ms[i]);
          s = g < 80 ? 1.25f : 1.25f * (1 - seg(g, 80, 160, E_IN));
        }
        nut(p, nx, ny, 1.15f * s);
      }
    }
    if (ph == E_INVITE) {
      const float s = seg(t, 0, 400, E_BACK);
      const float pulse = 1.5f * bump((int32_t) (now % 1000), 0, 300);
      invite(p, RIGHT0 + 104, 24, s, -0.6f + t * 0.0015f, pulse);
    }
  }
  lips(p);
}

// ---------------------------------------------------------------- LASTCAR
static const int HOUSE_X0 = RIGHT0 + 80, HOUSE_X1 = RIGHT0 + 124;   // outer walls
static const int DOOR_X0 = HOUSE_X0 + 5, DOOR_X1 = HOUSE_X1 - 5;     // the opening
static const int HOUSE_PEAK = 30, HOUSE_EAVE = 39;

// the house-shaped opening; sy = vertical scale about y 40 (1 = normal), door = closed part 0..1, three = size 0..1
inline void house(Pen &p, float sy, float door, float three) {
  const int c = (HOUSE_X0 + HOUSE_X1) / 2;
  auto Y = [&](int y) { return ri(40 + (y - 40) * sy); };
  // outline 5 px: roof triangle with eaves, walls; the inside black
  tri(p, HOUSE_X0 - 4, Y(HOUSE_EAVE + 3), HOUSE_X1 + 4, Y(HOUSE_EAVE + 3), c, Y(HOUSE_PEAK - 6));
  box2(p, HOUSE_X0, Y(HOUSE_EAVE), HOUSE_X1, Y(ROAD - 1));
  tri(p, DOOR_X0 + 1, Y(HOUSE_EAVE + 4), DOOR_X1 - 1, Y(HOUSE_EAVE + 4), c, Y(HOUSE_PEAK + 3), false);
  box2(p, DOOR_X0, Y(HOUSE_EAVE + 3), DOOR_X1, Y(ROAD - 1), false);
  if (door > 0) {                                     // the door slides down: slats
    const int top = Y(HOUSE_EAVE + 3), bot = Y(ROAD - 1);
    const int y1 = top + ri((bot - top) * door);
    for (int y = y1 - 4; y >= top - 1; y -= 5) box2(p, DOOR_X0 + 1, y > top ? y : top, DOOR_X1 - 1, y + 2);
    if (door > 0.05f) box2(p, DOOR_X0 + 1, y1 - 4, DOOR_X1 - 1, y1 - 1);
  }
  if (three > 0.05f && sy > 0.9f) {
    const int h = ri(23 * three), w = ri(17 * three);
    glyph(p, 3, c - w / 2, (23 - h) / 2, w, h, three > 0.6f ? 5 : 3);
  }
}

inline void draw_lastcar(Pen &p, bool left, uint32_t now) {
  State &S = st();
  if (S.l_phase == L_ARRIVE) {
    const int32_t t = since(now, S.l_arrive_ms);
    if (!S.l_arrived) return;                         // lights only: the screens hold black
    road(p);
    const float x = lastcar_x(now);
    const float pop = seg(t, 0, 400, E_BACK);
    if (t >= 0) car(p, x, pop, -ri(2 * bump(t, 3000, 200)), (x - 96) / 5, t > 3200 ? (int) ((now / 1000) & 1) : -1, 0);
    if (!left) {
      const float rise = seg(t, 0, 800, E_BACK);
      house(p, 1, 0, rise);
      // the house rises from below the road
      if (rise < 1) box(p, HOUSE_X0 - 4, ri(ROAD - 40 * rise), HOUSE_X1 - HOUSE_X0 + 9, 64, false);
      road(p);
    }
    lips(p);
    return;
  }
  // HOME
  const int32_t t = since(now, S.l_home_ms);
  if (t >= (int32_t) LASTCAR_SLEEP_MS) return;
  if (t < 2200) {
    road(p);
    const float x = lerp(S.l_x0, (float) ((DOOR_X0 + DOOR_X1) / 2 + 4), seg(t, 0, 1000, E_SMOOTH));
    car(p, x, 1, 0, (x - S.l_x0) / 5, -1, 0);
    if (!left) {
      // the opening is dark inside: whatever of the car is inside it disappears
      box2(p, DOOR_X0, HOUSE_EAVE + 2, DOOR_X1, ROAD - 1, false);
      house(p, 1, seg(t, 1000, 1200, E_OUT), 1 - seg(t, 1500, 600, E_IN));
      road(p);
    }
    lips(p);
    return;
  }
  if (t < 2700) {                                     // the house squashes into a line
    if (!left) house(p, 1 - 0.92f * seg(t, 2200, 500, E_IN), 1, 0);
    return;
  }
  // one sleepy eye per screen: opens 2.7 to 3.3 s; lids 30 % at 3.6, half at 5.0, shut at 5.8; strokes to 7 s
  const int cx = p.ox + 64;
  if (t < 5800) {
    const float open = seg(t, 2700, 600, E_BACK);
    const int h = ri(4 + 40 * open);
    eyes::pill(p.it, 64, 32, 40, h);
    float lid = 0.3f * seg(t, 3300, 400);
    if (t >= 3700) lid = lerp(0.3f, 0.5f, seg(t, 3700, 1300));
    if (t >= 5000) lid = lerp(0.5f, 0.95f, seg(t, 5000, 800, E_IN));
    const int cover = ri(h * lid);
    if (cover > 0) box(p, cx - 24, 32 - h / 2 - 2, 48, cover + 2, false);
  } else {
    // closed: a curved stroke (the lid line), which sinks and shrinks to nothing by 7 s
    const float k = seg(t, 6300, 700, E_IN);
    const int yc = 36 + ri(8 * k), r = 22;
    const int w = ri(5 * (1 - k)) + (k < 0.8f ? 1 : 0);
    if (w > 0) {
      disc(p, cx, yc - r, r);
      disc(p, cx, yc - r - w, r + 1, false);
      box(p, cx - 30, 0, 60, yc - 9, false);
    }
  }
}

// ---------------------------------------------------------------- DELIVERY and COUNT
static const int PLACE_X = RIGHT0 + 58;              // the place's left edge during a delivery
static const int D_STOP = RIGHT0 + 26;               // where the car stops beside the place
static const uint8_t PARCEL_OF[5] = {P_SACK, P_APPLE, P_BALL, P_DUCK, P_CASE};
static const float ROOF_K = 0.45f;                    // parcel scale on the car roof

// where a parcel lands, per place (stage x, bottom y)
static const int16_t LAND_X[5] = {PLACE_X + 31, PLACE_X + 46, PLACE_X + 32, PLACE_X + 14, PLACE_X + 50};
static const int8_t LAND_Y[5] = {44, 42, 42, 35, 36};

inline void draw_delivery(Pen &p, bool left, uint32_t now) {
  State &S = st();
  const uint8_t d = S.d_door, pk = PARCEL_OF[d];
  const int32_t tc = since(now, S.d_call_ms);
  const int32_t td = S.d_done ? since(now, S.d_done_ms) : -1;
  road(p);
  PlaceAnim a;
  // ---- the place on the right
  int py = 0;
  if (td < 0) py = ri(64 * (1 - seg(tc, 200, 1000, E_BACK)));
  // per-place joke state
  bool sack_in = false;
  if (td >= 0) {
    if (d == 2 && td >= (int32_t) DELIVERY_LAND_MS) {
      const float u = (td - (int32_t) DELIVERY_LAND_MS) / 1000.0f;
      a.swing = u < 1.6f ? 0.45f * sinf(u * PI_F * 1.25f) * (1 - u / 1.6f) : 0;
    }
    if (d == 4) {
      if (td < 2000) a.carriage = lerp(80, 38, seg(td, 600, 1400, E_OUT));
      else if (td < 3400) a.carriage = 38;
      else a.carriage = lerp(38, 90, seg(td, 3400, 1300, E_IN));
      if (a.carriage > 70) a.carriage = -2;
      a.hand = td >= 3400 ? 1 : 0;
    }
  }
  place(p, d, PLACE_X, py, a);
  // ---- the car and its parcel
  float cx = SPOT_L;
  int lift = 0;
  float px = SPOT_L - 4, pb = 30, ps = ROOF_K;          // parcel position (stage x, bottom y) and scale
  bool parcel_on = true;
  if (td < 0) {
    if (tc < 1000) {                                     // big beside the number
      px = 84;
      pb = 31 - ri(40 * (1 - seg(tc, 0, 450, E_BACK)));
      ps = 1;
    } else if (tc < 1500) {                              // shrinks onto the roof in a small arc
      const float k = seg(tc, 1000, 500, E_SMOOTH);
      px = lerp(84, SPOT_L - 4, k);
      pb = lerp(31, 30, k) - 8 * sinf(PI_F * k);
      ps = lerp(1, ROOF_K, k);
    } else {
      pb = 30 - ri(2 * bump((tc - 1500) % 2500, 2000, 240));
      lift = -ri(2 * bump(tc, 1500, 200));
    }
  } else {
    cx = lerp(SPOT_L, D_STOP, seg(td, 0, 2000, E_TRAP));
    if (td >= 2000) lift = -ri(2 * bump(td, 2000, 240));
    px = cx - 4;
    pb = 30 - lift;
    if (td >= 2000 && td < 2240) px += 3 * seg(td, 2000, 240);
    if (td >= 2240) {                                   // tipped off in an arc to the place
      const float k = seg(td, 2240, DELIVERY_LAND_MS - 2240, E_LIN);
      const float sx = D_STOP - 1, tx = LAND_X[d], ty = LAND_Y[d];
      px = lerp(sx, tx, k);
      pb = lerp(30, ty, k * k) - 14 * sinf(PI_F * k) * (1 - k * 0.3f);
      if (td >= (int32_t) DELIVERY_LAND_MS) { px = tx; pb = ty; }
    }
    // after the landing, per place
    if (td >= (int32_t) DELIVERY_LAND_MS) {
      const int32_t u = td - (int32_t) DELIVERY_LAND_MS;
      switch (d) {
        case 0: parcel_on = false; sack_in = true; break;                  // into the oven
        case 1: px = lerp(LAND_X[1], PLACE_X + 39, seg(u, 0, 600, E_OUT)); pb = LAND_Y[1] - ri(2 * bump(u, 0, 200)); break;
        case 2: parcel_on = false; break;                                   // rides the swing (drawn by it)
        case 3: parcel_on = false; break;                                   // the duck is drawn below
        default:
          parcel_on = false;
          break;
      }
    }
    if (d == 0 && td >= 2600) {                          // the sack shrinks into the mouth
      ps = ROOF_K * (1 - seg(td, 2600, 100));
    }
    if (d == 4 && td >= (int32_t) DELIVERY_LAND_MS) parcel_on = false;
  }
  car(p, cx, 1, lift, (cx - SPOT_L) / 5, -1, 0);
  if (parcel_on) parcel(p, pk, px, pb, ps);
  // ---- jokes drawn over the place
  if (td >= (int32_t) DELIVERY_LAND_MS) {
    const int32_t u = td - (int32_t) DELIVERY_LAND_MS;
    if (d == 0 && sack_in) {
      // a round loaf slides out of the oven on a baker's peel (black margin: it passes over the white oven front)
      const float k = seg(u, 300, 900, E_OUT);
      const int bx = ri(PLACE_X + 31 - 24 * k);
      if (k > 0) {
        box2(p, bx - 11, 37, bx + 11, 49, false);
        box2(p, bx + 9, 45, PLACE_X + 36, 49, false);
        box2(p, bx - 9, 46, bx + 9, 48);                                   // peel blade
        box2(p, bx + 9, 46, PLACE_X + 36, 47);                             // handle back into the oven
        oval(p, bx, 43, 8, 5);                                             // the loaf
        box2(p, bx - 8, 43, bx + 8, 45);
        bar(p, bx - 4, 40, bx - 2, 43, 2, false);                          // two scores
        bar(p, bx + 1, 40, bx + 3, 43, 2, false);
      }
      for (int i = 0; i < 2; i++) {
        const int32_t pu = (u + i * 600) % 1200;
        if (u > 600) puff(p, PLACE_X + 32 + ri(pu * 0.004f), 10 - ri(pu * 0.008f), 2 + (int) (pu / 600));
      }
    }
    if (d == 2) {
      // the ball rides the swing
      const float L = 30, sx0 = PLACE_X + 25 + L * sinf(a.swing), sx1 = PLACE_X + 39 + L * sinf(a.swing);
      parcel(p, P_BALL, (sx0 + sx1) / 2, 10 + L * cosf(a.swing), ROOF_K);
    }
    if (d == 3) {
      // slips off the jetty, tips tail-up, bobs upright between two rings
      const int wx = PLACE_X + 31;
      if (u < 400) {
        const float k = seg(u, 0, 400, E_IN);
        parcel(p, P_DUCK, lerp(LAND_X[3], wx, k), lerp(35, 48, k), lerp(ROOF_K, 0.55f, k));
        box2(p, PLACE_X + 24, 47, PLACE_X + 46, 50, false);
        hstroke(p, PLACE_X + 24, PLACE_X + 46, 45, 3);
      } else if (u < 1100) {
        // tail up: the tail and two little feet above the water
        const int y = 43 - ri(2 * bump(u, 400, 700));
        disc(p, wx - 2, y - 1, 5);                                         // its round bottom
        tri(p, wx - 6, y - 3, wx + 2, y - 3, wx - 2, y - 13);                // tail
        box2(p, wx + 3, y - 9, wx + 5, y - 4);                                // feet
        box2(p, wx - 10, y - 8, wx - 8, y - 3);
        hstroke(p, PLACE_X + 20, PLACE_X + 50, 45, 3);
      } else {
        const float bob = 2 * sinf((u - 1100) * 0.012f) * (1 - seg(u, 1100, 1200));
        box2(p, wx - 13, 30, wx + 14, 44, false);
        parcel(p, P_DUCK, wx, 48 + bob, 0.55f);
        box2(p, wx - 14, 47, wx + 14, 52, false);
        hstroke(p, PLACE_X + 18, PLACE_X + 48, 45, 3);
        for (int r = 0; r < 2; r++) {
          const float k = seg(u, 1100 + r * 400, 1300, E_OUT);
          if (k > 0 && k < 1) {
            const int rx = ri(9 + 12 * k);
            bar(p, wx - rx - 3, 48, wx - rx + 2, 49, 3);
            bar(p, wx + rx - 2, 49, wx + rx + 3, 48, 3);
          }
        }
      }
    }
    if (d == 4 && a.carriage > -1) {
      carriage(p, PLACE_X + ri(a.carriage), 0, true);
    }
  }
  if (d == 4 && td >= 0 && td < (int32_t) DELIVERY_LAND_MS && a.carriage > -1) {
    // the carriage arrives in front of the bench before the suitcase flies
  }
  // ---- the big door number (left) while calling
  if (left && td < 0) {
    const float k = seg(tc, 0, 400, E_BACK);
    glyph(p, (uint8_t) (d + 1), 8, 1 - ri(34 * (1 - k)), 22, 30, 7);
  }
  lips(p);
}

inline void draw_count(Pen &p, bool left, uint32_t now) {
  State &S = st();
  const int32_t t = since(now, S.c_ms);
  const int n = S.c_n;
  if (left) {
    const float k = seg(t, 0, 450, E_BACK);
    glyph(p, (uint8_t) n, 64 - 14, 2 - ri(40 * (1 - k)), 28, 34, 7);
    const int x0 = 64 - (n - 1) * 8;
    for (int i = 0; i < n; i++) {
      float s = 1;
      if (i == n - 1) s = seg(t, 250, 300, E_BACK);
      int dy = 0;
      if (n == 5 && t > 600 && t < 2600) dy = -ri(5 * bump((t - 600) % 1000, i * 120, 300));
      disc(p, x0 + i * 16, 52 + dy, ri(5 * s));
    }
  } else {
    PlaceAnim a;
    const int py = ri(64 * (1 - seg(t, 0, 600, E_BACK)));
    place(p, (uint8_t) (n - 1), RIGHT0 + 32, py, a);
    if (n == 4) {                                     // the lake has its duck
      box2(p, RIGHT0 + 32 + 18, py + 32, RIGHT0 + 32 + 46, py + 44, false);
      parcel(p, P_DUCK, RIGHT0 + 32 + 31, py + 48, 0.55f);
      box2(p, RIGHT0 + 32 + 17, py + 47, RIGHT0 + 32 + 46, py + 52, false);
      hstroke(p, RIGHT0 + 32 + 18, RIGHT0 + 32 + 48, py + 45, 3);
    }
  }
}

// ---------------------------------------------------------------- draw
inline void draw(Display &it, bool left, uint32_t now_ms) {
  Pen p{it, left ? 0 : RIGHT0};
  switch (st().act) {
    case CLOCK: draw_clock(p, left, now_ms); break;
    case WEATHER: draw_weather(p, left, now_ms); break;
    case ENGINE: draw_engine(p, left, now_ms); break;
    case LASTCAR: draw_lastcar(p, left, now_ms); break;
    case DELIVERY: draw_delivery(p, left, now_ms); break;
    case COUNT: draw_count(p, left, now_ms); break;
    default: break;
  }
}

}  // namespace stage
