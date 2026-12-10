// The games and little performances: a clock, a weather display, Borrow my engine, Last car home and five door
// deliveries.
//
// This file is the director: it knows which game is on, what stage of it, what the 22 lights show (it paints them
// itself, LED by LED, into fx::game(), drawn by the scene fx::S_GAME), what the two screens are told (stage.h draws),
// and what it wants from the rest of the garage (open the doors, say a line, play the recorded engine). It never
// touches a motor, a light or the player itself. What it wants said or played goes into Out, which parker.yaml
// carries out and clears. A door or gate move it wants stays HERE (pend_doors, pend_gate) until the moment that
// motor is free and parker.yaml presses the normal switch: so a game that is stopped, replaced or over takes its
// unfinished wishes with it in the same instant, and nothing of it can move a door later (review 2026-12-05, rounds
// 1 and 2). All of this is testable on a PC (tests/test_games.cpp).
//
// Needs, included before it: lights_fx.h, engine_rec.h, stage.h and zoo.h (on the PC: stand-ins for the last two).
//
// Rules every game keeps:
// - A game never closes the doors on its own clock. Only "Last car home" closes anything, and only on a tap.
// - While a game borrows a touch pad, the screens show an invitation; a 3 s hold keeps its normal meaning.
// - Nothing makes a sound unless a person has just asked for it; waiting and giving up are silent.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace games {

using esphome::Color;

enum Game : uint8_t { NONE = 0, CLOCK, WEATHER, ENGINE, LASTCAR, DELIVERY, COUNT, ANIMALS, N_GAMES };
static const char *const GAME_NAME[N_GAMES] = {"none", "clock", "weather", "engine", "last car home", "delivery", "count", "animals"};

// the spoken lines, in this order (sounds-src/voice/make_voice.py)
enum Clip : uint8_t { C_D1 = 0, C_D2, C_D3, C_D4, C_D5, C_N1, C_N2, C_N3, C_N4, C_N5,
                      C_W0, C_W1, C_W2, C_W3, C_W4, C_W5, C_W6, C_W7, C_SLEEP,
                      C_A0,                             // the names of the 36 things follow: C_A0 + thing (see THING_GROUP below)
                      C_F0 = C_A0 + 12,
                      N_CLIPS = C_A0 + 36 };

enum EnginePh : uint8_t { EP_READY = 0, EP_LISTEN, EP_WORK, EP_PLAY, EP_INVITE, EP_QUIET };
enum LastPh : uint8_t { LP_OPEN = 0, LP_WARN, LP_WAIT, LP_HOME, LP_FADE };
enum DelivPh : uint8_t { DP_CALL = 0, DP_DONE };
enum WeatherPh : uint8_t { WP_UP = 0, WP_HOLD, WP_DOWN };
enum AnimalPh : uint8_t { AP_TURN = 0, AP_CLUE, AP_EXIT };

static const uint32_t WEATHER_HOLD_MS = 6000;
static const uint32_t INVITE_MS = 45000;          // after a playback the star pad replays it for this long
static const uint32_t WAIT_MAX_MS = 600000;       // ten minutes without a tap: a waiting game fades out, nothing moves
static const uint32_t COUNT_IDLE_MS = 120000;
static const float BRIGHT = 0.8f;                 // strip brightness while a game has the lights
static const uint32_t ANIMAL_HOLD_MS = 45000;     // an animal (or a clue) stays this long if nobody does anything
// The 24 things, in their fixed order (the control page uses the same): the twelve animals, then the twelve fruits.
// Keys for the page; the colour all the lights take is the colour of the TOY (a duck is yellow like a toy duck, a
// rabbit white); an accent, where there is one, sits on every third
// LED (cow: dark patches; watermelon: its red inside), -1 = none.
// Since the second helping there are 36: things 24 to 29 are six
// more animals, 30 to 35 six more fruits. A thing's group and its place inside the group come from the tables below.
static const int N_THINGS = 36, GROUP_MAX = 18;   // group 0 = animals, 1 = fruits; up to eighteen each
static const char *const ANIMAL_KEY[N_THINGS] = {"cow", "chicken", "pig", "dinosaur", "dog", "cat", "duck", "horse", "sheep", "rabbit", "goat", "frog",
                                                 "apple", "banana", "orange", "strawberry", "grapes", "pear", "watermelon", "lemon", "cherry", "pineapple", "blueberry", "kiwi",
                                                 "lion", "elephant", "monkey", "bee", "owl", "fish", "peach", "plum", "raspberry", "mango", "coconut", "avocado"};
static const uint8_t THING_GROUP[N_THINGS] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1};
// the order inside a group (for "next" and the guessing bag): the first twelve, then the new six
static const uint8_t GROUP_LIST[2][GROUP_MAX] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 24, 25, 26, 27, 28, 29},
                                                 {12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 30, 31, 32, 33, 34, 35}};
