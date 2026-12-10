// "Borrow my engine": the garage records a few seconds from its microphone ("brrrm") and plays
// them back through its own player, as recorded, lower and slower (a lorry) or higher and faster (a scooter).
//
// How it works: the microphone's samples arrive on the microphone's own task (feed), 16 kHz, 32 bits. While a take
// is being recorded they are copied, as 16-bit samples, into a buffer in the board's extra memory (PSRAM). When the
// take ends, the main loop (tick) cuts the quiet off both ends, takes out the rumble, brings it to the loudness of
// the garage's other sounds and writes it as a WAV file in memory. The player plays that "file" like any stored
// sound, so the volume setting, the amplifier handling and the shows' clock all apply to it.
//
// Every sound on this garage reaches the amplifier at 44.1 kHz: the player does not convert rates (it switches the
// amplifier's clock to the file's rate), the amplifier does not accept 11.025 or 22.05 kHz, and the shows' clock
// counts in 44.1 kHz frames (review 2026-12-05, G1-11). So each playback is rendered here, from the 16 kHz take to a
// 44.1 kHz WAV, at the vehicle's speed: as recorded, 0.75 x (a lorry: slower and lower) or 1.35 x (a scooter).
// Two output buffers take turns, so the one the player may still be reading is never the one being written (G1-12).
//
// The take lives in memory only: it is gone after a restart or a power cut.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "esp_heap_caps.h"
#include "esphome/components/audio/audio.h"

