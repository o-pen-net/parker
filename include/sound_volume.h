// The volume setting in per cent (0 to 120) as the player's own volume (0 to 1). The player's scale is 49 dB long
// (0 = silent end, 1 = the sound as stored). The sounds are stored 9 dB louder than the level the setting was first
// made for, so the old 100 % lies 9 dB below the top: 100 % -> 1 - 9/49 = 0.816, and every per cent is still 0.49 dB,
// so 118 % and more are the top (9 dB of boost). Below 25 % the line would reach silence at 18 %; there it is bent to
// reach silence at 0 % instead, so the lowest settings stay usable.
#pragma once

namespace soundvol {

inline float volume_for(float percent) {
  if (!(percent > 0.0f)) return 0.0f;
  const float knee = 25.0f, shift = 9.0f / 49.0f;
  float v = percent >= knee ? percent / 100.0f - shift : percent * (knee / 100.0f - shift) / knee;
  return v > 1.0f ? 1.0f : v;
}

}  // namespace soundvol
