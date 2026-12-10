// Eyes for the garage: one eye per small screen (128 x 64), white shapes on black.
// Each screen calls eyes::draw() with its own side, so the two eyes can differ (wink, angry, cross-eyed ...).
// Coordinates: x grows to the viewer's right, y grows down. "Inner" = toward the other eye.
#pragma once
#include <cmath>

namespace eyes {

using esphome::display::Display;
using esphome::display::COLOR_ON;
using esphome::display::COLOR_OFF;

// modes; the order matches the select "Eyes" in parker.yaml (index = mode)
enum Mode { AUTO = 0, DEMO, LOOK, HAPPY, WINK, SURPRISED, LOVE, ANGRY, SAD, SLEEPY, CROSS, DIZZY, N_MODES };
static const int DEMO_FIRST = LOOK, DEMO_STEP_MS = 3200;

// rounded bar ("pill"), centre (cx, cy), w x h
inline void pill(Display &it, int cx, int cy, int w, int h) {
  if (h < 2) h = 2;
  int r = h < 24 ? h / 2 : 12;
  if (r > w / 2) r = w / 2;
  const int x0 = cx - w / 2, y0 = cy - h / 2;
  it.filled_rectangle(x0 + r, y0, w - 2 * r, h);
  it.filled_rectangle(x0, y0 + r, w, h - 2 * r > 0 ? h - 2 * r : 1);
  if (r > 1) {
    it.filled_circle(x0 + r, y0 + r, r);
    it.filled_circle(x0 + w - r - 1, y0 + r, r);
    it.filled_circle(x0 + r, y0 + h - r - 1, r);
    it.filled_circle(x0 + w - r - 1, y0 + h - r - 1, r);
  }
}

inline void heart(Display &it, int cx, int cy, int s) {          // s ~ 10 .. 14
  it.filled_circle(cx - s, cy - s / 2, s);
  it.filled_circle(cx + s, cy - s / 2, s);
  it.filled_triangle(cx - 2 * s, cy - s / 3, cx + 2 * s, cy - s / 3, cx, cy + 2 * s);
}

inline void zed(Display &it, int x, int y, int s) {             // a small "z", top-left at (x, y)
  for (int k = 0; k < 2; k++) {
    it.line(x, y + k, x + s, y + k);
    it.line(x + s, y + k, x, y + s + k);
    it.line(x, y + s + k, x + s, y + s + k);
  }
}

// one eye. left: this screen is the viewer's left eye. t: ms. blink: both eyes blink now.
// awake: something is open. dx: auto look direction (+ = viewer's right). react: auto reaction mode (or AUTO).
inline void draw(Display &it, bool left, int mode, uint32_t t, bool blink, bool awake, int dx, int react) {
  const int inner = left ? 1 : -1;                               // +x is toward the nose for the left eye
  if (mode == DEMO) mode = DEMO_FIRST + (int) ((t / DEMO_STEP_MS) % (N_MODES - DEMO_FIRST));
  if (mode == AUTO && react != AUTO) mode = react;
  const float s = (t % 100000) / 1000.0f;                       // seconds, for movement
  const int cx = 64, cy = 32;
  switch (mode) {
    case LOOK: {                                                 // left, right, up, down, centre
      static const int path[5][2] = {{-26, 0}, {26, 0}, {0, -12}, {0, 12}, {0, 0}};
      const int k = (int) (s / 0.7f) % 5;
      pill(it, cx + path[k][0], cy + path[k][1], 40, blink ? 4 : 44);
      break;
    }
    case HAPPY: {                                                // upward arcs  ^ ^
      const int b = (int) (3 * std::sin(s * 6));
      it.filled_circle(cx, cy + 10 + b, 24);
      it.filled_circle(cx, cy + 20 + b, 24, COLOR_OFF);
      break;
    }
    case WINK: {                                                 // the left eye winks, the right stays open
      const bool shut = left && ((int) (s / 0.9f) % 2 == 0);
      pill(it, cx, cy, 40, shut ? 4 : 48);
      break;
    }
    case SURPRISED: {                                            // big round eyes that pop
      const int r = 24 + (int) (3 * std::sin(s * 8));
      it.filled_circle(cx, cy, r);
      break;
    }
    case LOVE: {                                                 // beating hearts
      const float beat = std::fabs(std::sin(s * 3.5f));
      heart(it, cx, cy - 2, 10 + (int) (3 * beat));
      break;
    }
    case ANGRY: {                                                // top slopes down toward the nose
      pill(it, cx, cy + 2, 44, blink ? 4 : 44);
      const int xo = cx - inner * 24, xi = cx + inner * 24;      // outer and inner edge
      it.filled_triangle(xo, cy - 24, xi, cy - 24, xi, cy + 2, COLOR_OFF);
      break;
    }
    case SAD: {                                                  // top slopes down to the outside, eye drifts down
      pill(it, cx, cy + 6, 44, blink ? 4 : 40);
      const int xo = cx - inner * 24, xi = cx + inner * 24;
      it.filled_triangle(xi, cy - 16, xo, cy - 16, xo, cy + 8, COLOR_OFF);
      break;
    }
    case SLEEPY: {                                               // dozing: slowly closes, snaps open, z's rise
      const float p = std::fmod(s, 4.0f) / 4.0f;
      const int h = p < 0.85f ? (int) (24 - 22 * p / 0.85f) : 26;
      pill(it, cx, cy + 8, 44, h);
      if (!left) {
        const int rise = (int) (std::fmod(s, 2.0f) * 10);
        zed(it, 100, 22 - rise, 7);
        zed(it, 112, 12 - rise, 5);
      }
      break;
    }
    case CROSS: {                                                // both look at the nose
      pill(it, cx + inner * 24, cy + 4, 34, blink ? 4 : 40);
      break;
    }
    case DIZZY: {                                                // circling, the two eyes out of step
      const float a = s * 5 + (left ? 0 : 3.14159f);
      pill(it, cx + (int) (20 * std::cos(a)), cy + (int) (10 * std::sin(a)), 34, 34);
      break;
    }
    default: {                                                   // AUTO: half shut when all is closed, wide and
      const int h = blink ? 4 : (awake ? 52 : 26);               // looking toward whatever is open
      pill(it, cx + dx, cy, 40, h);
      break;
    }
  }
}

}  // namespace eyes