// an animal's own sound: its number in the yaml's list of sound files, -1 = none (fruits)
static const int8_t THING_SFX[N_THINGS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                                           12, 13, 14, 15, 16, 17, -1, -1, -1, -1, -1, -1};
static const uint8_t THING_RGB[N_THINGS][3] = {
    {255, 255, 255}, {255, 90, 10}, {255, 70, 130}, {0, 200, 50}, {200, 80, 10}, {255, 130, 0},
    {255, 200, 0}, {160, 50, 5}, {255, 235, 200}, {255, 255, 255}, {210, 170, 110}, {110, 255, 0},
    {255, 0, 0}, {255, 200, 0}, {255, 110, 0}, {255, 0, 40}, {150, 0, 255}, {170, 230, 20},
    {0, 200, 40}, {255, 255, 30}, {220, 0, 20}, {255, 170, 0}, {30, 60, 255}, {120, 210, 20},
    {255, 160, 0}, {110, 140, 190}, {180, 80, 15}, {255, 200, 0}, {150, 90, 40}, {30, 90, 255},
    {255, 130, 80}, {110, 0, 190}, {255, 0, 90}, {255, 150, 0}, {150, 85, 35}, {80, 170, 30}};
static const int16_t THING_ACCENT[N_THINGS][3] = {
    {0, 0, 0}, {255, 255, 255}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1},
    {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1},
    {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {0, 220, 0}, {-1, -1, -1}, {-1, -1, -1},
    {255, 0, 50}, {-1, -1, -1}, {0, 160, 0}, {0, 200, 0}, {-1, -1, -1}, {140, 70, 10},
    {150, 60, 0}, {-1, -1, -1}, {-1, -1, -1}, {0, 0, 0}, {255, 255, 255}, {255, 120, 0},
    {-1, -1, -1}, {-1, -1, -1}, {0, 200, 0}, {0, 190, 0}, {255, 255, 255}, {130, 65, 10}};
static const float THING_LEVEL = 0.7f;            // how bright a thing's colour is (of the strip's game brightness)
static const int THING_SUM_MAX = 360;             // r + g + b of one LED is held to this, so white on all 22 LEDs stays near 0.35 A

struct In {                       // told by parker.yaml on every tick
  bool doors_open = false, gate_open = false, doors_moving = false, gate_moving = false;
  int32_t audio_pos_ms = -1;      // how far into the playing sound the speaker is (the music's own clock); -1 = nothing flowing
  bool weather_have = false; uint8_t weather_kind = 0; bool weather_day = true;
  bool games_sound = true, weather_speak = false, sleep_tight = false;
};
struct Out {                      // asked of parker.yaml; it carries each wish out once and clears it
  int8_t say = -1;                // a Clip
  int8_t engine_play = -1;        // play the take as this vehicle (engine::Variant)
  int8_t sfx = -1;                // an animal's own sound (0 .. 11)
  bool tok = false;               // the two wooden notes
  bool stop_sound = false;
};
struct St {
  uint8_t game = NONE, phase = 0;
  uint32_t g0 = 0, t0 = 0;        // when the game and its present phase began
  uint8_t door = 0, n = 0, vehicle = 0;
  bool said = false, landed = false, arrived = false, fallback = false, gate_was_open = false;
  bool lights = false;            // the game has the strips named in lights_mask
  uint8_t lights_mask = 0x0F;     // which strips (bit 0 bays, 1 star bay, 2 roof star wing, 3 roof back): Animals takes the roof only
  // Animals
  uint8_t animal = 0, animal_next = 0;
  bool guess = false, next_is_clue = false, sound_was_on = true;
  bool exit_hidden = false;       // the thing that is leaving was still a clue: its colour must not show (review T1-7)
  uint32_t bag[2] = {0, 0};       // guess play: the things of each group already shown in this round (one bit per place in the group)
  uint32_t rng = 0x9E3779B9u;
  bool lights_off_after = false;  // when it ends: leave them off (bedtime) instead of giving them back as they were
  int8_t pend_doors = -1, pend_gate = -1;   // a move this game wants (1 open, 0 close), waiting for that motor to be free
  uint32_t pend_ms = 0;           // when it was asked: if that motor is started by anyone after this, the request is dropped
  bool stage_owned = false;       // this game has put its own picture on the screens
  bool release_stage = false;     // a game has just ended: the screens go back to the idle picture in the same pass
  uint32_t serial = 0;            // counts every start and end of a game: "is this still the game that had the pad?"
  uint32_t ended_ms = 0;          // when the last game ended (the spoken motor phrases rest a moment longer)
  uint32_t play_ms = 0;           // when the engine was last asked to play
  Out out;
};
inline St &st() { static St s; return s; }
inline In &in_now() { static In i; return i; }       // the newest In, for the buttons and touch pads between two ticks
inline bool active() { return st().game != NONE; }
inline bool lights() { return st().lights; }
inline const char *name() { return GAME_NAME[st().game]; }
inline void take_stage(uint8_t act, uint32_t now) { st().stage_owned = true; stage::set_act(act, now); }

// ---- painting the lights -----------------------------------------------------------------------------------------
// Bay strip: LED 0 = door 1 ... the green door 3 has two LEDs (2 and 3), then 4 = door 4, 5 = door 5.
static const int8_t BAY_LED[5][2] = {{0, -1}, {1, -1}, {2, 3}, {4, -1}, {5, -1}};
inline void dark() {
  for (int s = 0; s < fx::N_STRIPS; s++) for (int i = 0; i < fx::MAX_LED; i++) fx::game().px[s][i] = Color(0, 0, 0);
}
inline void bay(int door, Color c) {
  for (int k = 0; k < 2; k++) if (BAY_LED[door][k] >= 0) fx::game().px[fx::BAYS][BAY_LED[door][k]] = c;
}
inline Color door_col(int door) { return fx::DOOR[BAY_LED[door][0]]; }
// The roof as one path of 12 from the far end of the star wing (0) through the corner to the far end of the back wall (11).
inline Color &roof(int p) { return p < 6 ? fx::game().px[fx::TOP_STAR][5 - p] : fx::game().px[fx::TOP_BACK][p - 6]; }
inline float ease(float k) { return fx::smooth(k); }
inline float span(uint32_t t, uint32_t a, uint32_t b) { return t <= a ? 0.0f : (t >= b ? 1.0f : (t - a) / (float) (b - a)); }

