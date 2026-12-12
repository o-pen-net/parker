// The pad reader runs on the main loop. The song receiver also checks the time on its own task.
#pragma once
#include <atomic>
#include <cstdint>
#include "esp_timer.h"

namespace workshop {

constexpr uint32_t OPEN_MS = 10 * 60 * 1000;
inline std::atomic<bool> open{false};
inline std::atomic<uint32_t> opened_at{0};
inline bool unlocked(uint32_t now) { return open.load() && now - opened_at.load() < OPEN_MS; }
inline uint32_t now_ms() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
inline bool unlocked() { return unlocked(now_ms()); }

enum Action { NONE, DOORS, STAR, ALL, UNLOCK };
struct Pads {
  // Start with both fingers up. A pad stuck high at power-up must never count.
  enum State { WAIT_FOR_RELEASE, IDLE, SINGLE, BOTH } state = WAIT_FOR_RELEASE;
  bool doors_first = false;
  uint32_t since = 0;

  Action read(bool doors, bool star, uint32_t now) {
    if (!doors && !star) {
      const bool tap = state == SINGLE && now - since < 3000;
      state = IDLE;
      return tap ? (doors_first ? DOORS : STAR) : NONE;
    }
    if (state == WAIT_FOR_RELEASE) return NONE;
    if (state == IDLE) {
      state = SINGLE;
      doors_first = doors;
      since = now;
    }
    if (doors && star && state == SINGLE) {
      state = BOTH;
      since = now;  // the five seconds start at the second finger
    }
    if (state == BOTH) {
      if (!doors || !star) state = WAIT_FOR_RELEASE;
      else if (now - since >= 5000) { state = WAIT_FOR_RELEASE; return UNLOCK; }
    } else if (doors != doors_first) {
      state = WAIT_FOR_RELEASE;
    } else if (now - since >= 3000) {
      state = WAIT_FOR_RELEASE;
      return ALL;
    }
    return NONE;
  }
};

inline Action poll(Pads &pads, bool doors, bool star, uint32_t now) {
  // Clear the flag too, so another wrap of the millisecond clock cannot reopen the workshop.
  if (open.load() && !unlocked(now)) open.store(false);
  const Action action = pads.read(doors, star, now);
  if (action == UNLOCK) {
    opened_at.store(now);
    open.store(true);
  }
  return action;
}

// Only this switch owns an I2S listener. Repeated ON requests must never take extra listener slots.
inline std::atomic<bool> listening{false};
inline bool save_failed = false;
template<class Mic> void listen(Mic *mic, bool on) {
  if (listening.exchange(on) == on) return;
  if (on) mic->start();
  else mic->stop();
}

}  // namespace workshop

#ifdef USE_ESP32
#include "esphome/core/preferences.h"

namespace workshop {
inline esphome::ESPPreferenceObject mic_pref;
inline bool ready = false;
inline bool save_mic(bool on) {
  // A failed write must be visible. In particular a parent may need to retry OFF before unplugging.
  save_failed = !mic_pref.save(&on) || !esphome::global_preferences->sync();
  return !save_failed;
}
}  // namespace workshop
#endif
