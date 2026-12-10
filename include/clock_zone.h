// The clock's time zone, set on the control page ("Setup: time zone"): from the weather place, or a fixed offset.
//
// From the weather place: every weather reply (weather.h, open-meteo with timezone=auto) carries the place's offset
// from UTC in seconds, summer time included, and the zone's name. The last offset is kept on the board, so the clock
// is right straight after a restart; with no place set, or before the first reply, the clock shows UTC.
// A fixed offset is used as it is, with no summer time.
// parker.yaml applies the offset in force to ESPHome's clock (time::set_global_tz), which every reading of the local
// time goes through: the clock screens, the hourly act, "Parker time". No chip code here, so the PC tests build it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace clockzone {

// The choices, in the order of the select's options: 0 = from the weather place, then these offsets in minutes
// (every offset from UTC-12 to UTC+14 that a zone uses today, in winter or in summer).
static const int16_t FIXED_MIN[] = {-720, -660, -600, -570, -540, -480, -420, -360, -300, -240, -210, -180, -150, -120,
                                    -60, 0, 60, 120, 180, 210, 240, 270, 300, 330, 345, 360, 390, 420, 480, 525, 540, 570,
                                    600, 630, 660, 720, 765, 780, 825, 840};
static const int N_FIXED = sizeof(FIXED_MIN) / sizeof(FIXED_MIN[0]);
static const char *const FROM_PLACE = "From the weather place";
static const int32_t MIN_SECS = -12 * 3600, MAX_SECS = 14 * 3600;

// "UTC", "UTC+1", "UTC+5:30", "UTC-9:30"
inline void label(int32_t secs, char *out, size_t n) {
  if (secs == 0) { snprintf(out, n, "UTC"); return; }
  const int32_t a = secs < 0 ? -secs : secs, h = a / 3600, m = a % 3600 / 60;
  if (m) snprintf(out, n, "UTC%c%d:%02d", secs < 0 ? '-' : '+', (int) h, (int) m);
  else snprintf(out, n, "UTC%c%d", secs < 0 ? '-' : '+', (int) h);
}
// the option text of choice i (0 .. N_FIXED)
inline const char *option(int i) {
  static char s[16];
  if (i <= 0 || i > N_FIXED) return FROM_PLACE;
  label(FIXED_MIN[i - 1] * 60, s, sizeof(s));
  return s;
}

// The place's offset and the zone's name from a weather reply. False if the reply has no usable offset (missing,
// not a whole number, cut off, out of range, or not in whole minutes); `zone` is then left empty.
inline bool offset_of(const char *body, int32_t &secs, char *zone, size_t n) {
  if (n) zone[0] = 0;
  if (!body) return false;
  const char *p = strstr(body, "\"utc_offset_seconds\":");
  if (!p) return false;
  p += strlen("\"utc_offset_seconds\":");
  while (*p == ' ') p++;
  char *end = nullptr;
  const long v = strtol(p, &end, 10);
  if (end == p || (*end != ',' && *end != '}')) return false;
  if (v < MIN_SECS || v > MAX_SECS || v % 60) return false;
  secs = (int32_t) v;
  const char *z = strstr(body, "\"timezone\":\"");
  if (z && n) {
    z += strlen("\"timezone\":\"");
    size_t k = 0;
    while (z[k] && z[k] != '"' && k + 1 < n) {
      const char c = z[k];
      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '_' || c == '-' || c == '+')) break;
      zone[k] = c; k++;
    }
    zone[z[k] == '"' ? k : 0] = 0;                     // a name cut short or with odd characters is not shown
  }
  return true;
}

// The place's offset as kept on the board (parker.yaml stores `have` and `secs` and restores them at the start; the
// zone's name lives only until the next restart).
struct Place {
  bool have = false;
  int32_t secs = 0;
  char zone[40] = "";
};
inline Place &place() { static Place p; return p; }

// One step from the main loop. `placed`: a place is set. `fresh`: a weather reply has just arrived, with or without
// an offset. A reply's offset replaces the kept one; no place set forgets it. True if `have` or `secs` changed (to be
// saved).
inline bool keep(Place &p, bool placed, bool fresh, bool has_offset, int32_t secs, const char *zone) {
  const bool had = p.have; const int32_t was = p.secs;
  if (!placed) { p.have = false; p.secs = 0; p.zone[0] = 0; }
  else if (fresh && has_offset) {
    p.have = true; p.secs = secs;
    strncpy(p.zone, zone ? zone : "", sizeof(p.zone) - 1); p.zone[sizeof(p.zone) - 1] = 0;
  }
  return p.have != had || p.secs != was;
}

enum Source : uint8_t { FIXED = 0, PLACE, NO_PLACE, NO_REPLY };
struct InForce {
  int32_t secs;
  uint8_t source;
};
// what the clock uses: `choice` is the select's index (0 = from the weather place; anything unknown counts as 0)
inline InForce in_force(int choice, bool placed, const Place &p) {
  if (choice >= 1 && choice <= N_FIXED) return {(int32_t) FIXED_MIN[choice - 1] * 60, FIXED};
  if (!placed) return {0, NO_PLACE};
  if (!p.have) return {0, NO_REPLY};
  return {p.secs, PLACE};
}

// for the control page ("Clock: time zone")
inline const char *text(const InForce &f, const char *zone) {
  static char s[96];
  char l[16];
  label(f.secs, l, sizeof(l));
  switch (f.source) {
    case FIXED: snprintf(s, sizeof(s), "%s, fixed (no summer time)", l); break;
    case PLACE:
      if (zone && zone[0]) snprintf(s, sizeof(s), "%s, from the weather place (%s)", l, zone);
      else snprintf(s, sizeof(s), "%s, from the weather place", l);
      break;
    case NO_PLACE: snprintf(s, sizeof(s), "no place set: the clock shows UTC"); break;
    default: snprintf(s, sizeof(s), "no weather reply yet: the clock shows UTC"); break;
  }
  return s;
}

}  // namespace clockzone