// The weather on the lights: the roof is the sky, the bays the ground. t = ms since the show began, k = 0..1 fade.
inline void paint_weather(uint8_t kind, bool day, uint32_t t, float k) {
  dark();
  const float s = t / 1000.0f;
  const Color honey(255, 170, 40), indigo(40, 25, 150), slate(70, 95, 140), pearl(150, 150, 165);
  const Color sky = day ? fx::scale(honey, 0.75f) : fx::scale(indigo, 0.5f);
  switch (kind) {
    case 0:                                              // clear: honey roof over a warm pool; night: indigo, one dim blue pool
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(sky, k);
      for (int d = 0; d < 5; d++) {
        const float w = 1.0f - fabsf(d - 2.0f) * 0.3f;
        bay(d, day ? fx::scale(Color(255, 140, 30), 0.6f * w * k) : (d == 2 ? fx::scale(Color(30, 60, 255), 0.25f * k) : Color(0, 0, 0)));
      }
      break;
    case 1: {                                            // partly cloudy: one dim patch travels along the roof
      const float c = fx::wrap(s * 2.2f, 16.0f) - 2.0f;
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(sky, k * (1.0f - 0.85f * expf(-(p - c) * (p - c) / 3.0f)));
      for (int d = 0; d < 5; d++) bay(d, fx::scale(day ? Color(255, 140, 30) : Color(30, 60, 255), (day ? 0.45f : 0.15f) * k));
      break;
    }
    case 2:                                              // cloudy: steady slate roof, muted green ground
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(slate, 0.6f * k);
      for (int d = 0; d < 5; d++) bay(d, fx::scale(Color(20, 110, 45), 0.35f * k));
      break;
    case 3: {                                            // fog: a low pearl glow everywhere, thinning from one end
      const float thin = span(t, 3500, 6500) * 14.0f;
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(pearl, 0.32f * k * fx::clamp01((p + 2 - thin) / 3.0f + (thin <= 0 ? 1.0f : 0.0f)));
      for (int d = 0; d < 5; d++) bay(d, fx::scale(pearl, 0.26f * k));
      break;
    }
    case 4: {                                            // drizzle: one roof light eases up, the bay below answers
      const uint32_t cyc = t / 1700, in = t % 1700;
      const int d = (int) (fx::hash(cyc * 31 + 5) % 5);
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(Color(0, 90, 90), 0.12f * k);
      const float up = in < 700 ? ease(in / 700.0f) : 1.0f - span(in, 700, 1100);
      fx::game().px[fx::TOP_BACK][BAY_LED[d][0]] = fx::scale(Color(0, 200, 190), (0.12f + 0.6f * up) * k);
      bay(d, fx::scale(Color(0, 200, 190), 0.55f * k * (in < 700 ? 0.0f : 1.0f - span(in, 800, 1500))));
      break;
    }
    case 5: {                                            // rain: soft blue sweeps along the roof, two blue pools swell below
      for (int p = 0; p < 12; p++) roof(p) = fx::scale(Color(30, 90, 255), k * (0.18f + 0.45f * (0.5f + 0.5f * sinf(p * 0.9f - s * 3.2f))));
      const float sw = 0.5f + 0.5f * sinf(s * 1.6f);
      bay(1, fx::scale(Color(20, 70, 255), k * (0.2f + 0.5f * sw)));
      bay(3, fx::scale(Color(20, 70, 255), k * (0.2f + 0.5f * (1.0f - sw))));
      break;
    }
    case 6: {                                            // snow: cool white drifts along the roof, the ground slowly turns pale
      for (int p = 0; p < 12; p++) {
        const float f = fx::wrap(p * 0.37f + s * 0.45f + fx::hashf(p * 7 + 1), 1.0f);
        roof(p) = fx::scale(Color(200, 220, 255), k * (0.06f + 0.55f * (f < 0.25f ? sinf(f * 4.0f * 3.14159f) : 0.0f)));
      }
      for (int d = 0; d < 5; d++) bay(d, fx::scale(Color(170, 200, 255), k * 0.45f * span(t, 500, 6000)));
      break;
    }
    default: {                                           // thunderstorm: one lavender swell through a dim violet roof, dark ground
      const float c = fx::wrap(s * 3.0f, 18.0f) - 3.0f;
      for (int p = 0; p < 12; p++) roof(p) = fx::mix(fx::scale(Color(60, 15, 130), 0.3f * k), fx::scale(Color(190, 150, 255), 0.75f * k), expf(-(p - c) * (p - c) / 2.5f));
      break;
    }
  }
}

