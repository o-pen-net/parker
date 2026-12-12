// The same setup details on each screen, even if only one eye is fitted.
// Four dots across leave room for twelve big characters. Preserve case in the network name.
#pragma once
#include <cstdint>
#include <cstring>

namespace eye_status {

inline uint32_t glyph(char ch) {
  // One hex digit per row, top to bottom.
  static constexpr char letters[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZaeghikprstu";
  static constexpr uint32_t rows[] = {
    0x6999996,0x2622227,0x691248f,0xe11611e,0x1359f11,0xf88e11e,0x688e996,0xf112244,0x6996996,0x6997116,
    0x699f999,0xe99e99e,0x6988896,0xe99999e,0xf88e88f,0xf88e888,0x698b996,0x999f999,0x7222227,0x1111196,
    0x99acaa9,0x888888f,0x9ff9999,0x9ddbb99,0x6999996,0xe99e888,0x69999a5,0xe99ea99,0x698611e,0xf222222,
    0x9999996,0x9999966,0x9999ff9,0x9996999,0x9996222,0xf11248f,
    0x0061797,0x0069f86,0x0079716,0x88e9999,0x2022222,0x889aca9,0x00e99e8,0x00bca88,0x007861e,0x04e4443,0x0099997
  };
  static_assert(sizeof(letters) == sizeof(rows) / sizeof(rows[0]) + 1);
  const char *p = std::strchr(letters, ch);
  return p && ch ? rows[p - letters] : 0;
}

using esphome::display::Display;
using esphome::display::COLOR_OFF;
inline void text(Display &it, const char *s, int x, int y, int scale) {
  for (; *s; ++s, x += 5 * scale) {
    const uint32_t bits = glyph(*s);
    for (int i = 0; i < 28; i++)
      if (bits & (1u << (27 - i))) it.filled_rectangle(x + i % 4 * scale, y + i / 4 * scale, scale, scale);
  }
}
inline void setup(Display &it, const char *name, const char *password, bool unlocked) {
  const int n = std::strlen(name), size = n <= 12 ? 2 : 1;
  // Leave the top 26 rows for the update code when the setup network and workshop are both open.
  text(it, name, (128 - (5 * n - 1) * size) / 2, unlocked ? 27 : 14, size);
  text(it, "PASSWORD", 44, unlocked ? 42 : 32, 1);
  text(it, password, (128 - (10 * int(std::strlen(password)) - 2)) / 2, unlocked ? 50 : 45, 2);
}
// Draw last so games, films and the speaker test cannot cover these signs.
inline void signs(Display &it, bool unlocked, bool mic, const char *code) {
  if (unlocked) {
    it.filled_rectangle(0, 0, code ? 82 : 36, code ? 26 : 13, COLOR_OFF);
    it.rectangle(5, 1, 7, 7);
    it.filled_rectangle(6, 4, 7, 4, COLOR_OFF);
    it.filled_rectangle(1, 6, 9, 6);
    text(it, "OPEN", 15, 3, 1);
    if (code) {
      text(it, "UPDATE", 45, 3, 1);
      text(it, code, 2, 12, 2);
    }
  }
  if (mic) {
    it.filled_rectangle(119, 0, 9, 9, COLOR_OFF);
    it.filled_circle(123, 4, 2);
  }
}

}  // namespace eye_status
