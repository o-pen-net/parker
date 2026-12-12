// Feed debounced touches and a clock, including over the 32-bit wrap.
#include <cassert>
#include <cstdio>
#include "../include/workshop.h"
#include "../components/garage_net/network_policy.h"

namespace esphome::display {
constexpr int COLOR_OFF = 0;
struct Display {
  bool ink[64][128]{};
  void filled_rectangle(int x, int y, int w, int h, int color = 1) {
    assert(x >= 0 && y >= 0 && x + w <= 128 && y + h <= 64);
    for (int row = y; row < y + h; ++row)
      for (int col = x; col < x + w; ++col) ink[row][col] = color;
  }
  void rectangle(int x, int y, int w, int h) { filled_rectangle(x, y, w, h); }
  void filled_circle(int x, int y, int r) { filled_rectangle(x - r, y - r, 2 * r + 1, 2 * r + 1); }
};
}
#include "../include/eye_status.h"

struct Mic {
  int listeners = 0;
  void start() { assert(listeners++ == 0); }
  void stop() { assert(--listeners == 0); }
};

int main() {
  using namespace workshop;
  Pads pads;
  auto touch = [&](uint32_t t, unsigned fingers) { return poll(pads, fingers & 1, fingers & 2, t); };
  assert(!unlocked(0));
  assert(touch(0, 3) == NONE && touch(6000, 3) == NONE && !unlocked(6000));
  assert(touch(6100, 0) == NONE);
  assert(touch(6200, 1) == NONE && touch(6350, 0) == DOORS);
  assert(touch(6400, 2) == NONE && touch(6550, 0) == STAR);
  for (int pad = 1; pad <= 2; ++pad) {
    const uint32_t t = pad * 20000;
    assert(touch(t, pad) == NONE && touch(t + 2999, pad) == NONE);
    assert(touch(t + 3000, pad) == ALL && touch(t + 3100, 3) == NONE);
    assert(touch(t + 9000, 3) == NONE && touch(t + 9100, 0) == NONE);
    assert(touch(t + 9200, pad) == NONE && touch(t + 9300, 3) == NONE);
    assert(touch(t + 14299, 3) == NONE && touch(t + 14300, pad) == NONE);
    assert(touch(t + 17700, pad) == NONE && touch(t + 18000, 0) == NONE);
    assert(!unlocked(t + 18000));
  }
  const uint32_t t = UINT32_MAX - 9000;
  assert(touch(t, 2) == NONE && touch(t + 200, 3) == NONE);
  assert(touch(t + 3000, 3) == NONE && touch(t + 5199, 3) == NONE);
  assert(touch(t + 5200, 3) == UNLOCK && unlocked(t + 5200));
  const uint32_t end = t + 5200 + OPEN_MS;
  assert(touch(end - 1, 3) == NONE && unlocked(end - 1));
  assert(!unlocked(end));  // Even before the next pad poll.
  assert(touch(end + 1, 3) == NONE && !unlocked(end + 1));
  assert(touch(end + 2, 1) == NONE && touch(end + 3, 0) == NONE);
  assert(!unlocked(t + 5200));  // no reopening at the next wrap
  assert(touch(UINT32_MAX - 100, 3) == NONE && touch(4899, 3) == UNLOCK);
  assert(touch(5000, 0) == NONE && touch(5500, 3) == NONE);
  assert(touch(10500, 3) == UNLOCK && unlocked(4899 + OPEN_MS));
  assert(!unlocked(10500 + OPEN_MS));

  Mic mic;
  listen(&mic, false);
  assert(mic.listeners == 0 && !listening.load());
  for (int i = 0; i < 50; i++) listen(&mic, true);
  assert(mic.listeners == 1 && listening.load());
  listen(&mic, false);
  listen(&mic, false);
  assert(mic.listeners == 0 && !listening.load());

  using esphome::display::Display;
  const char code[] = "AX6BPQ39";
  for (char c : esphome::garage_net::ALPHABET) assert(eye_status::glyph(c));
  for (const char *name : {"Parker", "Parker garage setup"}) {
    for (const char *p = name; *p; ++p) assert(*p == ' ' || eye_status::glyph(*p));
    Display screen;
    eye_status::setup(screen, name, "ABCDEFGHJKMN", false);
    screen = {};
    eye_status::setup(screen, name, "ABCDEFGHJKMN", true);
    const auto setup = screen;
    eye_status::signs(screen, true, true, code);
    for (int y = 27; y < 64; ++y)
      for (int x = 0; x < 128; ++x) assert(screen.ink[y][x] == setup.ink[y][x]);
    // All eight characters must fit under OPEN, including when setup details are also on screen.
    for (int i = 0; i < 8; ++i)
      for (int bit = 0; bit < 28; ++bit) {
        const bool on = eye_status::glyph(code[i]) & (1u << (27 - bit));
        assert(screen.ink[12 + bit / 4 * 2][2 + i * 10 + bit % 4 * 2] == on);
      }
  }
  for (bool open : {true, false}) {
    Display screen;
    eye_status::signs(screen, open, true, open ? nullptr : code);
    for (int y = 12; y < 26; ++y)
      for (bool pixel : screen.ink[y]) assert(!pixel);
  }
  puts("Pad gestures, workshop timeout, microphone listener count and eye labels passed.");
}
