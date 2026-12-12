// PC build of the garage's light code, to look at every effect, scene and show without the board.
//   host effects <seconds>        -> frames of every effect on every strip
//   host scenes <seconds>         -> frames of every scene, 22 LEDs in line order
//   host show <index> <cue file> [<gate file>]
//                                 -> frames of one show; its door, gate and eye cues go to <cue file> (text),
//                                    the star gate's position per frame to <gate file>
// Output: raw bytes on stdout (25 frames a second, r g b per LED), a text header line first.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
namespace esphome {
struct Color {
  uint8_t r = 0, g = 0, b = 0, w = 0;
  constexpr Color() {}
  constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_) : r(r_), g(g_), b(b_) {}
};
}  // namespace esphome
#include "../include/lights_fx.h"
#include "../include/show_engine.h"
#if __has_include("../include/show_data.h")
#include "../include/show_data.h"
#define HAVE_SHOWS 1
#endif

struct Leds {
  esphome::Color px[fx::MAX_LED]; int n;
  int size() const { return n; }
  esphome::Color &operator[](int i) { return px[i]; }
};
static const int FPS = 25;

int main(int argc, char **argv) {
  if (argc < 2) return 1;
  Leds strips[fx::N_STRIPS];
  for (int s = 0; s < fx::N_STRIPS; s++) strips[s].n = fx::MAP[s].n;
  const esphome::Color cur(255, 120, 0);
  if (!strcmp(argv[1], "effects")) {
    const int secs = argc > 2 ? atoi(argv[2]) : 10, frames = secs * FPS;
    printf("effects %d %d %d\n", fx::E_TOGETHER, fx::N_STRIPS, frames);
    for (int e = 0; e < fx::E_TOGETHER; e++)
      for (int s = 0; s < fx::N_STRIPS; s++)
        for (int f = 0; f < frames; f++) {
          fx::run(strips[s], s, e, cur, f == 0, 100000 + f * 1000 / FPS, 1.0f);
          for (int i = 0; i < fx::MAX_LED; i++) { esphome::Color c = i < strips[s].n ? strips[s][i] : esphome::Color(); fputc(c.r, stdout); fputc(c.g, stdout); fputc(c.b, stdout); }
        }
  } else if (!strcmp(argv[1], "scenes")) {
    const int secs = argc > 2 ? atoi(argv[2]) : 12, frames = secs * FPS;
    printf("scenes %d %d %d\n", fx::N_SCENES, fx::RING, frames);
    for (int sc = 0; sc < fx::N_SCENES; sc++)
      for (int f = 0; f < frames; f++) {
        uint8_t line[fx::RING * 3];
        for (int s = 0; s < fx::N_STRIPS; s++) {
          fx::scene(strips[s], s, sc, 100000 + f * 1000 / FPS, 1.0f);
          for (int i = 0; i < strips[s].n; i++) { int g = fx::ring(s, i); line[g * 3] = strips[s][i].r; line[g * 3 + 1] = strips[s][i].g; line[g * 3 + 2] = strips[s][i].b; }
        }
        fwrite(line, 1, sizeof line, stdout);
      }
  }
#ifdef HAVE_SHOWS
  else if (!strcmp(argv[1], "show")) {
    if (argc < 4) { fprintf(stderr, "use: host show <index> <cue file> [<gate file>]\n"); return 1; }
    const int idx = atoi(argv[2]);
    if (idx < 0 || idx >= shows::N_SHOWS || !shows::SHOWS[idx].n_cues) return 2;
    FILE *ev = fopen(argv[3], "w");
    FILE *gf = argc > 4 ? fopen(argv[4], "wb") : nullptr;       // the star gate's position per frame, 0 .. 200
    uint32_t now = 5000;
    const uint32_t t0 = now;
    shows::start(&shows::SHOWS[idx], now);
    bool done = false; int frame = 0;
    printf("show %d\n", idx);
    while (!done && now - t0 < 400000) {
      for (int k = frame ? 1 : 0; k >= 0; k--) {    // the board polls every 20 ms: 20 ms ago and now, then draw
        shows::Cue c;
        while (shows::poll(now - k * 20, c)) {
          fprintf(ev, "%u %d %d\n", now - k * 20 - t0, c.kind, c.a);
          if (c.kind == shows::K_GATE_POS) shows::gate_go(now - k * 20, c.a);
          if (c.kind == shows::K_END) done = true;
        }
      }
      for (int s = 0; s < fx::N_STRIPS; s++) {      // strip order: bays, star, roof star, roof back (LED 0 first)
        fx::run(strips[s], s, fx::E_TOGETHER, cur, frame == 0, now, 1.0f);
        for (int i = 0; i < strips[s].n; i++) { fputc(strips[s][i].r, stdout); fputc(strips[s][i].g, stdout); fputc(strips[s][i].b, stdout); }
      }
      if (gf) fputc((int) (shows::gate_now(now) * 200.0f + 0.5f), gf);
      now += 1000 / FPS; frame++;
    }
    fclose(ev);
    if (gf) fclose(gf);
  }
#endif
  return 0;
}
