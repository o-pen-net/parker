// Stand-in for stage.h (the games' screens) with the contract's interface and nothing drawn: for a trial build of
// the firmware before the real stage.h exists. Not used on the garage.
#pragma once
#include <cstdint>
namespace stage {
enum Act : uint8_t { NONE = 0, CLOCK, WEATHER, ENGINE, LASTCAR, DELIVERY, COUNT, N_ACTS };
enum EnginePhase : uint8_t { E_READY = 0, E_LISTEN, E_PLAY, E_INVITE, E_QUIET };
enum LastPhase : uint8_t { L_ARRIVE = 0, L_HOME };
static const uint32_t SHUTTER_MS = 640, CLOCK_HOURLY_MS = 12000, LASTCAR_ARRIVE_MS = 3000, LASTCAR_SLEEP_MS = 7000, DELIVERY_LAND_MS = 2700, DELIVERY_DONE_MS = 5000;
inline uint8_t &act_now() { static uint8_t a = NONE; return a; }
inline void set_act(uint8_t a, uint32_t) { act_now() = a; }
inline bool active() { return act_now() != NONE; }
template <typename D> void draw(D &it, bool left, uint32_t) { it.filled_rectangle(left ? 4 : 100, 4, 24, 24); }
inline void set_time(int, int, int, bool) {}
inline void clock_hourly(uint32_t) {}
inline void set_weather(bool, uint8_t, bool, int) {}
inline void weather_shutter(bool, uint32_t) {}
inline void engine_phase(uint8_t, uint32_t) {}
inline void engine_level(float) {}
inline void engine_progress(float) {}
inline void engine_vehicle(uint8_t) {}
inline void lastcar_phase(uint8_t, uint32_t) {}
inline void delivery_call(uint8_t, uint32_t) {}
inline void delivery_done(uint32_t) {}
inline void count_show(uint8_t, uint32_t) {}
}  // namespace stage