namespace engine {

static const int RATE = 16000;
static const int MAX_MS = 4000;                 // longest take (four wheel nuts on the screen, one a second)
static const int MAXN = RATE * MAX_MS / 1000;
static const int HDR = 44;                      // WAV header
static const uint32_t READY_MS = 1600;          // "get ready" before the microphone opens (the screens count in)
static const uint32_t QUIET_END_MS = 450;       // this long quiet after a sound ends the take early
static const int ENV_HZ = 50;                   // loudness curve of the take, for the lights and the screens
static const int ENV_N = MAX_MS * ENV_HZ / 1000;
static const float PEAK_OUT = 0.319f;           // full scale = 1; the garage's stored sounds peak at about -9.9 dBFS
                                                // (9 dB more than before 2026-12-06: the room for the volume boost)
static const int OUT_RATE = 44100;              // what the amplifier is always given

static const float LOUD = 0.22f;                           // level that counts as "someone is making a sound" in a quiet room;
                                                           // in a louder room the line sits 0.15 above the room (see arm)

enum State : uint8_t { EMPTY = 0, READY, LISTEN, WORKING, SAVED, TOO_QUIET };
enum Variant : uint8_t { AS_RECORDED = 0, LORRY, SCOOTER, N_VARIANTS };
static const float VARIANT_SPEED[N_VARIANTS] = {1.0f, 0.75f, 1.35f};
static const int OUT_MAXN = (int) (MAXN / 0.75f * OUT_RATE / RATE) + 16;       // the longest rendering: a full take as a lorry

struct Rec {
  int16_t *raw = nullptr;                // what the microphone task writes
  int16_t *take = nullptr;               // the finished take: 16 kHz, cut, levelled
  uint8_t *wav[2] = {nullptr, nullptr};  // two renderings for the player (header + 44.1 kHz samples), used in turn
  int turn = 0;                          // which of the two was rendered last
  volatile int n = 0;                    // samples in raw
  volatile bool capturing = false;
  volatile float level = 0.0f;           // loudness now, 0 .. 1 (fast, for the screens)
  volatile uint32_t last_loud_ms = 0;    // the last moment the level was over the "someone is making a sound" line
  volatile bool heard = false;           // a sound has started in this take
  volatile uint32_t feed_ms = 0;         // time of the newest piece of sound (set by the main loop's clock, see feed)
  volatile float loud_line = LOUD;       // this take's "someone is making a sound" line
  volatile float slow = 0.0f;            // the level averaged over about a second: the room
  uint8_t state = EMPTY;
  bool have = false;                     // a finished take exists
  int saved_n = 0;                       // its length in samples
  uint32_t t0 = 0;                       // when this state began
  uint32_t t_stop = 0;                   // when capturing was switched off (the take is worked on a moment later)
  uint8_t env[ENV_N] = {0};              // its loudness curve, 0 .. 255
  // a rendering in progress (render_start, render_step): done a piece at a time so the main loop is never held long
  bool rd_on = false, rd_done = false;
  int rd_variant = 0, rd_i = 0, rd_n = 0;
  int env_n = 0;
  esphome::audio::AudioFile file[2] = {{nullptr, 0, esphome::audio::AudioFileType::WAV}, {nullptr, 0, esphome::audio::AudioFileType::WAV}};
};
inline Rec &rec() { static Rec r; return r; }

// loudness of one piece of microphone sound as 0 .. 1: quiet room = 0, a loud voice next to the garage = 1
inline float level_of(float rms_fs) {
  if (rms_fs < 1e-7f) return 0.0f;
  const float db = 20.0f * std::log10(rms_fs);            // dB of full scale
  const float k = (db + 60.0f) / 30.0f;                   // -60 dBFS (the garage's own noise) .. -30 dBFS
  return k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
}

// From the microphone's task. `now_ms` is the main loop's clock (millis()).
inline void feed(const std::vector<uint8_t> &d, uint32_t now_ms) {
  Rec &r = rec();
  const size_t count = d.size() / 4;
  if (!count) return;
  const int32_t *s = (const int32_t *) d.data();
  double sum = 0.0;
  for (size_t i = 0; i < count; i++) { const float v = s[i] / 2147483648.0f; sum += (double) v * v; }
  const float lv = level_of((float) std::sqrt(sum / count));
  r.level = lv > r.level ? lv : r.level * 0.80f + lv * 0.20f;      // quick up, slower down
  if (!r.capturing) r.slow = r.slow * 0.97f + lv * 0.03f;
  r.feed_ms = now_ms;
  if (lv >= r.loud_line) { r.last_loud_ms = now_ms; if (r.capturing) r.heard = true; }
  if (!r.capturing || !r.raw) return;
  int n = r.n;
  for (size_t i = 0; i < count && n < MAXN; i++) {
    int32_t v = s[i] >> 13;                                // keep 3 more bits than a plain 16-bit cut: quiet voices
    r.raw[n++] = (int16_t) (v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
  }
  r.n = n;
}

inline bool alloc() {
  Rec &r = rec();
  if (!r.raw) r.raw = (int16_t *) heap_caps_malloc(MAXN * 2, MALLOC_CAP_SPIRAM);
  if (!r.take) r.take = (int16_t *) heap_caps_malloc(MAXN * 2, MALLOC_CAP_SPIRAM);
  for (int k = 0; k < 2; k++)
    if (!r.wav[k]) r.wav[k] = (uint8_t *) heap_caps_malloc(HDR + (size_t) OUT_MAXN * 2, MALLOC_CAP_SPIRAM);
  return r.raw && r.take && r.wav[0] && r.wav[1];
}

// Start a take: "get ready" first (the caller has stopped any sound), then the microphone opens.
inline bool arm(uint32_t now) {
  Rec &r = rec();
  if (!alloc()) return false;
  r.rd_on = false; r.rd_done = false;    // a rendering of the old take is abandoned: the take is about to be replaced
  r.capturing = false;
  r.state = READY;
  r.t0 = now;
  return true;
}
inline void cancel() {
  Rec &r = rec();
  r.capturing = false;
  r.state = r.have ? SAVED : EMPTY;
}

inline void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
inline void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
inline void header(uint8_t *h, int samples, int rate) {
  memcpy(h, "RIFF", 4); put32(h + 4, 36 + samples * 2); memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 1); put32(h + 24, rate); put32(h + 28, rate * 2);
  put16(h + 32, 2); put16(h + 34, 16); memcpy(h + 36, "data", 4); put32(h + 40, samples * 2);
}

// Turn what was captured into the finished take. False = nothing loud enough was in it.
inline bool finish() {
  Rec &r = rec();
  const int n = r.n;
  if (n < RATE / 5) return false;
  // rumble out: a gentle high-pass at about 120 Hz, in place
  float prev_in = r.raw[0], prev_out = 0.0f;               // start on the first sample: no thump from a constant offset
  const float a = 0.955f;
  int peak = 0;
  for (int i = 0; i < n; i++) {
    const float in = r.raw[i];
    const float out = a * (prev_out + in - prev_in);
    prev_in = in; prev_out = out;
    int v = (int) out;
    v = v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
    r.raw[i] = (int16_t) v;
    const int av = v < 0 ? -v : v;
    if (av > peak) peak = av;
  }
  if (peak < 260) return false;                            // about -42 dBFS at the microphone: nothing was said
  // where the sound starts and ends: 20 ms blocks whose loudest sample is over 15 % of the take's peak
  const int blk = RATE / 50, nb = n / blk;
  int first = -1, last = -1;
  for (int b = 0; b < nb; b++) {
    int p = 0;
    for (int i = b * blk; i < (b + 1) * blk; i++) { const int av = r.raw[i] < 0 ? -r.raw[i] : r.raw[i]; if (av > p) p = av; }
    if (p * 100 > peak * 15) { if (first < 0) first = b; last = b; }
  }
  if (first < 0) return false;
  int i0 = (first - 3) * blk, i1 = (last + 1 + 8) * blk;   // 60 ms before, 160 ms after
  if (i0 < 0) i0 = 0;
  if (i1 > n) i1 = n;
  const int len = i1 - i0;
  if (len < RATE / 4) return false;                        // a click, not an engine
  const float gain = PEAK_OUT * 32767.0f / peak;
  const int fade = RATE / 100;                             // 10 ms in and out
  int16_t *out = r.take;
  for (int i = 0; i < len; i++) {
    float v = r.raw[i0 + i] * gain;
    if (i < fade) v *= i / (float) fade;
    if (len - 1 - i < fade) v *= (len - 1 - i) / (float) fade;
    out[i] = (int16_t) v;
  }
  // loudness curve, 50 points a second, 255 = the loudest moment
  const int eb = RATE / ENV_HZ;
  r.env_n = len / eb > ENV_N ? ENV_N : len / eb;
  int emax = 1;
  int tmp[ENV_N];
  for (int e = 0; e < r.env_n; e++) {
    int p = 0;
    for (int i = e * eb; i < (e + 1) * eb; i++) { const int av = out[i] < 0 ? -out[i] : out[i]; if (av > p) p = av; }
    tmp[e] = p; if (p > emax) emax = p;
  }
  for (int e = 0; e < r.env_n; e++) r.env[e] = (uint8_t) (tmp[e] * 255 / emax);
  r.saved_n = len;
  r.have = true;
  return true;
}

// Every 20 to 40 ms from the main loop. `sound_busy` = the player is playing something (a take is not replaced then).
inline void tick(uint32_t now, bool sound_busy) {
  Rec &r = rec();
  switch (r.state) {
    case READY:
      if ((int32_t) (now - r.t0) >= (int32_t) READY_MS) {
        r.n = 0; r.heard = false; r.last_loud_ms = now;
        // the room just before the take. Not capped: in a room so loud that nothing can stand out of it (a vacuum
        // cleaner beside the garage) no take is saved (review G1-14, second round)
        r.loud_line = r.slow + 0.15f > LOUD ? r.slow + 0.15f : LOUD;
        r.capturing = true;
        r.state = LISTEN; r.t0 = now;
      }
      break;
    case LISTEN: {
      // signed: the microphone task stamps last_loud_ms with its own reading of the clock, which can be a
      // millisecond ahead of this loop's `now`; unsigned, that read as 49 days of quiet (review G1-13)
      const bool full = r.n >= MAXN || (int32_t) (now - r.t0) >= MAX_MS + 200;
      const bool ended = r.heard && (int32_t) (now - r.last_loud_ms) >= (int32_t) QUIET_END_MS;
      if (full || ended) { r.capturing = false; r.t_stop = now; r.state = WORKING; }
      break;
    }
    case WORKING:
      if ((int32_t) (now - r.t_stop) < 120 || sound_busy) break;      // let the microphone task finish its last piece
      // only a take in which a sound stood out of the room: steady room noise is not an engine (review G1-14)
      r.state = (r.heard && finish()) ? SAVED : TOO_QUIET;
      r.t0 = now;
      break;
    default: break;
  }
}

// The finished take as a sound the player can play, rendered at this vehicle's speed. A long take as a lorry is
// 235,000 samples: done in one go it would hold the main loop (lights, motor steps) for a tenth of a second, so it
// is done in pieces: render_start() once, then render_step() on every pass until it returns the sound (G2-9).
inline bool render_start(int variant) {
  Rec &r = rec();
  if (!r.have || !r.take || !r.wav[0] || !r.wav[1]) return false;
  if (variant < 0 || variant >= N_VARIANTS) variant = AS_RECORDED;
  r.turn ^= 1;                                         // the other buffer than last time
  const float step = VARIANT_SPEED[variant] * RATE / OUT_RATE;           // take samples per output sample
  int n = (int) ((r.saved_n - 1) / step);
  if (n > OUT_MAXN) n = OUT_MAXN;
  r.rd_variant = variant; r.rd_i = 0; r.rd_n = n < 0 ? 0 : n;
  r.rd_on = true; r.rd_done = false;
  return true;
}
inline bool rendering() { return rec().rd_on; }
// Renders up to max_samples more. Returns the sound once all of it is done (and again on later calls), else nullptr.
inline const esphome::audio::AudioFile *render_step(int max_samples) {
  Rec &r = rec();
  if (!r.rd_on) return r.rd_done ? &r.file[r.turn] : nullptr;
  uint8_t *w = r.wav[r.turn];
  int16_t *out = (int16_t *) (w + HDR);
  const float step = VARIANT_SPEED[r.rd_variant] * RATE / OUT_RATE;
  const int16_t *s = r.take;
  const int last = r.saved_n - 1;
  int end = r.rd_i + max_samples;
  if (end > r.rd_n || end < r.rd_i) end = r.rd_n;
  for (int i = r.rd_i; i < end; i++) {                                     // a smooth curve through four neighbours
    const float pos = i * step;
    int k = (int) pos;
    if (k > last) k = last;
    const float f = pos - k;
    const float y0 = s[k > 0 ? k - 1 : 0], y1 = s[k], y2 = s[k < last ? k + 1 : last], y3 = s[k + 2 <= last ? k + 2 : last];
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    const float v = ((c3 * f + c2) * f + c1) * f + y1;
    out[i] = (int16_t) (v > 32767.0f ? 32767.0f : (v < -32768.0f ? -32768.0f : v));
  }
  r.rd_i = end;
  if (r.rd_i < r.rd_n) return nullptr;
  header(w, r.rd_n, OUT_RATE);
  r.file[r.turn].data = w;
  r.file[r.turn].length = HDR + (size_t) r.rd_n * 2;
  r.file[r.turn].file_type = esphome::audio::AudioFileType::WAV;
  r.rd_on = false; r.rd_done = true;
  return &r.file[r.turn];
}
// all at once (the PC tests)
inline const esphome::audio::AudioFile *sound(int variant) {
  if (!render_start(variant)) return nullptr;
  return render_step(0x7FFFFFFF);
}
inline uint32_t length_ms(int variant) {
  Rec &r = rec();
  if (!r.have) return 0;
  if (variant < 0 || variant >= N_VARIANTS) variant = AS_RECORDED;
  return (uint32_t) (r.saved_n * 1000.0f / RATE / VARIANT_SPEED[variant]);
}
// loudness of the take, 0 .. 1, at `ms` into a playback of this variant
inline float env_at(int variant, uint32_t ms) {
  Rec &r = rec();
  if (!r.have || r.env_n == 0) return 0.0f;
  if (variant < 0 || variant >= N_VARIANTS) variant = AS_RECORDED;
  const int e = (int) (ms * VARIANT_SPEED[variant] * ENV_HZ / 1000.0f);
  return e < 0 || e >= r.env_n ? 0.0f : r.env[e] / 255.0f;
}
inline const char *state_text() {
  switch (rec().state) {
    case READY: return "get ready";
    case LISTEN: return "listening";
    case WORKING: return "saving";
    case SAVED: return "saved";
    case TOO_QUIET: return rec().have ? "too quiet, kept the old one" : "too quiet, try again";
    default: return "empty";
  }
}

}  // namespace engine
