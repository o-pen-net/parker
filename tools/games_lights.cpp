// PC tool: the games' light scenes as numbers (see the comment above main's helpers).
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
namespace esphome {
struct Color {
  uint8_t r = 0, g = 0, b = 0, w = 0;
  constexpr Color() {}
  constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_) : r(r_), g(g_), b(b_) {}
};
}  // namespace esphome
#include "../include/lights_fx.h"
#include "../include/engine_rec.h"
static std::vector<std::string> calls;                 // what the screens were told, in order
namespace stage {
enum Act : uint8_t { NONE = 0, CLOCK, WEATHER, ENGINE, LASTCAR, DELIVERY, COUNT, N_ACTS };
enum EnginePhase : uint8_t { E_READY = 0, E_LISTEN, E_PLAY, E_INVITE, E_QUIET };
enum LastPhase : uint8_t { L_ARRIVE = 0, L_HOME };
static const uint32_t SHUTTER_MS = 640, CLOCK_HOURLY_MS = 10000, LASTCAR_ARRIVE_MS = 3000, LASTCAR_SLEEP_MS = 7000, DELIVERY_LAND_MS = 2000, DELIVERY_DONE_MS = 3500;
static uint8_t act = NONE;
static float progress = 0, level = 0;
static void log(const char *what, int a) { char b[48]; snprintf(b, sizeof b, "%s %d", what, a); calls.push_back(b); }
inline void set_act(uint8_t a, uint32_t) { act = a; log("act", a); }
inline void clock_hourly(uint32_t) { log("hourly", 0); }
inline void weather_shutter(bool up, uint32_t) { log("shutter", up); }
inline void engine_phase(uint8_t p, uint32_t) { log("engine_phase", p); }
inline void engine_level(float l) { level = l; }
inline void engine_progress(float k) { progress = k; }
inline void engine_vehicle(uint8_t v) { log("vehicle", v); }
inline void lastcar_phase(uint8_t p, uint32_t) { log("lastcar", p); }
inline void delivery_call(uint8_t d, uint32_t) { log("call", d); }
inline void delivery_done(uint32_t) { log("done", 0); }
inline void count_show(uint8_t n, uint32_t) { log("count", n); }
}  // namespace stage
#include "zoo.h"          // the animals' screens: the stand-in from tests/stubs/
#include "../include/games.h"


// Writes what the games paint on the 22 lights, 25 frames a second, for a picture sheet (games_lights.py).
// Each line: scenario name, time in ms, then 22 x "r g b": roof path 0..11 (far end of the star wing .. far end of the
// back wall), star bay 0..3, small bays 0..5.
static uint32_t now = 1000;
static games::In in;
static void frame(const char *name, uint32_t t0) {
  printf("%s %u", name, now - t0);
  for (int p = 0; p < 12; p++) { const esphome::Color c = games::roof(p); printf(" %d %d %d", c.r, c.g, c.b); }
  for (int i = 0; i < 4; i++) { const esphome::Color c = fx::game().px[fx::STAR][i]; printf(" %d %d %d", c.r, c.g, c.b); }
  for (int i = 0; i < 6; i++) { const esphome::Color c = fx::game().px[fx::BAYS][i]; printf(" %d %d %d", c.r, c.g, c.b); }
  printf("\n");
}
static void play(const char *name, uint32_t ms, uint32_t t0) {
  for (uint32_t t = 0; t < ms; t += 20) { now += 20; games::tick(now, in); games::st().out = games::Out(); if (((now - t0) / 20) % 2 == 0) { if (!games::lights()) games::dark(); frame(name, t0); } }
}
int main() {
  static const char *KIND[8] = {"clear", "partly", "cloudy", "fog", "drizzle", "rain", "snow", "thunder"};
  for (int day = 1; day >= 0; day--) for (int k = 0; k < 8; k++) {
    char name[40]; snprintf(name, sizeof name, "weather_%s_%s", KIND[k], day ? "day" : "night");
    in = games::In(); in.doors_open = true; in.weather_have = true; in.weather_kind = k; in.weather_day = day;
    games::weather_show(now); const uint32_t t0 = now; play(name, 7600, t0); games::stop(now);
  }
  { in = games::In(); in.doors_open = true; in.gate_open = true; games::lastcar_start(now, in); const uint32_t t0 = now;
    play("lastcar", 9000, t0); games::lastcar_home(now, in); play("lastcar", 8600, t0); }
  { in = games::In(); in.doors_open = true; games::delivery_call(now, 3, in); const uint32_t t0 = now; play("delivery_door4", 3000, t0);
    games::delivery_done(now); play("delivery_door4", stage::DELIVERY_DONE_MS + 2200, t0); }
  { in = games::In(); in.doors_open = true; const uint32_t t0 = now;
    for (int n = 1; n <= 5; n++) { games::count_next(now, in); play("count", n < 5 ? 1200 : 3600, t0); } }
  return 0;
}
