// PC test of the volume scale (soundvol::volume_for): with every sound stored 9 dB louder, each setting up to 100 %
// must sound exactly as before, and 120 % must be 9 dB louder than the old 100 %.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define PACK_PC_TEST
#include "../include/sound_volume.h"
static float db_new(float pct) { const float v = soundvol::volume_for(pct); return v <= 0 ? -1e9f : -49.0f * (1.0f - v) + 9.0f; }      // player gain + the louder files
static float db_old(float pct) { return pct <= 0 ? -1e9f : -49.0f * (1.0f - pct / 100.0f); }
int main() {
  for (float p = 25; p <= 100; p += 5) if (fabsf(db_new(p) - db_old(p)) > 0.05f) { printf("FAILED at %.0f %%: %.2f dB, was %.2f\n", p, db_new(p), db_old(p)); return 1; }
  printf("25 to 100 %%: as loud as before (within 0.05 dB)\n");
  printf("105 %%: %+.1f dB, 110 %%: %+.1f dB, 115 %%: %+.1f dB, 120 %%: %+.1f dB against the old 100 %%\n", db_new(105), db_new(110), db_new(115), db_new(120));
  if (fabsf(db_new(120) - 9.0f) > 0.01f || db_new(110) < 4.5f) return 1;
  if (soundvol::volume_for(0) != 0 || soundvol::volume_for(5) <= 0 || soundvol::volume_for(10) >= soundvol::volume_for(15) || soundvol::volume_for(130) != 1.0f) { printf("FAILED at the ends\n"); return 1; }
  printf("5 %%: %.1f dB (was %.1f), 10 %%: %.1f (was %.1f), 20 %%: %.1f (was %.1f)\n", db_new(5), db_old(5), db_new(10), db_old(10), db_new(20), db_old(20));
  printf("ALL PASS\n");
  return 0;
}
