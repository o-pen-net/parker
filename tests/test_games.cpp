// PC test of games.h: every game is played through on a made-up clock with a stand-in for the screens (stage) and
// for the microphone. Checks what the games ask of the garage (doors, gate, spoken lines), when, and what the lights
// show at the moments that matter. Run: see the Makefile-free line at the end of this comment.
//   g++ -std=gnu++17 -Wall -Wextra -O1 -Itests/stubs -o test_games tests/test_games.cpp && ./test_games   (from the top folder)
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
static const uint32_t SHUTTER_MS = 640, CLOCK_HOURLY_MS = 12000, LASTCAR_ARRIVE_MS = 3000, LASTCAR_SLEEP_MS = 7000, DELIVERY_LAND_MS = 2700, DELIVERY_DONE_MS = 5000;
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
namespace zoo {                                       // the animals' screens: what they were told
static const int N = 36;
static const uint32_t ENTER_MS = 800, EFFORT_MS = 960, MOVE_END_MS = 2400, NAME_MS = 2640, EXIT_MS = 640;
static bool on_ = false; static bool pads_on = false, pads_eye = false;
static void zlog(const char *what, int a) { char b[48]; snprintf(b, sizeof b, "zoo %s %d", what, a); calls.push_back(b); }
inline void show(uint8_t a, uint32_t) { on_ = true; zlog("show", a); }
inline void clue(uint8_t a, uint32_t) { on_ = true; zlog("clue", a); }
inline void reveal(uint32_t) { zlog("reveal", 0); }
inline void leave(uint32_t) { zlog("leave", 0); }
inline void pads(bool on, bool eye) { pads_on = on; pads_eye = eye; }
inline void off() { on_ = false; zlog("off", 0); }
inline bool active() { return on_; }
}  // namespace zoo
#include "../include/games.h"

static uint32_t now = 1000;
static games::In in;
struct Seen { int doors_open = 0, doors_close = 0, gate_close = 0, gate_open = 0, tok = 0, stop_sound = 0; std::vector<int> said, sfx; int engine_play = -1; uint32_t t_doors_close = 0; };
static Seen seen;
static bool motor_busy = false;                         // the motors are not free: requests have to wait
static bool doors_follow = true;                        // the made-up garage: doors do what is asked, 1.2 s later
static uint32_t doors_done_at = 0; static int doors_target = -1;
static int32_t audio_len = -1; static uint32_t audio_t0 = 0;