// ---- starting, ending -------------------------------------------------------------------------------------------
inline void phase(uint8_t p, uint32_t now) { st().phase = p; st().t0 = now; st().said = false; st().landed = false; }
inline void finish(uint32_t now) {                       // the game is over: its wishes go with it, screens and lights go back
  St &s = st();
  if (s.game == ENGINE) engine::cancel();
  if (s.game == ANIMALS) zoo::off();
  s.game = NONE; s.lights = false; s.lights_mask = 0x0F;
  s.pend_doors = -1; s.pend_gate = -1;
  s.stage_owned = false; s.release_stage = true;        // parker.yaml puts the idle picture back in this same pass
  s.serial++; s.ended_ms = now;
}
// A person stopped it (the Stop button, a show or a song starting, Good night, a 3 s hold, an update, the door
// test): at once, nothing moves, and nothing the game had asked for happens afterwards. The game's sound is NOT
// stopped from here (a stop sent a moment later would cut off the song that is just starting): whoever calls this and
// wants silence stops the player itself, at once. lights_off = leave the strips dark (Good night).
inline void stop(uint32_t now, bool lights_off = false) {
  st().out = Out();
  if (!active()) return;
  st().lights_off_after = lights_off;
  finish(now);
}
inline void begin(uint8_t game, uint32_t now) {
  const bool replaced = active();
  if (replaced) { st().lights_off_after = false; finish(now); }
  St &s = st();
  s.game = game; s.g0 = now; s.lights = false; s.lights_off_after = false; s.arrived = false; s.fallback = false;
  s.gate_was_open = false;
  s.lights_mask = 0x0F;
  s.serial++;
  s.out = Out();
  s.out.stop_sound = replaced;                          // the game before may still be talking or playing the engine
  phase(0, now);
}

inline void clock_show(uint32_t now) {
  begin(CLOCK, now);
  take_stage(stage::CLOCK, now);
  stage::clock_hourly(now);
}
inline void weather_show(uint32_t now) {
  begin(WEATHER, now);
  st().lights = true;
  take_stage(stage::WEATHER, now);
  stage::weather_shutter(true, now);
}

// ---- Borrow my engine -------------------------------------------------------------------------------------------
inline void engine_begin_play(uint32_t now, uint8_t vehicle) {
  St &s = st();
  s.vehicle = vehicle < engine::N_VARIANTS ? vehicle : 0;
  s.lights = true;
  s.play_ms = now;
  phase(EP_PLAY, now);
  s.fallback = false;
  s.out.engine_play = (int8_t) s.vehicle;
  stage::engine_vehicle(s.vehicle);
  stage::engine_progress(0.0f);
  stage::engine_phase(stage::E_PLAY, now);
}
inline bool engine_record(uint32_t now) {
  begin(ENGINE, now);
  if (!engine::arm(now)) { st().game = NONE; return false; }
  st().out.stop_sound = true;                           // the speaker stays quiet for the whole take
  st().vehicle = 0;
  take_stage(stage::ENGINE, now);
  stage::engine_vehicle(0);
  stage::engine_phase(stage::E_READY, now);
  return true;
}
inline bool engine_play(uint32_t now, uint8_t vehicle) {  // from the page: the take as this vehicle
  if (!engine::rec().have) return false;
  const uint8_t st_e = engine::rec().state;
  if (st_e == engine::READY || st_e == engine::LISTEN || st_e == engine::WORKING) return false;   // a take is being made
  if (st().game == ENGINE && st().phase == EP_PLAY && now - st().play_ms < 400) return false;     // one at a time (G1-12)
  if (st().game != ENGINE) { begin(ENGINE, now); take_stage(stage::ENGINE, now); }
  engine_begin_play(now, vehicle);
  return true;
}
inline bool engine_again(uint32_t now) { return engine_play(now, st().vehicle); }

// ---- Last car home ----------------------------------------------------------------------------------------------
inline void lastcar_start(uint32_t now, const In &in) {
  begin(LASTCAR, now);
  if (!in.doors_open) { st().pend_doors = 1; st().pend_ms = now; phase(LP_OPEN, now); }     // open once, let the move finish, then the warning
  else if (in.doors_moving) phase(LP_OPEN, now);                        // they are on their way open: wait for them (G1-6)
  else { phase(LP_WARN, now); st().lights = true; }
}
inline bool lastcar_home(uint32_t now, const In &in) {
  St &s = st();
  if (s.game != LASTCAR || s.phase == LP_HOME || s.phase == LP_FADE || s.phase == LP_OPEN) return false;
  if (in.doors_moving) return false;                    // not while the doors are in the middle of a move
  if (!s.arrived) { take_stage(stage::LASTCAR, now); s.arrived = true; }       // tapped during the warning
  phase(LP_HOME, now);
  s.lights = true;
  s.gate_was_open = in.gate_open;
  // Both wishes are made now, in the moment of the tap, from what stands open now; the motor rules space them
  // (the gate starts at least 0.4 s after the doors). Nothing is decided again later (G1-7, second round).
  s.pend_ms = now;
  if (in.doors_open) s.pend_doors = 0;                  // one soft close, through the normal door rules
  if (in.gate_open) s.pend_gate = 0;
  stage::lastcar_phase(stage::L_HOME, now);
  return true;
}

