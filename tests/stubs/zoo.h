// Stand-in for zoo.h (the animals' screens) with the contract's interface and nothing drawn: for a trial build of
// the firmware before the real zoo.h exists. Not used on the garage.
#pragma once
#include <cstdint>
namespace zoo {
static const int N = 36;
static const uint32_t ENTER_MS = 800, EFFORT_MS = 960, MOVE_END_MS = 2400, NAME_MS = 2640, EXIT_MS = 640;
inline bool &on() { static bool b = false; return b; }
inline void show(uint8_t, uint32_t) { on() = true; }
inline void clue(uint8_t, uint32_t) { on() = true; }
inline void reveal(uint32_t) {}
inline void leave(uint32_t) {}
inline void pads(bool, bool) {}
inline void off() { on() = false; }
inline bool active() { return on(); }
template <typename D> void draw(D &it, bool left, uint32_t) { it.filled_rectangle(left ? 90 : 10, 30, 24, 24); }
}  // namespace zoo
