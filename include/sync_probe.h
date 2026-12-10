// How long after "play" does sound really come out of the speaker? Measured with the garage's own microphone:
// a short tone is played, and this listens for the moment the microphone hears it.
// (The shows' lights looked out of sync while the show clock started on a guessed 0.2 s.)
// It listens for the tone's own pitch (1 kHz) and needs 24 ms of it in a row (the tone lasts 120 ms), so a click from
// the amp, a knock or a voice does not count. (The first detector looked at any loudness and did not hear the tone
// over the microphone's own noise: 4 times the floor where it wanted 8.)
// The middle three of five tries must agree within 40 ms, or nothing is changed.
// feed() runs on the microphone's own task, arm() on the main loop: arm() only writes the time and then the flag,
// everything else belongs to feed().
#pragma once
#include <atomic>
#include <vector>
#include <cstdint>
#include <cstdlib>

namespace syncprobe {

struct Probe {
  std::atomic<bool> armed{false};
  std::atomic<uint32_t> t_cmd{0};
  std::atomic<int32_t> result{-1};     // ms from the play command to the first sound heard; -1 none yet, -2 not heard
  float floor = 0.0f;                  // how loud the room is when nothing plays (per 2 ms block)
  int over = 0; uint32_t first_ms = 0; bool was_armed = false;
  int32_t results[5] = {-1, -1, -1, -1, -1};
};
inline Probe &probe() { static Probe p; return p; }
inline void arm(uint32_t now) { Probe &p = probe(); p.result = -1; p.t_cmd = now; p.armed = true; }
inline void disarm() { probe().armed = false; }
static const int NEED = 6;             // blocks of 4 ms in a row

// called with every block of microphone samples (16 kHz, 32 bit, as audio_tap.h gets them)
inline void feed(const std::vector<uint8_t> &d, uint32_t now) {
  Probe &p = probe();
  const size_t n = d.size() / 4;
  if (n < 64) return;
  const bool armed = p.armed;
  if (armed && !p.was_armed) p.over = 0;
  p.was_armed = armed;
  const int32_t *x = (const int32_t *) d.data();
  // 16 samples are one whole wave of the 1 kHz tone: how much of exactly that tone is in each 4 ms block
  static const int8_t COS16[16] = {127, 117, 90, 49, 0, -49, -90, -117, -127, -117, -90, -49, 0, 49, 90, 117};
  static const int8_t SIN16[16] = {0, 49, 90, 117, 127, 117, 90, 49, 0, -49, -90, -117, -127, -117, -90, -49};
  const size_t blocks4 = n / 64;
  for (size_t b = 0; b < blocks4; b++) {
    float c = 0.0f, q = 0.0f;
    for (size_t i = 0; i < 64; i++) { const float v = (float) (x[b * 64 + i] >> 12); c += v * COS16[i & 15]; q += v * SIN16[i & 15]; }
    const float lvl = (c < 0 ? -c : c) + (q < 0 ? -q : q);
    if (!armed) { p.floor += (lvl - p.floor) * 0.03f; continue; }
    if (lvl > p.floor * 5.0f + 2000.0f) {                    // measured 2026-12-05: the tone stands 15 to 17 times over the floor
      if (p.over == 0) p.first_ms = now - (uint32_t) ((n - b * 64) / 16);       // when this run of tone began
      if (++p.over >= NEED) {
        p.result = (int32_t) (p.first_ms - p.t_cmd.load());
        p.armed = false;
        return;
      }
    } else {
      p.over = 0;
    }
  }
  if (armed && now - p.t_cmd.load() > 1300) { p.result = -2; p.armed = false; }
}
// the middle one of five tries, if at least four worked and the middle three agree within 40 ms; else -1
inline int32_t median() {
  Probe &p = probe();
  int32_t v[5]; int k = 0;
  for (int32_t r : p.results) if (r >= 0 && r < 1200) v[k++] = r;
  if (k < 4) return -1;
  for (int i = 0; i < k; i++) for (int j = i + 1; j < k; j++) if (v[j] < v[i]) { int32_t s = v[i]; v[i] = v[j]; v[j] = s; }
  const int lo = (k - 3) / 2;
  if (v[lo + 2] - v[lo] > 40) return -1;
  return v[lo + 1];
}

}  // namespace syncprobe
