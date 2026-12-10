// PC test of engine_rec.h: a made-up "brrrm" (quiet room, 0.6 s of thinking, 1.1 s of a 140 Hz buzz with a wobble,
// then quiet) is fed in as the microphone would deliver it; the take must end early, be cut to the sound, sit at the
// garage's loudness, and come out as a valid WAV in three speeds. Also: a silent take must be refused.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "../include/engine_rec.h"

static uint32_t now = 0;
static std::vector<uint8_t> chunk(double t0, bool voice_on, double amp, unsigned &seed) {
  std::vector<uint8_t> d(512 * 4);
  int32_t *s = (int32_t *) d.data();
  for (int i = 0; i < 512; i++) {
    const double t = t0 + i / 16000.0;
    seed = seed * 1664525u + 1013904223u;
    double v = ((seed >> 8) / 16777216.0 - 0.5) * 2 * 0.0006;                 // room noise, about -67 dBFS
    v += 0.004;                                                                // a constant offset, as the mic has
    if (voice_on) v += amp * (0.6 + 0.4 * sin(2 * M_PI * 7 * t)) * (sin(2 * M_PI * 140 * t) > 0 ? 1 : -1) * 0.7;
    s[i] = (int32_t) (v * 2147483647.0);
  }
  return d;
}
static int run(bool with_voice, double amp) {
  engine::Rec &r = engine::rec();
  unsigned seed = 7;
  double t = 0;
  for (int i = 0; i < 40; i++) { now += 32; engine::feed(chunk(t, false, 0, seed), now); t += 0.032; }   // the room before
  assert(engine::arm(now));
  uint32_t t_listen = 0;
  for (int i = 0; i < 400; i++) {
    now += 32; t += 0.032;
    const bool listening = r.state == engine::LISTEN;
    if (listening && !t_listen) t_listen = now;
    const double since = t_listen ? (now - t_listen) / 1000.0 : -1;
    engine::feed(chunk(t, with_voice && since > 0.6 && since < 1.7, amp, seed), now + 3);      // the mic task read the clock a little later
    engine::tick(now, false);
    if (r.state == engine::SAVED || r.state == engine::TOO_QUIET) {
      printf("  ended %.2f s after the microphone opened: %s\n", (now - t_listen) / 1000.0, engine::state_text());
      return r.state;
    }
  }
  return -1;
}
int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  printf("quiet voice (-44 dBFS at the mic):\n");
  assert(run(true, 0.009) == engine::SAVED);
  engine::Rec &r = engine::rec();
  const double len = r.saved_n / 16000.0;
  int peak = 0; const int16_t *pcm = r.take;
  for (int i = 0; i < r.saved_n; i++) { const int a = abs(pcm[i]); if (a > peak) peak = a; }
  printf("  take %.2f s, peak %.1f dBFS, loudness curve %d points\n", len, 20 * log10(peak / 32768.0), r.env_n);
  assert(len > 1.1 && len < 1.5);                                   // 1.1 s of sound + 60 ms before + 160 ms after
  assert(fabs(20 * log10(peak / 32768.0) + 9.9) < 0.6);
  const esphome::audio::AudioFile *prev = nullptr;
  for (int v = 0; v < engine::N_VARIANTS; v++) {
    const esphome::audio::AudioFile *f = engine::sound(v);
    assert(f && f != prev && memcmp(f->data, "RIFF", 4) == 0 && memcmp(f->data + 8, "WAVEfmt ", 8) == 0);     // the two buffers take turns
    const uint32_t rate = f->data[24] | f->data[25] << 8 | f->data[26] << 16;
    const uint32_t samples = (f->length - engine::HDR) / 2;
    printf("  variant %d: %u Hz, %u samples = %u ms (length_ms says %u)\n", v, rate, samples, samples * 1000 / rate, engine::length_ms(v));
    assert(rate == 44100);                                          // always the amplifier's rate
    assert(abs((int) (samples * 1000 / rate) - (int) engine::length_ms(v)) <= 2);
    const int16_t *o = (const int16_t *) (f->data + engine::HDR); int pk = 0;
    for (uint32_t i = 0; i < samples; i++) { const int a2 = abs(o[i]); if (a2 > pk) pk = a2; }
    assert(fabs(20 * log10(pk / 32768.0) + 9.9) < 1.5);            // the curve through the samples may overshoot a little
    char name[96]; snprintf(name, sizeof(name), "out_engine_%d.wav", v);
    FILE *fo = fopen(name, "wb"); fwrite(f->data, 1, f->length, fo); fclose(fo);
    prev = f;
  }
  assert(engine::length_ms(engine::LORRY) > engine::length_ms(0) * 13 / 10 && engine::length_ms(engine::SCOOTER) < engine::length_ms(0) * 8 / 10);
  assert(engine::env_at(0, 300) > 0.3f && engine::env_at(0, 5000) == 0.0f);
  printf("loud voice (-20 dBFS at the mic, clips the 16-bit copy? it must not):\n");
  assert(run(true, 0.14) == engine::SAVED);
  peak = 0; for (int i = 0; i < r.saved_n; i++) { const int a = abs(pcm[i]); if (a > peak) peak = a; }
  printf("  peak %.1f dBFS\n", 20 * log10(peak / 32768.0));
  assert(fabs(20 * log10(peak / 32768.0) + 9.9) < 0.6);
  printf("nobody says anything:\n");
  assert(run(false, 0) == engine::TOO_QUIET);
  assert(r.have && engine::sound(0));                               // the earlier take is kept
  printf("a steady hum in the room (-52 dBFS), nobody says anything:\n");
  { unsigned seed = 5; double tt = 0; engine::Rec &q = engine::rec();
    for (int i = 0; i < 60; i++) { now += 32; std::vector<uint8_t> d(512 * 4); int32_t *s = (int32_t *) d.data();
      for (int k = 0; k < 512; k++) { seed = seed * 1664525u + 1013904223u; s[k] = (int32_t) ((0.0035 * sin(2 * M_PI * 100 * (tt + k / 16000.0)) + ((seed >> 8) / 16777216.0 - 0.5) * 0.001) * 2147483647.0); }
      engine::feed(d, now); tt += 0.032; }
    assert(engine::arm(now)); int res = -1;
    for (int i = 0; i < 400 && res < 0; i++) { now += 32; std::vector<uint8_t> d(512 * 4); int32_t *s = (int32_t *) d.data();
      for (int k = 0; k < 512; k++) { seed = seed * 1664525u + 1013904223u; s[k] = (int32_t) ((0.0035 * sin(2 * M_PI * 100 * (tt + k / 16000.0)) + ((seed >> 8) / 16777216.0 - 0.5) * 0.001) * 2147483647.0); }
      engine::feed(d, now + 2); tt += 0.032; engine::tick(now, false);
      if (q.state == engine::SAVED || q.state == engine::TOO_QUIET) res = q.state; }
    printf("  %s (loud line %.2f, room %.2f)\n", engine::state_text(), (double) q.loud_line, (double) q.slow);
    assert(res == engine::TOO_QUIET); }
  printf("ALL PASS\n");
  return 0;
}
