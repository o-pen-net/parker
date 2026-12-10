// The music's own clock. The amp driver reports every piece of sound the moment it has been played
// (ESPHome's speaker "audio output" hook, time-stamped in its interrupt). Counting those samples gives the exact
// place in the track that is coming out of the speaker right now, whatever the player's start-up delay was this time.
// Measured on 2026-12-05 with the microphone: that delay moves by up to 0.15 s from one start to the next, which a
// fixed wait cannot follow; this is why the shows' lights looked out of sync.
// on_frames() runs on the speaker's task, the rest on the main loop.
#pragma once
#include <atomic>
#include <cstdint>

namespace audioclock {

struct Clock { std::atomic<uint32_t> frames{0}; std::atomic<int64_t> end_us{0}; std::atomic<int64_t> first_us{0}; };
inline Clock &clock() { static Clock c; return c; }
static const uint32_t RATE = 44100;                  // every sound on the garage is stored at this rate

inline void on_frames(uint32_t frames, int64_t played_at_us) {
  Clock &c = clock();
  if (c.frames.load() == 0) c.first_us = played_at_us - (int64_t) frames * 1000000 / RATE;   // when this sound began
  c.frames += frames;
  c.end_us = played_at_us;
}
inline void reset() { Clock &c = clock(); c.frames = 0; c.end_us = 0; c.first_us = 0; }       // call just before "play"
inline bool started() { return clock().frames.load() > 0; }
// is sound still coming out (the last piece was played less than 80 ms ago)?
inline bool flowing(int64_t now_us) { const Clock &c = clock(); return c.frames.load() > 0 && now_us - c.end_us.load() < 80000; }
// place in the track, in ms, that is being played now; -1 before the first sound
inline int32_t pos_ms(int64_t now_us) {
  const Clock &c = clock();
  const uint32_t f = c.frames.load();
  if (f == 0) return -1;
  int64_t extra = (now_us - c.end_us.load()) / 1000;
  if (extra < 0) extra = 0;
  if (extra > 40) extra = 40;
  return (int32_t) ((uint64_t) f * 1000 / RATE + extra);
}

}  // namespace audioclock