// ---- Five door deliveries and the count ---------------------------------------------------------------------------
inline void delivery_call(uint32_t now, uint8_t door, const In &in) {
  begin(DELIVERY, now);
  St &s = st();
  s.door = door > 4 ? 4 : door;
  s.lights = true;
  if (!in.doors_open) { s.pend_doors = 1; s.pend_ms = now; }      // the bays are behind the doors: a delivery needs them open
  phase(DP_CALL, now);
  take_stage(stage::DELIVERY, now);
  stage::delivery_call(s.door, now);
}
inline bool delivery_done(uint32_t now) {
  St &s = st();
  if (s.game != DELIVERY || s.phase != DP_CALL) return false;
  phase(DP_DONE, now);
  stage::delivery_done(now);
  return true;
}
inline void count_next(uint32_t now, const In &in) {
  St &s = st();
  if (s.game != COUNT) {
    begin(COUNT, now);
    s.n = 0; s.lights = true;
    if (!in.doors_open) { s.pend_doors = 1; s.pend_ms = now; }
    take_stage(stage::COUNT, now);
  }
  if (s.n >= 5) { finish(now); return; }
  s.n++;
  phase(0, now);
  stage::count_show(s.n, now);
  if (in.games_sound) s.out.say = (int8_t) (C_N1 + s.n - 1);
}

// ---- Animals -----------------------------------------------------------------------------------------------------
// One turn: the entrance (0.8 s), the animal's one move, its sound at 0.96 s, its name at 2.64 s, then the finished
// picture stays, with all the lights in the thing's colour (all four strips are taken). Nothing moves, ever.
// Fruits (things 12 to 23) play the same turn without a sound of their own.
inline void animal_enter(uint32_t now, uint8_t a, bool clue) {
  St &s = st();
  s.animal = a % N_THINGS;
  if (clue) { phase(AP_CLUE, now); zoo::clue(s.animal, now); zoo::pads(true, true); }
  else { phase(AP_TURN, now); zoo::show(s.animal, now); zoo::pads(true, false); }
}
inline void animal_request(uint32_t now, uint8_t a, bool clue) {       // a new animal: the one on show leaves first
  St &s = st();
  if (s.game != ANIMALS) {
    begin(ANIMALS, now);
    s.lights_mask = 0x0F; s.lights = true; s.sound_was_on = true;      // all four strips (since 2026-12-06)
    animal_enter(now, a, clue);
    return;
  }
  s.out.stop_sound = true;                              // a fresh request cuts the sound of the one before
  s.animal_next = a % N_THINGS; s.next_is_clue = clue;
  if (s.phase != AP_EXIT) { s.exit_hidden = s.phase == AP_CLUE; phase(AP_EXIT, now); zoo::leave(now); }
}
inline bool thing_known(uint8_t a) { return a < N_THINGS && a < zoo::N; }      // the screens must have its picture (zoo::N)
inline int group_count(uint8_t group) {                 // how many of the group this build can show
  int n = 0;
  for (int k = 0; k < GROUP_MAX; k++) if (thing_known(GROUP_LIST[group & 1][k])) n++;
  return n;
}
inline int group_place(uint8_t a) {                     // a thing's place in its group's list
  const uint8_t g = THING_GROUP[a % N_THINGS];
  for (int k = 0; k < GROUP_MAX; k++) if (GROUP_LIST[g][k] == a) return k;
  return 0;
}
inline uint8_t animal_draw(uint32_t now, uint8_t group) {   // guess play: one of the group not yet shown in this round
  St &s = st();
  group &= 1;
  const int n = group_count(group);
  if (n <= 0) return GROUP_LIST[group][0];
  const uint32_t all = n >= 32 ? 0xFFFFFFFFu : ((1u << n) - 1u);
  if ((s.bag[group] & all) == all) s.bag[group] = 0;
  s.rng ^= now; s.rng ^= s.rng << 13; s.rng ^= s.rng >> 17; s.rng ^= s.rng << 5;
  int k = (int) (s.rng % (uint32_t) n);
  while (s.bag[group] & (1u << k)) k = (k + 1) % n;
  s.bag[group] |= 1u << k;
  return GROUP_LIST[group][k];
}
inline void animals_call(uint32_t now, uint8_t a) { if (!thing_known(a)) return; st().guess = false; animal_request(now, a, false); }
inline void things_guess(uint32_t now, uint8_t group) {
  if (group_count(group) <= 0) return;
  const uint8_t a = animal_draw(now, group); st().guess = true; animal_request(now, a, true);
}
inline void animals_guess(uint32_t now) { things_guess(now, 0); }
inline void fruits_guess(uint32_t now) { things_guess(now, 1); }
inline void animals_again(uint32_t now) {               // the turn again; during a clue: the reveal
  St &s = st();
  if (s.game != ANIMALS || s.phase == AP_EXIT) return;
  if (s.phase == AP_CLUE) { phase(AP_TURN, now); zoo::reveal(now); zoo::pads(true, false); return; }
  s.out.stop_sound = true;
  phase(AP_TURN, now); zoo::show(s.animal, now);
}
inline void animals_next(uint32_t now) {                // the next one of the same group (after the last one the first again)
  St &s = st();
  if (s.game != ANIMALS) { animals_call(now, 0); return; }
  const uint8_t cur = s.phase == AP_EXIT ? s.animal_next : s.animal, group = THING_GROUP[cur % N_THINGS];
  if (s.guess) { const uint8_t a = animal_draw(now, group); animal_request(now, a, true); return; }
  const int n = group_count(group);
  if (n <= 0) return;
  animal_request(now, GROUP_LIST[group][(group_place(cur) + 1) % n], false);
}
// Every LED of all four strips in the thing's colour, the accent on every third one; k = 0..1 (the fades).
inline Color thing_col(int r, int g, int b) {
  const int sum = r + g + b;
  if (sum > THING_SUM_MAX) { r = r * THING_SUM_MAX / sum; g = g * THING_SUM_MAX / sum; b = b * THING_SUM_MAX / sum; }
  return Color((uint8_t) r, (uint8_t) g, (uint8_t) b);
}
inline void paint_thing(uint8_t a, float k) {
  const Color main = thing_col(THING_RGB[a][0], THING_RGB[a][1], THING_RGB[a][2]);
  const bool has = THING_ACCENT[a][0] >= 0;
  const Color acc = has ? thing_col(THING_ACCENT[a][0], THING_ACCENT[a][1], THING_ACCENT[a][2]) : main;
  for (int st_ = 0; st_ < fx::N_STRIPS; st_++)
    for (int i = 0; i < fx::MAX_LED; i++) fx::game().px[st_][i] = fx::scale((has && i % 3 == 2) ? acc : main, THING_LEVEL * k);
}

