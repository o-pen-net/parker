// Light effects for the four LED strips of the garage, and the scenes that play across all of them.
//
// Every strip gets the same effect list (parker.yaml, fx_effects.yaml). Each effect is one call to fx::run().
// The effect "Play together" draws the scene chosen in the select "Lights: play together": the 22 LEDs are treated
// as one line that goes round the garage, so a light can run from one strip into the next. All scenes are computed
// from the clock, so the four strips stay in step without talking to each other.
//
// A music show (show_engine.h) drives the same scenes: it picks the scene, a theme colour, and reports beats, flashes
// and how loud the music is right now.
//
// No ESPHome headers are needed here except Color, so the file also compiles on a PC (tools/host.cpp) to look at
// every effect before it goes on the board.
#pragma once
#include <cmath>
#include <cstdint>

namespace fx {

using esphome::Color;

// ---- where the LEDs are -------------------------------------------------------------------------------------------
enum Strip { BAYS = 0, STAR, TOP_STAR, TOP_BACK, N_STRIPS };
static const int RING = 22;                  // 6 + 4 + 6 + 6
static const int MAX_LED = 6;
// All four strips are fed from the corner block, so LED 0 of each is the one nearest the corner. The line goes:
// far end of the small bays -> corner -> out along the star garage -> (up) far end of the roof's star wing -> corner
// -> along the roof's back wall to its far end, which is right above where the line started. If a running light goes
// the wrong way on one strip, flip that strip's `rev` here.
struct StripMap { int first; bool rev; int n; };
static const StripMap MAP[N_STRIPS] = {{0, true, 6}, {6, false, 4}, {10, true, 6}, {16, false, 6}};
inline int ring(int strip, int i) { const StripMap &m = MAP[strip]; return m.first + (m.rev ? m.n - 1 - i : i); }
// left (0) to right (1) as seen from the front: star wing on the left, the five bays on the right
inline float xpos(int strip, int i) {
  switch (strip) {
    case BAYS: case TOP_BACK: return 0.36f + 0.128f * i;
    case STAR: return 0.08f + 0.06f * i;
    default: return 0.01f * i;
  }
}
inline int level(int strip) { return strip >= TOP_STAR ? 1 : 0; }      // 0 ground floor, 1 roof

// ---- colour helpers -----------------------------------------------------------------------------------------------
inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline uint8_t u8(float v) { return (uint8_t) (clamp01(v) * 255.0f + 0.5f); }
inline Color rgbf(float r, float g, float b) { return Color(u8(r), u8(g), u8(b)); }
inline Color scale(Color c, float k) {
  k = clamp01(k);
  return Color((uint8_t) (c.r * k), (uint8_t) (c.g * k), (uint8_t) (c.b * k));
}
inline Color mix(Color a, Color b, float k) {
  k = clamp01(k);
  return Color((uint8_t) (a.r + (b.r - a.r) * k), (uint8_t) (a.g + (b.g - a.g) * k), (uint8_t) (a.b + (b.b - a.b) * k));
}
inline Color add(Color a, Color b) {
  const int r = a.r + b.r, g = a.g + b.g, bl = a.b + b.b;
  return Color((uint8_t) (r > 255 ? 255 : r), (uint8_t) (g > 255 ? 255 : g), (uint8_t) (bl > 255 ? 255 : bl));
}
inline Color hsv(float h, float s, float v) {      // h in turns (0 red, 1/3 green, 2/3 blue)
  h -= std::floor(h);
  const float f = h * 6.0f;
  const int k = (int) f;
  const float p = f - k, a = v * (1 - s), b = v * (1 - s * p), c = v * (1 - s * (1 - p));
  switch (k % 6) {
    case 0: return rgbf(v, c, a);
    case 1: return rgbf(b, v, a);
    case 2: return rgbf(a, v, c);
    case 3: return rgbf(a, b, v);
    case 4: return rgbf(c, a, v);
    default: return rgbf(v, a, b);
  }
}
static const float PI2 = 6.2831853f;

// the doors as printed: 1 red, 2 yellow, 3 green (two LEDs), 4 baby blue, 5 blue
static const Color DOOR[6] = {Color(255, 30, 20), Color(255, 190, 0), Color(0, 200, 50),
                              Color(0, 200, 50), Color(90, 200, 255), Color(20, 60, 255)};
static const Color STARPAL[4] = {Color(150, 40, 255), Color(255, 60, 170), Color(255, 190, 0), Color(150, 40, 255)};
static const Color TOY[7] = {Color(255, 30, 20), Color(255, 110, 0), Color(255, 190, 0), Color(0, 200, 50),
                             Color(90, 200, 255), Color(20, 60, 255), Color(150, 40, 255)};
inline Color pal(int strip, int i) { return strip == STAR ? STARPAL[i % 4] : DOOR[i % 6]; }
// one colour per strip, for scenes that light a strip as a whole
static const Color STRIP_COL[N_STRIPS] = {Color(255, 60, 20), Color(150, 40, 255), Color(255, 180, 0), Color(40, 120, 255)};

// ---- random numbers -----------------------------------------------------------------------------------------------
inline uint32_t hash(uint32_t x) {                 // the same input gives the same output on every strip
  x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
  return x;
}
inline float hashf(uint32_t x) { return (hash(x) & 0xFFFFFF) / 16777216.0f; }
inline float rnd() {                               // free-running, for flicker and sparkle
  static uint32_t s = 0x2545F491U;
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return (s & 0xFFFFFF) / 16777216.0f;
}

// ---- what a music show tells the lights ---------------------------------------------------------------------------
struct Live {
  int scene = 1;                 // scene drawn by "Play together"
  bool music = false;            // a show is running
  float level = 0.0f;            // how loud the music is now, 0 .. 1
  uint32_t beat_t[3] = {0, 0, 0};  // the last three beats (ms), newest first
  uint32_t beats = 0;            // beats so far
  uint32_t flash_t0 = 0, flash_ms = 0;
  uint32_t scene_t0 = 0;         // when the show switched to this scene (the start lights count from here)
  float install = 0.0f;          // how far an update has got, 0 .. 1 (scene S_INSTALL)
  bool blank = false;            // a show has just ended: stay dark until a scene is picked (no stray frame of the old scene)
  Color theme = Color(255, 120, 0), theme_from = Color(255, 120, 0);
  uint32_t theme_t0 = 0, theme_ms = 0;
};
inline Live &live() { static Live l; return l; }
inline void beat(uint32_t now) {
  Live &l = live();
  if (l.beats && now - l.beat_t[0] < 334) return;      // never more than 3 beats a second, also when the show player is late
  l.beat_t[2] = l.beat_t[1]; l.beat_t[1] = l.beat_t[0]; l.beat_t[0] = now; l.beats++;
}
inline void flash(uint32_t now, uint32_t ms) {
  Live &l = live();
  if (l.flash_ms && now - l.flash_t0 < 2500) return;   // nor two white flashes
  l.flash_t0 = now; l.flash_ms = ms;
}
inline Color theme_now(uint32_t now) {
  const Live &l = live();
  if (l.theme_ms == 0 || now - l.theme_t0 >= l.theme_ms) return l.theme;
  return mix(l.theme_from, l.theme, (now - l.theme_t0) / (float) l.theme_ms);
}
inline void set_theme(uint32_t now, Color c, uint32_t fade_ms) {
  Live &l = live();
  l.theme_from = theme_now(now); l.theme = c; l.theme_t0 = now; l.theme_ms = fade_ms;
}
inline float beat_env(uint32_t now) {              // 1 right on a beat, falling to 0 in about a third of a second
  const Live &l = live();
  if (l.beats == 0) return 0.0f;
  return std::exp(-(float) (now - l.beat_t[0]) / 170.0f);
}
inline void music_off() {
  Live &l = live();
  l.music = false; l.level = 0.0f; l.beats = 0; l.flash_ms = 0;
}

// ---- per-strip memory for the effects that flicker ----------------------------------------------------------------
struct Mem { float a[MAX_LED] = {0}, b[MAX_LED] = {0}; int step = -1; };
inline Mem &mem(int strip) { static Mem m[N_STRIPS]; return m[strip]; }

inline Color fire_px(Mem &m, int i, float dim) {
  if (rnd() < 0.30f) m.b[i] = 0.25f + 0.75f * rnd();
  m.a[i] += (m.b[i] - m.a[i]) * 0.25f;
  const float h = m.a[i] * dim;
  return rgbf(h, (0.10f + 0.50f * h * h) * h, 0.03f * h * h * h);
}
inline float sparkle_px(Mem &m, int i, float chance) {
  m.a[i] *= 0.82f;
  if (rnd() < chance) m.a[i] = 1.0f;
  return m.a[i];
}
inline float heart_env(float ph) {                 // lub-dub
  ph -= std::floor(ph);
  const float a = (ph - 0.08f) / 0.05f, b = (ph - 0.30f) / 0.06f;
  return clamp01(std::exp(-a * a) + 0.7f * std::exp(-b * b));
}
inline float comet(float d, float tail) {          // d = how far behind the head this LED is (LEDs)
  if (d < -1.0f) return 0.0f;
  if (d < 0.0f) return 1.0f + d;                    // the head slides in smoothly
  return d < tail ? std::exp(-d * 3.6f / tail) : 0.0f;
}
inline float wrap(float v, float m) { v = std::fmod(v, m); return v < 0 ? v + m : v; }
// Seconds for the animations. A float holds about 7 digits, so seconds counted from power-up would move in steps of
// 1/16 s after ten days and the animations would stutter. The clock used here starts again every hour (one small
// jump in an animation per hour) and stays fine to a quarter of a millisecond.
inline float seconds(uint32_t now, float speed) { return (now % 3600000U) / 1000.0f * speed; }
// The speed setting goes up to 400 %. Effects that switch whole areas on and off or to a new colour take their time
// from here instead: the same clock, with the speed held so the changes stay at or under 3 a second (a limit for
// photosensitive viewers). `rate` = changes per second at 100 %.
inline float seconds_calm(uint32_t now, float speed, float rate) {
  const float cap = 3.0f / rate;
  return seconds(now, speed < cap ? speed : cap);
}

// ---- scored shows: lights that land on a note ------------------------------------------------------------------
// Shows should land on the music like a dancing fountain: a free-running light is bright between the notes. So in a
// scored show nothing runs by itself. Every light is a "move" with its own time stamp: a strike that appears ON a
// note and rings out, a pool or a fill that travels so that it ARRIVES on a note, a steady background, a blackout.
// Positions are in LEDs along one strip: 0 = the LED nearest the corner block ("inner"), n - 1 = the far end ("outer").
enum MoveKind : uint8_t { M_BG = 0, M_STRIKE, M_FILL, M_POOL, M_OUT, M_BLACK };
struct Obj {
  uint8_t kind = 0; bool on = false;
  float from = 0, to = 0, width = 1, level = 1, hold = 0;
  Color col;
  uint32_t t0 = 0, dur = 0, decay = 0, out_t0 = 0, out_ms = 0;
};
static const int OBJS = 5;                     // moves alive at once on one strip; the oldest gives way
struct Score {
  Obj obj[N_STRIPS][OBJS];
  Color bg[N_STRIPS], bg_from[N_STRIPS];
  float bg_level[N_STRIPS] = {0, 0, 0, 0}, bg_level_from[N_STRIPS] = {0, 0, 0, 0};
  uint32_t bg_t0[N_STRIPS] = {0, 0, 0, 0}, bg_ms[N_STRIPS] = {0, 0, 0, 0};
};
inline Score &score() { static Score s; return s; }
inline void score_clear() { score() = Score(); }
inline void score_bg(uint32_t now, int strip, Color c, float level, uint32_t fade_ms) {
  Score &s = score();
  for (int k = 0; k < N_STRIPS; k++) {
    if (strip != 255 && strip != k) continue;
    float f = s.bg_ms[k] && now - s.bg_t0[k] < s.bg_ms[k] ? (now - s.bg_t0[k]) / (float) s.bg_ms[k] : 1.0f;
    s.bg_from[k] = mix(s.bg_from[k], s.bg[k], f);
    s.bg_level_from[k] = s.bg_level_from[k] + (s.bg_level[k] - s.bg_level_from[k]) * f;
    s.bg[k] = c; s.bg_level[k] = level; s.bg_t0[k] = now; s.bg_ms[k] = fade_ms;
  }
}
inline void score_out(uint32_t now, int strip, uint32_t fade_ms) {       // let go of everything that is lit on a strip
  Score &s = score();
  for (int k = 0; k < N_STRIPS; k++) {
    if (strip != 255 && strip != k) continue;
    for (Obj &o : s.obj[k]) if (o.on && !o.out_ms) { o.out_t0 = now; o.out_ms = fade_ms ? fade_ms : 1; }
  }
}
inline void score_add(uint32_t now, int strip, const Obj &in) {
  if (strip < 0 || strip >= N_STRIPS) return;
  Score &s = score();
  Obj *slot = nullptr;
  for (Obj &o : s.obj[strip]) if (!o.on) { slot = &o; break; }
  if (!slot) { slot = &s.obj[strip][0]; for (Obj &o : s.obj[strip]) if (o.t0 < slot->t0) slot = &o; }
  *slot = in; slot->on = true; slot->t0 = now; slot->out_ms = 0;   // `now` = the move's scheduled time, not when it was noticed
}
inline float smooth(float k) { k = clamp01(k); return k * k * (3.0f - 2.0f * k); }
// how bright object o makes LED i right now (0 .. 1); marks the object finished when it has faded out
inline float score_obj(Obj &o, int i, uint32_t now) {
  const uint32_t age = now - o.t0;
  float pos = o.to, gain = 1.0f;
  if (o.kind == M_POOL || o.kind == M_FILL) pos = o.dur && age < o.dur ? o.from + (o.to - o.from) * smooth(age / (float) o.dur) : o.to;
  const uint32_t after = o.kind == M_STRIKE ? age : (age > o.dur ? age - o.dur : 0);   // time since it landed
  if (o.decay && after > 0) gain = o.hold + (1.0f - o.hold) * std::exp(-(float) after * 3.0f / (float) o.decay);
  if (o.out_ms) {
    const float k = (now - o.out_t0) / (float) o.out_ms;
    if (k >= 1.0f) { o.on = false; return 0.0f; }
    gain *= 1.0f - k;
  }
  if (gain < 0.004f && o.hold <= 0.0f && after > o.decay) { o.on = false; return 0.0f; }
  float v;
  if (o.kind == M_FILL) {                         // everything between where it started and its head
    const float lo = o.from < pos ? o.from : pos, hi = o.from < pos ? pos : o.from;
    v = clamp01(i - lo + 1.0f) * clamp01(hi - i + 1.0f);
    if (age < o.dur && std::fabs(pos - o.from) < 0.05f) v = 0.0f;
  } else {
    v = clamp01(1.0f - (std::fabs(i - pos) - (o.width - 1.0f) * 0.5f));
  }
  return v * gain * o.level;
}
template <typename L> void score_draw(L &it, int strip, uint32_t now) {
  Score &s = score();
  const Live &lv = live();
  const int n = it.size() < MAX_LED ? it.size() : MAX_LED;
  const float swell = 0.80f + 0.20f * lv.level;                     // the music's loudness breathes inside the gestures
  const float f = s.bg_ms[strip] && now - s.bg_t0[strip] < s.bg_ms[strip] ? (now - s.bg_t0[strip]) / (float) s.bg_ms[strip] : 1.0f;
  const Color bg = scale(mix(s.bg_from[strip], s.bg[strip], f), s.bg_level_from[strip] + (s.bg_level[strip] - s.bg_level_from[strip]) * f);
  for (int i = 0; i < n; i++) {
    Color c = bg;
    for (Obj &o : s.obj[strip]) {
      if (!o.on) continue;
      const float v = score_obj(o, i, now);
      if (v > 0.0f) c = mix(c, o.col, clamp01(v * swell));
    }
    if (lv.flash_ms && now - lv.flash_t0 < lv.flash_ms) c = mix(Color(128, 128, 128), c, (now - lv.flash_t0) / (float) lv.flash_ms);
    it[i] = c;
  }
}

// ---- the scenes: all 22 LEDs as one line -------------------------------------------------------------------------
// The order matches the select "Lights: play together" (index 0 = "Off"). Scenes from SOLID on are only used by shows.
enum Scene { S_OFF = 0, S_ROUND, S_RIVER, S_PINGPONG, S_FILL, S_ONE_BY_ONE, S_UPDOWN, S_POLICE, S_FIREWORKS,
             S_HEARTBEAT, S_OCEAN, S_FIRE, S_SUNRISE, S_DISCO, S_SPARKLE, S_RACE, S_METER, S_SHUFFLE,
             S_SOLID, S_THEME_ROUND, S_THEME_SPARKLE, S_THEME_WAVE, S_BLACK,
             S_INSTALL, S_INSTALL_OK, S_INSTALL_FAIL,                  // an update is being installed (parker.yaml, ota)
             S_SCORE,                                                  // a scored show: lights placed note by note (below)
             S_GAME, N_SCENES };                                       // a game paints every LED itself (games.h)
static const int SHUFFLE_FIRST = S_ROUND, SHUFFLE_N = S_RACE - S_ROUND + 1, SHUFFLE_MS = 12000;

static const Color SUN[5] = {Color(4, 6, 40), Color(140, 10, 5), Color(255, 90, 0), Color(255, 190, 60), Color(255, 230, 170)};
inline Color sun_ramp(float s) {
  s = clamp01(s) * 4.0f;
  const int k = s >= 4.0f ? 3 : (int) s;
  return mix(SUN[k], SUN[k + 1], s - k);
}

// What a game wants on every LED, by strip and by the LED's own number on that strip (games.h paints it 50 times a second).
struct GameFrame { Color px[N_STRIPS][MAX_LED]; };
inline GameFrame &game() { static GameFrame g; return g; }

template <typename L> void scene(L &it, int strip, int sc, uint32_t now, float speed) {
  if (sc == S_SCORE) { score_draw(it, strip, now); return; }
  if (sc == S_GAME) {
    const int gn = it.size() < MAX_LED ? it.size() : MAX_LED;
    for (int i = 0; i < gn; i++) it[i] = game().px[strip][i];
    return;
  }
  Live &lv = live();
  if (lv.blank && !lv.music && (sc < S_INSTALL || sc == S_SCORE)) sc = S_BLACK;   // not the update pictures
  const int n = it.size() < MAX_LED ? it.size() : MAX_LED;
  if (lv.music) speed = 1.0f;                      // a show is timed to its music: the speed setting does not apply
  const float t = seconds(now, speed);
  const float be = lv.music ? beat_env(now) : 0.0f;
  const Color theme = theme_now(now);
  Mem &m = mem(strip);
  if (sc == S_SHUFFLE) sc = SHUFFLE_FIRST + (int) ((now / SHUFFLE_MS) % SHUFFLE_N);
  bool pulse = lv.music;                           // scenes that react to the music themselves switch this off
  for (int i = 0; i < n; i++) {
    const int g = ring(strip, i);
    const float x = xpos(strip, i);
    const int lev = level(strip);
    Color c(0, 0, 0);
    switch (sc) {
      case S_ROUND: {                              // two comets chase each other round the garage
        const float v = t * 13.0f, pos = wrap(v, RING);
        const int lap = (int) (v / RING);
        const Color c1 = TOY[lap % 7], c2 = TOY[(lap + 3) % 7];
        c = add(scale(c1, comet(wrap(pos - g, RING), 7.0f)), scale(c2, comet(wrap(pos + RING / 2 - g, RING), 7.0f)));
        break;
      }
      case S_RIVER:
        c = hsv(g / (float) RING - t * 0.18f, 1.0f, 1.0f);
        break;
      case S_PINGPONG: {                           // one ball, end to end, a new colour at every bounce
        const float u = t * 16.0f / (RING - 1);
        const int bounce = (int) u;
        const float f = u - bounce, p = (bounce % 2 ? 1.0f - f : f) * (RING - 1);
        const Color col = TOY[bounce % 7];
        c = add(scale(col, 1.0f - std::fabs(g - p) / 1.7f), scale(col, 0.03f));
        break;
      }
      case S_FILL: {                               // the line fills up with one colour, then the next one
        const float period = RING / 14.0f + 0.5f;
        const int k = (int) (t / period);
        const float lit = std::fmod(t, period) * 14.0f;
        c = mix(TOY[(k + 6) % 7], TOY[k % 7], lit - g);
        break;
      }
      case S_ONE_BY_ONE: {                         // each strip takes its turn
        const float u = seconds_calm(now, speed, 1.6f) * 1.6f;
        const int k = (int) u % N_STRIPS;
        const float f = u - std::floor(u);
        const Color col = strip == BAYS || strip == STAR ? pal(strip, i) : STRIP_COL[strip];
        float v = 0.05f;
        if (strip == k) v = 1.0f;
        else if (strip == (k + N_STRIPS - 1) % N_STRIPS) v = 0.05f + 0.95f * clamp01(1.0f - f * 2.5f);
        c = scale(col, v);
        break;
      }
      case S_UPDOWN: {                             // ground floor and roof take turns, the colours drift
        const float s = 0.5f + 0.5f * std::sin(t * 2.2f), v = lev ? 1.0f - s : s;
        c = scale(hsv(t * 0.03f + (lev ? 0.5f : 0.0f), 1.0f, 1.0f), 0.05f + 0.95f * v * v);
        break;
      }
      case S_POLICE: {                             // red on the left, blue on the right, in turn
        const float s = std::sin(seconds_calm(now, speed, 2.5f) * 1.25f * PI2);
        c = x < 0.55f ? scale(Color(255, 10, 5), std::sqrt(clamp01(s))) : scale(Color(10, 40, 255), std::sqrt(clamp01(-s)));
        break;
      }
      case S_FIREWORKS: {                          // bursts that spread from a random spot; on the beat in a show
        pulse = false;
        for (int j = 0; j < 3; j++) {
          float age; uint32_t id;
          if (lv.music) {
            if (lv.beats <= (uint32_t) j) break;
            age = (now - lv.beat_t[j]) / 1000.0f; id = lv.beats - j;
          } else {
            const float tf = seconds_calm(now, speed, 1.34f);   // at most 3 bursts a second
            const int k = (int) (tf / 0.75f) - j;
            if (k < 0) break;
            age = tf - k * 0.75f; id = (uint32_t) k;
          }
          const float centre = (float) (hash(id * 2654435761U) % RING);
          float d = std::fabs(g - centre);
          if (d > RING / 2) d = RING - d;
          const float sig = 0.7f + age * 7.0f;
          const float v = std::exp(-d * d / (2 * sig * sig)) * std::exp(-age * 2.2f);
          c = add(c, scale(age < 0.07f ? Color(255, 255, 255) : hsv(hashf(id * 7 + 1), 1.0f, 1.0f), v));
        }
        break;
      }
      case S_HEARTBEAT: {                          // the whole garage beats, from the middle outwards
        const float e = heart_env(seconds_calm(now, speed, 2.5f) * 0.85f - std::fabs(x - 0.5f) * 0.22f);
        c = scale(mix(Color(255, 15, 25), Color(255, 80, 140), e), 0.06f + 0.94f * e);
        break;
      }
      case S_OCEAN: {                              // waves roll from left to right, lighter on the roof
        const float w = 0.5f + 0.5f * std::sin(t * 1.4f - x * 9.0f + lev * 1.2f);
        const float w2 = 0.5f + 0.5f * std::sin(t * 0.6f + g * 0.8f);
        c = mix(Color(0, 25, 160), Color(0, 190, 170), w);
        if (lev && w > 0.85f) c = mix(c, Color(200, 255, 255), (w - 0.85f) * 5.0f);
        c = scale(c, 0.30f + 0.70f * w2);
        break;
      }
      case S_FIRE:                                 // flames downstairs, embers on the roof
        c = fire_px(m, i, lev ? 0.45f : 1.0f);
        break;
      case S_SUNRISE: {                            // night, the sun comes up from the ground floor, day, and back
        const float sun = 0.5f - 0.5f * std::cos(t / 24.0f * PI2);
        c = sun_ramp(lev ? sun * 1.4f - 0.25f : sun * 1.4f);
        break;
      }
      case S_DISCO: {                              // every strip its own colour, a new one on each step (or beat)
        pulse = false;
        const float u = seconds_calm(now, speed, 2.2f) * 2.2f;
        const uint32_t step = lv.music ? lv.beats : (uint32_t) u;
        const float hue = hashf(step * 4 + strip);
        const float v = lv.music ? 0.45f + 0.55f * be : 1.0f - 0.5f * (u - std::floor(u));
        c = scale(hsv(hue + ((i + step) % 2 ? 0.5f : 0.0f), 1.0f, 1.0f), v);
        break;
      }
      case S_SPARKLE:                              // a deep violet sky with white sparks
        c = mix(hsv(0.72f + 0.08f * std::sin(t * 0.3f + lev), 0.9f, 0.18f), Color(255, 255, 255),
                sparkle_px(m, i, 0.011f * speed));
        break;
      case S_RACE: {                               // start lights: strips go red one by one, lights out, green run
        const float ph = std::fmod(lv.music ? (now - lv.scene_t0) / 1000.0f : seconds_calm(now, speed, 2.86f), 7.65f);
        if (ph < 4.1f) c = ph >= strip * 0.8f ? Color(255, 10, 5) : Color(0, 0, 0);
        else if (ph < 4.45f) c = Color(0, 0, 0);
        else c = scale(Color(10, 255, 40), 0.22f + 0.78f * comet(wrap((ph - 4.45f) * 40.0f - g, RING), 9.0f));
        break;
      }
      case S_METER: {                              // every strip is a level meter, from the corner outwards
        pulse = false;
        const float lvl = lv.music ? lv.level : 0.5f + 0.45f * std::sin(t * 2.1f) * std::sin(t * 0.37f);
        const float frac = (i + 0.5f) / n;
        c = scale(hsv(0.33f - 0.33f * frac, 1.0f, 1.0f), clamp01((lvl - i / (float) n) * n) * (0.65f + 0.35f * be));
        break;
      }
      case S_SOLID:                                // show: the theme colour, beating with the music
        pulse = false;
        c = scale(theme, lv.music ? 0.50f + 0.50f * be : 1.0f);
        break;
      case S_THEME_ROUND: {                        // show: a comet in the theme colour over a dim floor of it
        const float pos = wrap(t * 16.0f, RING);
        c = add(scale(theme, 0.10f), scale(mix(theme, Color(255, 255, 255), 0.35f),
                comet(wrap(pos - g, RING), 8.0f) + comet(wrap(pos + RING / 2 - g, RING), 8.0f)));
        break;
      }
      case S_THEME_SPARKLE:                        // show: the theme colour, quiet, with white sparks
        pulse = false;
        c = mix(scale(theme, 0.30f + 0.15f * be), Color(255, 255, 255), sparkle_px(m, i, 0.004f + 0.022f * lv.level));
        break;
      case S_THEME_WAVE: {                         // show: the theme colour rolling from left to right
        const float w = 0.5f + 0.5f * std::sin(t * 2.4f - x * 8.0f - lev * 0.8f);
        c = scale(theme, 0.12f + 0.88f * w * w);
        break;
      }
      case S_INSTALL:                              // every strip is a progress bar, filling from its first LED
        pulse = false;
        c = scale(Color(30, 110, 255), 0.04f + 0.96f * clamp01(lv.install * n - i));
        break;
      case S_INSTALL_OK: pulse = false; c = Color(20, 220, 60); break;     // it is in: green until the restart
      case S_INSTALL_FAIL: pulse = false; c = Color(255, 20, 10); break;   // it failed: red
      default:                                     // S_OFF, S_BLACK
        pulse = false;
        break;
    }
    if (pulse) c = scale(c, 0.62f + 0.38f * be);
    if (lv.flash_ms && now - lv.flash_t0 < lv.flash_ms)        // white is held to 50 %: all LEDs at once on full
      c = mix(Color(128, 128, 128), c, (now - lv.flash_t0) / (float) lv.flash_ms);   // white would load the supply
    it[i] = c;
  }
}

// ---- the effects: one strip on its own ---------------------------------------------------------------------------
// The names are in fx_effects.yaml. Twinkle, Fireworks, Scanner, Colour wipe, Candle and the two Rainbows are
// ESPHome's own effects; the rest are drawn here.
enum Effect { E_DOOR_COLOURS = 0, E_RUNNING, E_BREATHE, E_PARTY, E_TRAFFIC, E_COMET, E_POLICE, E_OCEAN, E_FIRE,
              E_SPARKLE, E_HEARTBEAT, E_COLOUR_FADE, E_THEATRE, E_BOUNCE, E_AURORA, E_RACE, E_TOGETHER, N_EFFECTS };

// cur = the colour picked for this strip; speed = "Setup: light effects speed (%)" / 100
template <typename L> void run(L &it, int strip, int effect, Color cur, bool init, uint32_t now, float speed) {
  if (effect == E_TOGETHER) { scene(it, strip, live().scene, now, speed); return; }
  const int n = it.size() < MAX_LED ? it.size() : MAX_LED;
  const float t = seconds(now, speed);
  Mem &m = mem(strip);
  if (init) m.step = -1;
  if (effect == E_PARTY) {                         // every LED a new random colour, a few times a second
    const int step = (int) (seconds_calm(now, speed, 2.5f) * 2.5f);
    if (step != m.step) { m.step = step; for (int i = 0; i < n; i++) m.b[i] = rnd(); }
  }
  for (int i = 0; i < n; i++) {
    Color c(0, 0, 0);
    switch (effect) {
      case E_DOOR_COLOURS: c = pal(strip, i); break;
      case E_RUNNING: {                            // one LED bright, running along; the others glow
        const int k = ((int) (seconds_calm(now, speed, 1.0f) * 3.0f)) % n;
        c = i == k ? pal(strip, i) : scale(pal(strip, i), 1.0f / 14.0f);
        break;
      }
      case E_BREATHE:
        c = scale(pal(strip, i), 0.12f + 0.88f * (0.5f + 0.5f * std::sin(t * 2.0f)));
        break;
      case E_PARTY: c = hsv(m.b[i], 1.0f, 1.0f); break;
      case E_TRAFFIC: {                            // red, amber, green
        const float ph = std::fmod(t, 6.0f);
        c = ph < 2.5f ? Color(255, 20, 10) : (ph < 3.5f ? Color(255, 170, 0) : Color(20, 230, 40));
        break;
      }
      case E_COMET:                                // a shooting star in the strip's colour
        c = scale(cur, comet(wrap(t * 7.0f, n + 6) - i, 5.0f));
        break;
      case E_POLICE: {
        const float s = std::sin(seconds_calm(now, speed, 2.5f) * 1.25f * PI2);
        c = i < n / 2 ? scale(Color(255, 10, 5), std::sqrt(clamp01(s))) : scale(Color(10, 40, 255), std::sqrt(clamp01(-s)));
        break;
      }
      case E_OCEAN: {
        const float w = 0.5f + 0.5f * std::sin(t * 1.3f + i * 0.9f), w2 = 0.5f + 0.5f * std::sin(t * 0.7f - i * 1.7f + 1.3f);
        c = mix(Color(0, 25, 160), Color(0, 190, 170), w);
        if (w * w2 > 0.8f) c = mix(c, Color(200, 255, 255), (w * w2 - 0.8f) * 4.0f);
        c = scale(c, 0.35f + 0.65f * w2);
        break;
      }
      case E_FIRE: c = fire_px(m, i, 1.0f); break;
      case E_SPARKLE:                              // the strip's colour, dim, with white sparks
        c = mix(scale(cur, 0.14f), Color(255, 255, 255), sparkle_px(m, i, 0.011f * speed));
        break;
      case E_HEARTBEAT: c = scale(cur, 0.06f + 0.94f * heart_env(seconds_calm(now, speed, 2.5f) * 0.85f)); break;
      case E_COLOUR_FADE: c = hsv(t * 0.07f, 1.0f, 1.0f); break;
      case E_THEATRE:                              // every third LED, marching along
        c = (i + (int) (seconds_calm(now, speed, 4.0f) * 4.0f)) % 3 == 0 ? cur : scale(cur, 0.04f);
        break;
      case E_BOUNCE: {                             // a ball thrown up from LED 0, falling back
        const float ph = t * 0.9f - std::floor(t * 0.9f), p = 4.0f * ph * (1.0f - ph) * (n - 1);
        c = scale(cur, 0.03f + 0.97f * clamp01(1.0f - std::fabs(i - p)));
        break;
      }
      case E_AURORA: {                             // slow greens, teals and violets
        const float h = 0.45f + 0.20f * std::sin(t * 0.31f + i * 0.55f) + 0.10f * std::sin(t * 0.17f - i * 0.9f);
        const float v = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(t * 0.6f + i * 1.2f + std::sin(t * 0.23f)));
        c = hsv(h, 0.85f, v);
        break;
      }
      case E_RACE: {                               // start lights: red one by one, hold, green, off
        const float fill = n * 0.7f, ph = std::fmod(seconds_calm(now, speed, 1.43f), fill + 3.7f);
        if (ph < fill) c = i <= (int) (ph / 0.7f) ? Color(255, 10, 5) : Color(0, 0, 0);
        else if (ph < fill + 0.8f) c = Color(255, 10, 5);
        else if (ph < fill + 3.0f) c = Color(10, 255, 40);
        break;
      }
      default: break;
    }
    it[i] = c;
  }
}

}  // namespace fx