static void step(uint32_t ms = 20) {
  now += ms;
  in.audio_pos_ms = -1;
  if (audio_len >= 0 && now >= audio_t0) { const int32_t p = (int32_t) (now - audio_t0); if (p <= audio_len) in.audio_pos_ms = p; else audio_len = -1; }
  if (doors_target >= 0 && now >= doors_done_at) { in.doors_open = doors_target == 1; in.doors_moving = false; doors_target = -1; }
  games::tick(now, in);
  games::Out &o = games::st().out;
  // the made-up garage carries a game's door or gate request out on the pass after it was made, unless `motor_busy`
  games::St &gs = games::st();
  if (!motor_busy) {
    if (gs.pend_doors == 1) { seen.doors_open++; if (doors_follow) { doors_target = 1; doors_done_at = now + 1200; in.doors_moving = true; } }
    if (gs.pend_doors == 0) { seen.doors_close++; seen.t_doors_close = now; if (doors_follow) { doors_target = 0; doors_done_at = now + 1200; in.doors_moving = true; } }
    if (gs.pend_gate == 0) { seen.gate_close++; in.gate_open = false; }
    if (gs.pend_gate == 1) seen.gate_open++;
    gs.pend_doors = -1; gs.pend_gate = -1;
  }
  if (o.say >= 0) seen.said.push_back(o.say);
  if (o.tok) seen.tok++;
  if (o.sfx >= 0) seen.sfx.push_back(o.sfx);
  if (o.stop_sound) seen.stop_sound++;
  if (o.engine_play >= 0) { seen.engine_play = o.engine_play; audio_len = (int32_t) engine::length_ms(o.engine_play); audio_t0 = now + 300; }
  o = games::Out();
}
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) step(); }
static int lit(int strip, int i) { const esphome::Color c = fx::game().px[strip][i]; return c.r + c.g + c.b; }
static int lit_count() { int n = 0; for (int s = 0; s < fx::N_STRIPS; s++) for (int i = 0; i < fx::MAP[s].n; i++) n += lit(s, i) > 0; return n; }
static bool told(const char *what) { for (auto &c : calls) if (c == what) return true; return false; }
static void fresh(bool doors_open, bool gate_open) {
  games::stop(now); step(); calls.clear(); seen = Seen(); in = games::In(); in.doors_open = doors_open; in.gate_open = gate_open; doors_target = -1; audio_len = -1;
}
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static std::vector<uint8_t> mic(double t0, bool voice, unsigned &seed) {
  std::vector<uint8_t> d(320 * 4); int32_t *s = (int32_t *) d.data();
  for (int i = 0; i < 320; i++) {
    const double t = t0 + i / 16000.0; seed = seed * 1664525u + 1013904223u;
    double v = ((seed >> 8) / 16777216.0 - 0.5) * 0.0012;
    if (voice) v += 0.02 * (sin(2 * M_PI * 150 * t) > 0 ? 1 : -1);
    s[i] = (int32_t) (v * 2147483647.0);
  }
  return d;
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);

  printf("last car home, doors closed, gate open, tap during waiting\n");
  fresh(false, true);
  games::lastcar_start(now, in); step();
  CHECK(seen.doors_open == 1 && !games::lights() && !strcmp(games::lastcar_text(), "opening doors"));
  run(1300); CHECK(in.doors_open);
  run(700); CHECK(!strcmp(games::lastcar_text(), "warning") && games::lights());
  const uint32_t w0 = games::st().t0;
  while (now - w0 < 600) step();
  CHECK(lit_count() >= 17);                                       // roof amber + five bays coming up
  while (now - w0 < 3950) step();
  CHECK(lit_count() == 2 && lit(fx::BAYS, 2) > 0 && lit(fx::BAYS, 3) > 0);      // only the green porch light
  CHECK(!told("act 4"));                                          // the first four seconds are lights only
  while (now - w0 < 4100) step();
  CHECK(told("act 4") && told("lastcar 0"));
  while (now - w0 < 7200) step();
  CHECK(!strcmp(games::lastcar_text(), "waiting") && seen.doors_close == 0);
  run(30000); CHECK(seen.doors_close == 0 && seen.gate_close == 0 && lit_count() == 2);   // it waits
  CHECK(games::pad_doors(now, in)); step();
  CHECK(seen.doors_close == 1 && told("lastcar 1") && !strcmp(games::lastcar_text(), "going home"));
  CHECK(games::pad_doors(now, in)); step(); CHECK(seen.doors_close == 1);              // a second tap does nothing more
  CHECK(seen.gate_close == 1);                                    // asked at the tap; the motor rules space the two starts
  run(5800); CHECK(lit(fx::BAYS, 2) > 0 && lit(fx::BAYS, 3) == 0 && seen.said.empty());   // one last glow, no goodbye unless asked
  run(2600); CHECK(!games::active() && !games::lights() && games::st().lights_off_after && games::st().release_stage);

  printf("last car home, tapped during the warning, with the goodbye\n");
  fresh(true, false);
  in.sleep_tight = true;
  games::lastcar_start(now, in); run(1500);
  CHECK(games::pad_doors(now, in)); step();
  CHECK(seen.doors_close == 1 && told("act 4") && told("lastcar 1"));
  run(8400); CHECK(seen.gate_close == 0 && seen.said.size() == 1 && seen.said[0] == games::C_SLEEP && !games::active());

  printf("last car home, nobody taps for ten minutes\n");
  fresh(true, true);
  games::lastcar_start(now, in); run(7200 + 600000 + 2500);
  CHECK(!games::active() && seen.doors_close == 0 && seen.gate_close == 0 && seen.said.empty() && games::st().lights_off_after);

  printf("delivery to door 3, doors closed, delivered by the door pad\n");
  fresh(false, false);
  games::delivery_call(now, 2, in); step();
  CHECK(seen.doors_open == 1 && told("act 5") && told("call 2") && !strcmp(games::delivery_text(), "door 3 called"));
  run(700); CHECK(seen.said.size() == 1 && seen.said[0] == games::C_D3);
  CHECK(lit(fx::BAYS, 2) > 0 && lit(fx::BAYS, 3) > 0 && lit(fx::BAYS, 0) == 0 && lit(fx::BAYS, 5) == 0 && lit(fx::TOP_BACK, 2) > 0);
  run(60000); CHECK(games::active() && seen.doors_close == 0);    // it waits for the car
  CHECK(games::pad_doors(now, in)); step(); CHECK(told("done 0") && !strcmp(games::delivery_text(), "door 3 delivered"));
  run(stage::DELIVERY_LAND_MS - 100); CHECK(seen.tok == 0);
  run(200); CHECK(seen.tok == 1);
  run(stage::DELIVERY_DONE_MS + 2100 - stage::DELIVERY_LAND_MS); CHECK(!games::active() && seen.doors_close == 0 && !games::st().lights_off_after);

  printf("delivery with the sound off: silent\n");
  fresh(true, false); in.games_sound = false;
  games::delivery_call(now, 4, in); run(1000); games::delivery_done(now); run(stage::DELIVERY_DONE_MS + 2200);
  CHECK(seen.said.empty() && seen.tok == 0 && seen.doors_open == 0 && !games::active());

  printf("count one to five by the door pad\n");
  fresh(true, false);
  games::count_next(now, in); step(); CHECK(seen.said.size() == 1 && seen.said[0] == games::C_N1 && told("count 1"));
  CHECK(games::pad_doors(now, in)); step(); CHECK(seen.said.size() == 1);            // 40 ms later: swallowed, not a second stop
  for (int n = 2; n <= 5; n++) { run(1500); CHECK(lit_count() == (n - 1 == 3 ? 2 : 1)); CHECK(games::pad_doors(now, in)); step(); CHECK((int) seen.said.size() == n && seen.said[n - 1] == games::C_N1 + n - 1); }
  run(1500); CHECK(lit_count() == 6);                             // all five door colours (door 3 has two lights)
  run(2200); CHECK(!games::active() && seen.doors_close == 0);

  printf("borrow my engine: record, playback, replay from the star pad, invitation runs out\n");
  fresh(true, true);
  CHECK(games::engine_record(now)); step(); CHECK(seen.stop_sound == 1 && told("act 3") && told("engine_phase 0"));
  { unsigned seed = 3; double t = 0; bool listening = false; uint32_t l0 = 0;
    for (int i = 0; i < 400 && seen.engine_play < 0; i++) {
      if (!listening && engine::rec().state == engine::LISTEN) { listening = true; l0 = now; }
      engine::feed(mic(t, listening && now - l0 > 500 && now - l0 < 1700, seed), now); t += 0.02; step();
    } }
  CHECK(seen.engine_play == 0 && told("engine_phase 1") && told("engine_phase 2") && !strcmp(games::engine_text(), "playing"));
  CHECK(!games::pad_star(now) == false);                          // the pad is the game's during a playback (gate stays)
  { float maxp = 0; bool lights_moved = false; int guard = 0;
    while (strcmp(games::engine_text(), "playing") == 0 && guard++ < 400) { step(); if (stage::progress > maxp) maxp = stage::progress; if (lit(fx::TOP_BACK, 3) > 0) lights_moved = true; }
    CHECK(maxp > 0.98f && lights_moved && told("engine_phase 3")); }
  seen.engine_play = -1; calls.clear(); step();
  CHECK(lit(fx::STAR, 0) > 0);                                    // the star bay hints at the pad
  CHECK(games::pad_star(now)); step(); CHECK(seen.engine_play == 0);
  run(4000); seen.engine_play = -1;
  CHECK(games::engine_play(now, engine::LORRY)); step(); CHECK(seen.engine_play == engine::LORRY && told("vehicle 1"));
  run(5000); CHECK(games::active());
  run(games::INVITE_MS); CHECK(!games::active() && seen.gate_close == 0 && seen.doors_close == 0);
  CHECK(!games::pad_star(now));                                   // afterwards the pad has its normal job again

  printf("borrow my engine: nobody says anything\n");
  fresh(true, false);
  CHECK(games::engine_record(now));
  { unsigned seed = 9; double t = 0; for (int i = 0; i < 420; i++) { engine::feed(mic(t, false, seed), now); t += 0.02; step(); } }
  CHECK(told("engine_phase 4") && !games::active() && seen.engine_play < 0);

  printf("weather show: silent by default, speaks when allowed\n");
  fresh(true, false); in.weather_have = true; in.weather_kind = 5; in.weather_day = false;
  games::weather_show(now); step(); CHECK(told("act 2") && told("shutter 1") && games::lights());
  run(3000); CHECK(lit_count() >= 12 && seen.said.empty());
  run(2 * stage::SHUTTER_MS + games::WEATHER_HOLD_MS - 3000 + 300); CHECK(told("shutter 0") && !games::active());
  fresh(true, false); in.weather_have = true; in.weather_kind = 6; in.weather_speak = true;
  games::weather_show(now); run(3000); CHECK(seen.said.size() == 1 && seen.said[0] == games::C_W6);
  for (int k = 0; k < 8; k++) { fresh(true, false); in.weather_have = true; in.weather_kind = k; games::weather_show(now); run(3500); CHECK(lit_count() >= 1); }

  printf("reviews: what a stopped, replaced or finished game must not leave behind\n");
  fresh(true, true);                                              // G1-1: Home while the motors are busy, then Stop
  games::lastcar_start(now, in); run(8000);
  motor_busy = true;
  CHECK(games::lastcar_home(now, in)); step(); CHECK(games::st().pend_doors == 0 && games::st().pend_gate == 0);
  games::stop(now); CHECK(games::st().pend_doors < 0 && games::st().pend_gate < 0);     // gone in the same instant
  motor_busy = false; run(5000); CHECK(seen.doors_close == 0 && seen.gate_close == 0);
  fresh(true, true);                                              // ... but a Home that has to wait for the motors is not lost
  games::lastcar_start(now, in); run(8000);
  motor_busy = true; CHECK(games::lastcar_home(now, in)); run(12000);
  CHECK(games::active() && seen.doors_close == 0);                // eyes long asleep, the game still holds its two requests
  motor_busy = false; run(200); CHECK(seen.doors_close == 1 && seen.gate_close == 1 && !games::active());
  fresh(false, false);                                            // G2-3: a delivery's opening that never got its turn ends with it
  motor_busy = true; games::delivery_call(now, 0, in); run(1000); CHECK(games::st().pend_doors == 1);
  games::delivery_done(now); run(stage::DELIVERY_DONE_MS + 2200); CHECK(!games::active() && games::st().pend_doors < 0);
  motor_busy = false; run(3000); CHECK(seen.doors_open == 0);
  fresh(true, false);                                             // a replay asked for, then Stop
  CHECK(engine::rec().have); CHECK(games::engine_play(now, 0)); games::stop(now); step(); CHECK(seen.engine_play < 0);
  fresh(true, false);                                             // G1-7: the gate is shut at the Home tap; opened later, it is left alone
  games::lastcar_start(now, in); run(8000); CHECK(games::lastcar_home(now, in)); step();
  in.gate_open = true; run(3000); CHECK(seen.gate_close == 0);
  fresh(true, false);                                             // G1-6: started while the doors are still on their way open
  in.doors_moving = true; games::lastcar_start(now, in); step();
  CHECK(!strcmp(games::lastcar_text(), "opening doors") && seen.doors_open == 0);
  run(400); CHECK(games::pad_doors(now, in)); step(); CHECK(seen.doors_close == 0);     // no Home during the opening
  run(5000); CHECK(!strcmp(games::lastcar_text(), "opening doors"));
  in.doors_moving = false; run(700); CHECK(!strcmp(games::lastcar_text(), "warning"));
  in.doors_moving = true; CHECK(!games::lastcar_home(now, in)); in.doors_moving = false;   // nor while they move later on
  fresh(false, false);                                            // the doors never open: it gives up, asks for nothing more
  doors_follow = false; games::lastcar_start(now, in); run(26000); doors_follow = true;
  CHECK(!games::active() && seen.doors_open == 1 && seen.doors_close == 0);
  fresh(true, false);                                             // G1-3: every start and end is a new owner of the pads
  { const uint32_t s0 = games::st().serial; games::lastcar_start(now, in); const uint32_t s1 = games::st().serial;
    games::lastcar_start(now, in); const uint32_t s2 = games::st().serial; games::stop(now); const uint32_t s3 = games::st().serial;
    CHECK(s0 != s1 && s1 != s2 && s2 != s3); }
  fresh(true, false);                                             // G1-10: a game replaced by another one silences the first
  games::delivery_call(now, 1, in); run(600); games::clock_show(now); step(); CHECK(seen.stop_sound == 1);
  fresh(true, false);                                             // ... but a plain stop does not send a late "stop the sound"
  games::delivery_call(now, 1, in); run(600); games::stop(now); step(); step(); CHECK(seen.stop_sound == 0);
  fresh(true, true);                                              // G1-16: the unattended ending is dark
  games::lastcar_start(now, in); run(7200 + 600000 + 2500); CHECK(!games::active() && games::st().lights_off_after);
  fresh(true, false);                                             // the screens: a game owns them from its first picture, and hands them back
  games::lastcar_start(now, in); run(1000); CHECK(!games::st().stage_owned);          // lights only at first: the idle picture stays
  run(3500); CHECK(games::st().stage_owned);
  games::stop(now); CHECK(!games::st().stage_owned && games::st().release_stage);
  fresh(true, false);                                             // G1-12: the engine is not started twice within 0.4 s
  CHECK(games::engine_play(now, 0)); step(); CHECK(!games::engine_play(now, 1)); run(500); CHECK(games::engine_play(now, 1));

  printf("animals: a call, the sound and the name on time, again, next, guess and reveal, the pads, all four strips in the toy colour\n");
  fresh(false, false);
  games::animals_call(now, 3); step();                            // the dinosaur
  CHECK(told("zoo show 3") && games::lights() && games::st().lights_mask == 0x0F && zoo::pads_on && !zoo::pads_eye);
  CHECK(!strcmp(games::animal_text(), "dinosaur") && !strcmp(games::name(), "animals"));
  run(900); CHECK(seen.sfx.empty());
  run(100); CHECK(seen.sfx.size() == 1 && seen.sfx[0] == 3 && seen.said.empty());                 // its sound at 0.96 s
  run(1700); CHECK(seen.said.size() == 1 && seen.said[0] == games::C_A0 + 3);                    // its name at 2.64 s
  CHECK(lit(fx::TOP_BACK, 2) > 0 && lit(fx::TOP_STAR, 2) > 0 && lit(fx::BAYS, 2) > 0 && lit(fx::STAR, 1) > 0);       // all the lights
  { const esphome::Color c = fx::game().px[fx::BAYS][0]; CHECK(c.g > c.r && c.g > c.b); }                 // the dinosaur is green
  CHECK(seen.doors_open == 0 && seen.doors_close == 0 && seen.gate_close == 0 && games::st().pend_doors < 0);     // nothing moves, ever
  CHECK(games::pad_star(now)); step();                            // the star pad: the same animal again
  CHECK(seen.stop_sound == 1); run(1100); CHECK(seen.sfx.size() == 2 && seen.sfx[1] == 3);
  CHECK(games::pad_doors(now, in)); step();                       // the triangle pad: the next one, after the exit
  CHECK(told("zoo leave 0") && !strcmp(games::animal_text(), "dog"));
  run(zoo::EXIT_MS + 40); CHECK(told("zoo show 4"));
  run(3000); CHECK(seen.sfx.back() == 4 && seen.said.back() == games::C_A0 + 4);
  calls.clear();
  games::animals_guess(now); step(); CHECK(!strcmp(games::animal_text(), "guess"));               // never says which one hides
  run(zoo::EXIT_MS + 40);
  { bool clue = false; for (auto &c : calls) if (c.rfind("zoo clue", 0) == 0) clue = true; CHECK(clue); }
  CHECK(zoo::pads_eye && !strcmp(games::animal_text(), "guess"));
  { const size_t n_sfx = seen.sfx.size(); run(5000); CHECK(seen.sfx.size() == n_sfx); }           // a clue is silent
  CHECK(games::pad_star(now)); step(); CHECK(told("zoo reveal 0") && strcmp(games::animal_text(), "guess") != 0 && !zoo::pads_eye);
  run(3000); CHECK(seen.sfx.back() == (int) games::THING_SFX[games::st().animal] && seen.said.back() == games::C_A0 + (int) games::st().animal);
  { uint64_t seen_bag = 0; for (int k = 0; k < 18; k++) { games::animals_next(now); run(zoo::EXIT_MS + 60); CHECK(games::THING_GROUP[games::st().animal] == 0); seen_bag |= 1ull << games::st().animal; }
    CHECK(__builtin_popcountll(seen_bag) >= 17); }                // a round of eighteen shows them all (the first was already out)
  in.games_sound = false; step(); CHECK(seen.stop_sound >= 2);    // sound switched off in mid-game: silence at once
  { const size_t n = seen.sfx.size(), m = seen.said.size(); games::animals_call(now, 0); run(zoo::EXIT_MS + 3200); CHECK(seen.sfx.size() == n && seen.said.size() == m); }
  run(games::ANIMAL_HOLD_MS); CHECK(!games::active() && !zoo::active() && !games::st().lights_off_after);    // ends by itself, lights given back
  CHECK(seen.doors_open == 0 && seen.doors_close == 0 && seen.gate_close == 0 && seen.gate_open == 0);
  CHECK(!games::pad_doors(now, in) && !games::pad_star(now));     // the pads have their normal jobs again
  games::animals_call(now, 5); run(500); games::stop(now); step(); CHECK(!games::active() && !zoo::active());

  printf("things: toy colours (duck yellow, rabbit white, cow patches), fruits without a sound, next and guess stay in the group\n");
  fresh(false, false);
  games::animals_call(now, 6); run(1500);                         // the duck: yellow
  { const esphome::Color c = fx::game().px[fx::STAR][0]; CHECK(c.r > 0 && c.g > 0 && c.b == 0 && c.r > c.g); }
  games::animals_call(now, 9); run(zoo::EXIT_MS + 1500);          // the rabbit: white on every LED
  for (int st_ = 0; st_ < fx::N_STRIPS; st_++) for (int i = 0; i < fx::MAX_LED; i++) { const esphome::Color c = fx::game().px[st_][i]; CHECK(c.r > 0 && c.r == c.g && c.g == c.b); }
  { const esphome::Color c = fx::game().px[fx::BAYS][0]; CHECK(c.r + c.g + c.b <= games::THING_SUM_MAX); }  // white is held down (the supply)
  games::animals_call(now, 0); run(zoo::EXIT_MS + 1500);          // the cow: white with dark patches on every third LED
  CHECK(lit(fx::BAYS, 0) > 0 && lit(fx::BAYS, 1) > 0 && lit(fx::BAYS, 2) == 0 && lit(fx::TOP_BACK, 5) == 0);
  { const size_t n = seen.sfx.size(), m = seen.said.size();
    games::animals_call(now, 13); step(); CHECK(!strcmp(games::animal_text(), "banana") && !strcmp(games::name(), "animals"));
    run(zoo::EXIT_MS + 40); CHECK(told("zoo show 13")); run(3000);
    CHECK(seen.sfx.size() == n && seen.said.size() == m + 1 && seen.said.back() == games::C_F0 + 1); }   // no sound of its own, its name
  { const esphome::Color c = fx::game().px[fx::TOP_STAR][1]; CHECK(c.r > 0 && c.g > 0 && c.b == 0); }       // the banana is yellow
  games::animals_call(now, 23); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "kiwi"));
  games::animals_next(now); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "peach"));   // after the kiwi the first of the new fruits
  games::animals_call(now, 35); run(zoo::EXIT_MS + 100); games::animals_next(now); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "apple"));   // after the avocado the apple, not the cow
  games::animals_call(now, 11); run(zoo::EXIT_MS + 100); games::animals_next(now); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "lion"));       // after the frog the new animals
  games::animals_call(now, 29); run(zoo::EXIT_MS + 100); games::animals_next(now); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "cow"));   // after the fish the cow
  { const size_t n = seen.sfx.size(); games::animals_call(now, 24); run(zoo::EXIT_MS + 3200);                 // the lion: its own sound is number 12 in the list, its name clip follows the thing's number
    CHECK(seen.sfx.size() == n + 1 && seen.sfx.back() == 12 && seen.said.back() == games::C_A0 + 24); }
  { const size_t n = seen.sfx.size(); games::animals_call(now, 31); run(zoo::EXIT_MS + 3200); CHECK(seen.sfx.size() == n && seen.said.back() == games::C_A0 + 31 && !strcmp(games::animal_text(), "plum")); }
  games::fruits_guess(now); run(zoo::EXIT_MS + 100); CHECK(!strcmp(games::animal_text(), "guess") && games::THING_GROUP[games::st().animal] == 1);
  { uint64_t seen_bag = 0; for (int k = 0; k < 18; k++) { games::animals_next(now); run(zoo::EXIT_MS + 60); CHECK(games::THING_GROUP[games::st().animal] == 1); seen_bag |= 1ull << games::st().animal; }
    CHECK(__builtin_popcountll(seen_bag) >= 17); }                  // a round of fruits shows them all and never an animal
  games::animals_guess(now); run(zoo::EXIT_MS + 100); CHECK(games::THING_GROUP[games::st().animal] == 0);
  run(1500); games::animals_next(now); run(200);             // review T1-7: a clue that leaves does not show its thing's colour
  { const esphome::Color c = fx::game().px[fx::BAYS][0]; CHECK(c.r > c.g && c.g > c.b && c.b > 0); }   // still the neutral warm white
  run(zoo::EXIT_MS);
  { const uint8_t was = games::st().animal_next; games::animals_call(now, 36); step(); CHECK(games::st().animal_next == was); }      // a number that is no thing is ignored
  games::stop(now); step(); CHECK(!games::active());

  printf("clock show, and Stop ends any game at once without moving anything\n");
  fresh(true, true);
  games::clock_show(now); step(); CHECK(told("act 1") && told("hourly 0") && !games::lights());
  run(stage::CLOCK_HOURLY_MS + 1600); CHECK(!games::active());
  games::delivery_call(now, 0, in); run(500); games::stop(now); step();
  CHECK(!games::active() && seen.doors_close == 0 && seen.gate_close == 0);
  printf("ALL PASS\n");
  return 0;
}