// ---- the touch pads: true = the game took the tap (the pad's normal job is skipped) ---------------------------------
// (A touch that began before the game did is not passed in here: parker.yaml drops it.)
inline bool pad_doors(uint32_t now, const In &in) {
  St &s = st();
  switch (s.game) {
    case LASTCAR:
      if (s.phase == LP_WARN || s.phase == LP_WAIT) lastcar_home(now, in);
      return true;                                      // also during the opening and the ending: a second tap does nothing
    case DELIVERY:
      if (s.phase == DP_CALL) delivery_done(now);
      return true;
    case COUNT:
      if (now - s.t0 >= 350) count_next(now, in);       // not twice from one touch
      return true;
    case ANIMALS:                                       // the triangle: the next animal
      if (now - s.t0 >= 350) animals_next(now);
      return true;
    default: return false;
  }
}
inline bool pad_star(uint32_t now) {
  St &s = st();
  if (s.game == ANIMALS) { if (now - s.t0 >= 350) animals_again(now); return true; }     // the star: again, or reveal
  if (s.game != ENGINE) return false;
  if (s.phase == EP_INVITE) engine_again(now);
  return true;                                          // during a take or a playback the gate stays where it is
}

// ---- every 20 ms ----------------------------------------------------------------------------------------------------
inline void tick(uint32_t now, const In &in) {
  engine::tick(now, in.audio_pos_ms >= 0);
  St &s = st();
  if (s.game == NONE) return;
  const uint32_t t = now - s.t0;
  switch (s.game) {
    case CLOCK:
      if (t >= stage::CLOCK_HOURLY_MS + 1500) finish(now);
      break;

    case WEATHER: {
      const uint32_t whole = 2 * stage::SHUTTER_MS + WEATHER_HOLD_MS, tg = now - s.g0;
      if (s.phase == WP_UP && t >= stage::SHUTTER_MS) phase(WP_HOLD, now);
      else if (s.phase == WP_HOLD) {
        if (!s.said && t >= 600) { s.said = true; if (in.weather_speak && in.weather_have) s.out.say = (int8_t) (C_W0 + (in.weather_kind & 7)); }
        if (t >= WEATHER_HOLD_MS) { phase(WP_DOWN, now); stage::weather_shutter(false, now); }
      } else if (s.phase == WP_DOWN && t >= stage::SHUTTER_MS + 200) { finish(now); break; }
      const float k = ease(span(tg, 200, 1100)) * (1.0f - ease(span(tg, whole - 900, whole)));
      if (in.weather_have) paint_weather(in.weather_kind, in.weather_day, tg, k); else dark();
      break;
    }

    case ENGINE: {
      const engine::Rec &r = engine::rec();
      dark();
      switch (s.phase) {
        case EP_READY:
          if (r.state == engine::LISTEN) { phase(EP_LISTEN, now); s.lights = true; stage::engine_phase(stage::E_LISTEN, now); }
          else if (r.state != engine::READY) finish(now);
          break;
        case EP_LISTEN: {
          stage::engine_level(r.level);
          stage::engine_progress(span(t, 0, engine::MAX_MS));
          const float lv = r.level * 6.0f;              // the bays as a loudness bar, warm white
          for (int i = 0; i < 6; i++) fx::game().px[fx::BAYS][i] = fx::scale(Color(255, 200, 120), 0.05f + 0.6f * fx::clamp01(lv - i));
          if (r.state != engine::LISTEN) phase(EP_WORK, now);
          break;
        }
        case EP_WORK:
          if (r.state == engine::SAVED) engine_begin_play(now, 0);
          else if (r.state == engine::TOO_QUIET) { phase(EP_QUIET, now); stage::engine_phase(stage::E_QUIET, now); }
          else if (t > 3000) finish(now);
          break;
        case EP_PLAY: {
          const uint32_t len = engine::length_ms(s.vehicle);
          int32_t pos = in.audio_pos_ms;
          if (pos < 0 && !s.said && t > 2000) s.fallback = true;   // the speaker's clock never started: run on the wall clock
          if (s.fallback) pos = (int32_t) t - 600;
          if (pos < 0) pos = 0;
          if (in.audio_pos_ms >= 0) s.said = true;      // the sound has been heard to start
          const float k = len ? fx::clamp01(pos / (float) len) : 1.0f;
          const float lv = engine::env_at(s.vehicle, (uint32_t) pos);
          stage::engine_progress(k);
          stage::engine_level(lv);
          static const Color VC[3] = {Color(255, 200, 90), Color(255, 110, 20), Color(60, 220, 255)};
          const float head = ease(k) * 11.0f;           // a pair of lights travels along the roof with the vehicle
          for (int p = 0; p < 12; p++) {
            const float d = fabsf(p - head);
            if (d < 1.5f) roof(p) = fx::scale(VC[s.vehicle % 3], (0.22f + 0.78f * lv) * (d < 0.75f ? 1.0f : 0.45f));
          }
          const bool over = (s.said && in.audio_pos_ms < 0) || (uint32_t) pos >= len + 150 || t > len + 3500;
          if (over) { phase(EP_INVITE, now); stage::engine_progress(1.0f); stage::engine_level(0.0f); stage::engine_phase(stage::E_INVITE, now); }
          break;
        }
        case EP_INVITE: {                                // the star bay breathes softly: "the star pad plays it again"
          const float b = 0.16f + 0.12f * sinf(t / 1000.0f * 2.2f);
          for (int i = 0; i < 4; i++) fx::game().px[fx::STAR][i] = fx::scale(Color(150, 40, 255), b);
          if (t >= INVITE_MS) finish(now);
          break;
        }
        default:                                         // EP_QUIET: nothing was heard
          if (t >= 1800) finish(now);
          break;
      }
      break;
    }

    case LASTCAR: {
      const Color amber(255, 150, 30);
      dark();
      if (s.phase == LP_OPEN) {
        if (in.doors_open && !in.doors_moving && t >= 600) { phase(LP_WARN, now); s.lights = true; }
        else if (t >= 25000) finish(now);               // the doors never got there: give up, ask nothing more
        break;
      }
      if (s.phase == LP_WARN) {
        const float up = ease(span(t, 0, 1000));
        static const uint8_t ROOF_STEP[12] = {0, 0, 1, 1, 2, 2, 2, 2, 1, 1, 0, 0};        // outer pairs first
        for (int p = 0; p < 12; p++) roof(p) = fx::scale(amber, 0.5f * up * (1.0f - ease(span(t, 1000 + 1000 * ROOF_STEP[p], 2000 + 1000 * ROOF_STEP[p]))));
        static const uint8_t BAY_STEP[5] = {0, 1, 9, 1, 0};                                // red and blue, then yellow and light blue
        for (int d = 0; d < 5; d++) {
          const float out = d == 2 ? 0.0f : ease(span(t, 1000 + 1000 * BAY_STEP[d], 2000 + 1000 * BAY_STEP[d]));
          bay(d, fx::scale(door_col(d), (d == 2 ? 0.45f + 0.15f * span(t, 3000, 4000) : 0.45f) * up * (1.0f - out)));
        }
        if (!s.arrived && t >= 4000) { s.arrived = true; take_stage(stage::LASTCAR, now); stage::lastcar_phase(stage::L_ARRIVE, now); }
        if (t >= 4000 + stage::LASTCAR_ARRIVE_MS) phase(LP_WAIT, now);
        break;
      }
      if (s.phase == LP_WAIT) {                          // the porch light waits; so does the garage
        bay(2, fx::scale(door_col(2), 0.6f + 0.05f * sinf(t / 1000.0f * 1.3f)));
        if (t >= WAIT_MAX_MS) phase(LP_FADE, now);
        break;
      }
      if (s.phase == LP_FADE) {                          // nobody came: fade out, nothing moves
        bay(2, fx::scale(door_col(2), 0.6f * (1.0f - span(t, 0, 2000))));
        if (t >= 2200) { s.lights_off_after = true; finish(now); }      // it ends dark, as it faded
        break;
      }
      // LP_HOME: the doors have been asked to close; the gate follows a second later; lights ebb; eyes fall asleep
      if (s.gate_was_open)                               // the star bay's purple ebbs as its gate glides shut
        for (int i = 0; i < 4; i++) fx::game().px[fx::STAR][i] = fx::scale(Color(150, 40, 255), 0.4f * ease(span(t, 0, 800)) * (1.0f - ease(span(t, 1000, 5000))));
      {
        const float g = 0.6f - 0.5f * ease(span(t, 0, 5000));
        const float last = 1.0f - ease(span(t, 6000, 7000));
        fx::game().px[fx::BAYS][2] = fx::scale(door_col(2), g * last);
        fx::game().px[fx::BAYS][3] = fx::scale(door_col(2), g * (1.0f - span(t, 4200, 5200)));     // down to one last glow
      }
      if (!s.said && t >= 5600) { s.said = true; if (in.sleep_tight) s.out.say = C_SLEEP; }
      // over when the eyes are asleep AND both closings have been handed to their motors (a close that had to wait
      // for a motor is not dropped with the game); after half a minute it gives up on them
      if (t >= stage::LASTCAR_SLEEP_MS + 1200 && ((s.pend_doors < 0 && s.pend_gate < 0) || t >= 30000)) { s.lights_off_after = true; finish(now); }
      break;
    }

    case DELIVERY: {
      dark();
      const Color c = door_col(s.door);
      if (s.phase == DP_CALL) {
        if (!s.said && t >= 450) { s.said = true; if (in.games_sound) s.out.say = (int8_t) (C_D1 + s.door); }
        bay(s.door, fx::scale(c, ease(span(t, 0, 600)) * (0.55f + 0.25f * sinf(t / 1000.0f * 2.4f))));
        fx::game().px[fx::TOP_BACK][BAY_LED[s.door][0]] = fx::scale(c, 0.16f * ease(span(t, 300, 1200)));       // a small sign above the door
        if (t >= WAIT_MAX_MS) finish(now);
      } else {
        float b = 0.55f;
        if (t >= stage::DELIVERY_LAND_MS) {
          if (!s.landed) { s.landed = true; if (in.games_sound) s.out.tok = true; }
          b = 0.55f + 0.45f * (1.0f - ease(span(t, stage::DELIVERY_LAND_MS + 150, stage::DELIVERY_LAND_MS + 1100)));   // one gentle swell
        }
        bay(s.door, fx::scale(c, b * (1.0f - ease(span(t, stage::DELIVERY_DONE_MS + 1400, stage::DELIVERY_DONE_MS + 2000)))));
        if (t >= stage::DELIVERY_DONE_MS + 2000) finish(now);
      }
      break;
    }

    case ANIMALS: {
      dark();
      if (s.sound_was_on && !in.games_sound) s.out.stop_sound = true;        // switched off in mid-turn: silence at once
      s.sound_was_on = in.games_sound;
      if (s.phase == AP_EXIT) {
        if (s.exit_hidden) {                             // a clue leaves as it stood: the neutral warm white fades out
          const Color hid = fx::scale(Color(255, 190, 120), 0.22f * (1.0f - ease(span(t, 0, zoo::EXIT_MS))));
          for (int st_ = 0; st_ < fx::N_STRIPS; st_++) for (int i = 0; i < fx::MAX_LED; i++) fx::game().px[st_][i] = hid;
        } else paint_thing(s.animal, 1.0f - ease(span(t, 0, zoo::EXIT_MS)));
        if (t >= zoo::EXIT_MS) animal_enter(now, s.animal_next, s.next_is_clue);
      } else if (s.phase == AP_CLUE) {                   // a neutral warm white while it hides
        const Color hid = fx::scale(Color(255, 190, 120), 0.22f * ease(span(t, 0, 800)));
        for (int st_ = 0; st_ < fx::N_STRIPS; st_++) for (int i = 0; i < fx::MAX_LED; i++) fx::game().px[st_][i] = hid;
        if (t >= ANIMAL_HOLD_MS) finish(now);
      } else {
        paint_thing(s.animal, ease(span(t, 0, zoo::ENTER_MS)));
        // an animal's own sound; a fruit has none (only its name)
        if (!s.said && t >= zoo::EFFORT_MS) { s.said = true; if (in.games_sound && THING_SFX[s.animal] >= 0) s.out.sfx = THING_SFX[s.animal]; }
        if (!s.landed && t >= zoo::NAME_MS) { s.landed = true; if (in.games_sound) s.out.say = (int8_t) (C_A0 + s.animal); }
        if (t >= ANIMAL_HOLD_MS) finish(now);
      }
      break;
    }

    case COUNT: {
      dark();
      if (s.n >= 5 && t >= 900) {                        // five: all the door colours together for two seconds
        for (int d = 0; d < 5; d++) bay(d, fx::scale(door_col(d), 0.7f * ease(span(t, 900, 1300)) * (1.0f - ease(span(t, 2900, 3300)))));
        if (t >= 3400) finish(now);
      } else {
        bay(s.n - 1, fx::scale(door_col(s.n - 1), 0.7f * ease(span(t, 0, 250))));
        if (t >= COUNT_IDLE_MS) finish(now);
      }
      break;
    }
    default: break;
  }
}

// ---- words for the control page ---------------------------------------------------------------------------------------
inline const char *engine_text() {
  if (st().game == ENGINE && st().phase == EP_PLAY) return "playing";
  return engine::state_text();
}
inline const char *lastcar_text() {
  static const char *const T[5] = {"opening doors", "warning", "waiting", "going home", "waiting"};
  return st().game == LASTCAR ? T[st().phase < 5 ? st().phase : 2] : "off";
}
inline const char *animal_text() {
  const St &s = st();
  if (s.game != ANIMALS) return "idle";
  if (s.phase == AP_CLUE || (s.phase == AP_EXIT && s.next_is_clue)) return "guess";       // never says which one hides
  return ANIMAL_KEY[s.phase == AP_EXIT ? s.animal_next : s.animal];
}
inline const char *delivery_text() {
  static char b[24];
  const St &s = st();
  if (s.game == DELIVERY) { snprintf(b, sizeof(b), "door %d %s", s.door + 1, s.phase == DP_CALL ? "called" : "delivered"); return b; }
  if (s.game == COUNT) { snprintf(b, sizeof(b), "count %d", s.n); return b; }
  return "idle";
}

}  // namespace games
