// PC test of clock_zone.h, the clock's time zone: the offset and the zone's name from real weather replies (fetched
// 2026-12-10 from open-meteo (weather data by Open-Meteo.com, CC BY 4.0, see THIRD_PARTY.md) for New York, Kolkata, Kathmandu, Adelaide and St. John's, and the Greenwich reply of
// test_weather.cpp), replies without a usable offset, the choices of "Setup: time zone" (and that parker.yaml lists
// the same options, if its path is given), the kept offset across a restart, place or fixed, and a cleared place.
//   g++ -std=gnu++17 -Wall -Wextra -O1 -Itests/stubs -o test_clock_zone tests/test_clock_zone.cpp && ./test_clock_zone parker.yaml
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../include/weather.h"
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)
static const char *NEWYORK = "{\"latitude\":40.710335,\"longitude\":-73.99308,\"generationtime_ms\":0.247955322265625,\"utc_offset_seconds\":-18000,\"timezone\":\"America/New_York\",\"timezone_abbreviation\":\"GMT-5\",\"elevation\":27.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2""\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},\"current\":{\"time\":\"2026-12-10T14:30\",\"interval\":900,\"temperature_2m\":10.6,\"weather_code\":1,\"is_day\":1,\"wind_speed_10m\":7.4},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2""\xB0""C\",\"temperature_2m_min\":\"\xC2""\xB0""C\"},\"daily\":{\"time\":[\"2026-12-10\"],\"temperature_2m_max\":[10.6],\"temperature_2m_min\":[2.2]}}";
static const char *KOLKATA = "{\"latitude\":22.601053,\"longitude\":88.31776,\"generationtime_ms\":0.14734268188476562,\"utc_offset_seconds\":19800,\"timezone\":\"Asia/Kolkata\",\"timezone_abbreviation\":\"GMT+5:30\",\"elevation\":12.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2""\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},\"current\":{\"time\":\"2026-12-11T01:00\",\"interval\":900,\"temperature_2m\":19.6,\"weather_code\":0,\"is_day\":0,\"wind_speed_10m\":3.1},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2""\xB0""C\",\"temperature_2m_min\":\"\xC2""\xB0""C\"},\"daily\":{\"time\":[\"2026-12-11\"],\"temperature_2m_max\":[27.7],\"temperature_2m_min\":[18.0]}}";
static const char *KATHMANDU = "{\"latitude\":27.732864,\"longitude\":85.34831,\"generationtime_ms\":0.14293193817138672,\"utc_offset_seconds\":20700,\"timezone\":\"Asia/Kathmandu\",\"timezone_abbreviation\":\"GMT+5:45\",\"elevation\":1312.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2""\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},\"current\":{\"time\":\"2026-12-11T01:15\",\"interval\":900,\"temperature_2m\":6.9,\"weather_code\":45,\"is_day\":0,\"wind_speed_10m\":5.3},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2""\xB0""C\",\"temperature_2m_min\":\"\xC2""\xB0""C\"},\"daily\":{\"time\":[\"2026-12-11\"],\"temperature_2m_max\":[17.6],\"temperature_2m_min\":[5.4]}}";
static const char *ADELAIDE = "{\"latitude\":-34.90334,\"longitude\":138.5406,\"generationtime_ms\":0.1766681671142578,\"utc_offset_seconds\":37800,\"timezone\":\"Australia/Adelaide\",\"timezone_abbreviation\":\"GMT+10:30\",\"elevation\":47.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2""\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},\"current\":{\"time\":\"2026-12-11T06:00\",\"interval\":900,\"temperature_2m\":13.3,\"weather_code\":3,\"is_day\":1,\"wind_speed_10m\":2.2},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2""\xB0""C\",\"temperature_2m_min\":\"\xC2""\xB0""C\"},\"daily\":{\"time\":[\"2026-12-11\"],\"temperature_2m_max\":[29.8],\"temperature_2m_min\":[13.1]}}";
static const char *STJOHNS = "{\"latitude\":47.557117,\"longitude\":-52.697357,\"generationtime_ms\":0.15604496002197266,\"utc_offset_seconds\":-12600,\"timezone\":\"America/St_Johns\",\"timezone_abbreviation\":\"GMT-3:30\",\"elevation\":4.0,\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2""\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},\"current\":{\"time\":\"2026-12-10T16:00\",\"interval\":900,\"temperature_2m\":0.3,\"weather_code\":3,\"is_day\":1,\"wind_speed_10m\":22.0},\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2""\xB0""C\",\"temperature_2m_min\":\"\xC2""\xB0""C\"},\"daily\":{\"time\":[\"2026-12-10\"],\"temperature_2m_max\":[1.2],\"temperature_2m_min\":[-0.4]}}";
static const char *GREENWICH = "{\"latitude\":51.472404,\"longitude\":0.011566162,\"generationtime_ms\":0.118,\"utc_offset_seconds\":0,\"timezone\":\"Europe/London\",\"timezone_abbreviation\":\"GMT\",\"elevation\":17.0,"
  "\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},"
  "\"current\":{\"time\":\"2026-12-05T19:45\",\"interval\":900,\"temperature_2m\":8.6,\"weather_code\":3,\"is_day\":0,\"wind_speed_10m\":3.2},"
  "\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2\xB0""C\",\"temperature_2m_min\":\"\xC2\xB0""C\"},\"daily\":{\"time\":[\"2026-12-05\"],\"temperature_2m_max\":[9.5],\"temperature_2m_min\":[8.3]}}";
using namespace clockzone;
static std::string lab(int32_t s) { char b[16]; label(s, b, sizeof(b)); return b; }
int main(int argc, char **argv) {
  // offsets and names from real replies, through the weather reader as on the board
  struct R { const char *body; int32_t secs; const char *zone; } real[] = {
    {GREENWICH, 0, "Europe/London"}, {NEWYORK, -18000, "America/New_York"}, {KOLKATA, 19800, "Asia/Kolkata"},
    {KATHMANDU, 20700, "Asia/Kathmandu"}, {ADELAIDE, 37800, "Australia/Adelaide"}, {STJOHNS, -12600, "America/St_Johns"}};
  for (const R &r : real) {
    sky::Info i;
    CHECK(sky::parse(r.body, i) && i.have);
    CHECK(i.has_offset && i.utc_offset == r.secs && !strcmp(i.zone, r.zone));
    printf("%-20s %6d s  %s\n", i.zone, (int) i.utc_offset, lab(i.utc_offset).c_str());
  }
  CHECK(lab(0) == "UTC" && lab(3600) == "UTC+1" && lab(-18000) == "UTC-5" && lab(19800) == "UTC+5:30" && lab(20700) == "UTC+5:45" &&
        lab(-12600) == "UTC-3:30" && lab(-34200) == "UTC-9:30" && lab(50400) == "UTC+14" && lab(-43200) == "UTC-12");
  // no usable offset: the weather is still taken, the clock is not touched
  int32_t s = 777; char z[40] = "x";
  const char *no_offset = "{\"current\":{\"temperature_2m\":-12.4,\"weather_code\":73,\"is_day\":1,\"wind_speed_10m\":0.0},\"daily\":{\"temperature_2m_max\":[-3.0],\"temperature_2m_min\":[-15.5]}}";
  { sky::Info i; CHECK(sky::parse(no_offset, i) && i.have && !i.has_offset && i.utc_offset == 0 && !i.zone[0]); }
  CHECK(!offset_of(no_offset, s, z, sizeof(z)) && s == 777 && !z[0]);
  CHECK(!offset_of("{\"utc_offset_seconds\":null,\"timezone\":\"Europe/Paris\"}", s, z, sizeof(z)) && s == 777);
  CHECK(!offset_of("{\"utc_offset_seconds\":36", s, z, sizeof(z)) && s == 777);                       // cut off inside the number
  CHECK(!offset_of("{\"utc_offset_seconds\":3600.5,\"timezone\":\"X\"}", s, z, sizeof(z)) && s == 777);
  CHECK(!offset_of("{\"utc_offset_seconds\":54000,\"timezone\":\"X\"}", s, z, sizeof(z)) && s == 777);    // UTC+15: no such zone
  CHECK(!offset_of("{\"utc_offset_seconds\":-46800,\"timezone\":\"X\"}", s, z, sizeof(z)) && s == 777);   // UTC-13
  CHECK(!offset_of("{\"utc_offset_seconds\":3601,\"timezone\":\"X\"}", s, z, sizeof(z)) && s == 777);     // not whole minutes
  CHECK(!offset_of(nullptr, s, z, sizeof(z)) && !offset_of("", s, z, sizeof(z)));
  CHECK(offset_of("{\"utc_offset_seconds\":3600}", s, z, sizeof(z)) && s == 3600 && !z[0]);              // no name: offset alone
  CHECK(offset_of("{\"utc_offset_seconds\":3600,\"timezone\":\"Europe/Par", s, z, sizeof(z)) && !z[0]);  // a name cut short is not shown
  CHECK(offset_of("{\"utc_offset_seconds\":3600,\"timezone\":\"<b>\"}", s, z, sizeof(z)) && !z[0]);      // nor one with odd characters
  // the choices: 0 = from the weather place, then the fixed offsets, in order, all different
  CHECK(N_FIXED == 40 && !strcmp(option(0), "From the weather place") && !strcmp(option(1), "UTC-12") && !strcmp(option(N_FIXED), "UTC+14"));
  std::vector<std::string> opts;
  for (int i = 0; i <= N_FIXED; i++) opts.push_back(option(i));
  for (int i = 2; i <= N_FIXED; i++) CHECK(FIXED_MIN[i - 1] > FIXED_MIN[i - 2]);
  for (const char *want : {"UTC-9:30", "UTC-3:30", "UTC-2:30", "UTC", "UTC+3:30", "UTC+4:30", "UTC+5:30", "UTC+5:45", "UTC+6:30", "UTC+8:45", "UTC+9:30", "UTC+10:30", "UTC+12:45", "UTC+13:45"}) {
    bool found = false; for (auto &o : opts) found |= o == want; CHECK(found);
  }
  if (argc > 1) {                                       // parker.yaml offers the same options in the same order
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); const std::string y = ss.str();
    const size_t a = y.find("name: \"Setup: time zone\""); CHECK(a != std::string::npos);
    const size_t b = y.find("options: [", a), e = y.find("]", b); CHECK(b != std::string::npos && e != std::string::npos);
    std::vector<std::string> got; size_t p = b;
    while ((p = y.find('"', p + 1)) < e) { const size_t q = y.find('"', p + 1); got.push_back(y.substr(p + 1, q - p - 1)); p = q; }
    CHECK(got == opts);
    CHECK(y.find("initial_option: \"From the weather place\"", a) != std::string::npos);
    printf("parker.yaml: %d options, the same as clock_zone.h\n", (int) got.size());
  }
  // from the weather place: nothing yet -> UTC; a reply -> its offset; kept across a restart; cleared with the place
  Place p;
  InForce f = in_force(0, false, p); CHECK(f.secs == 0 && f.source == NO_PLACE);
  printf("no place:   %s\n", text(f, p.zone));
  CHECK(!strcmp(text(f, p.zone), "no place set: the clock shows UTC"));
  CHECK(!keep(p, true, false, false, 0, ""));                                          // place set, no reply yet
  f = in_force(0, true, p); CHECK(f.secs == 0 && f.source == NO_REPLY);
  CHECK(!strcmp(text(f, p.zone), "no weather reply yet: the clock shows UTC"));
  CHECK(keep(p, true, true, true, 3600, "Europe/Paris"));                              // the first reply: to be saved
  f = in_force(0, true, p); CHECK(f.secs == 3600 && f.source == PLACE);
  printf("from place: %s\n", text(f, p.zone));
  CHECK(!strcmp(text(f, p.zone), "UTC+1, from the weather place (Europe/Paris)"));
  CHECK(!keep(p, true, true, true, 3600, "Europe/Paris"));                             // the same again: nothing to save
  CHECK(!keep(p, true, true, false, 0, "") && p.secs == 3600);                         // a reply without an offset changes nothing
  CHECK(keep(p, true, true, true, 7200, "Europe/Paris") && p.secs == 7200);            // summer time (a later reply)
  Place restarted; restarted.have = p.have; restarted.secs = p.secs;                   // what parker.yaml restores at the start
  f = in_force(0, true, restarted); CHECK(f.secs == 7200 && f.source == PLACE);
  CHECK(!strcmp(text(f, restarted.zone), "UTC+2, from the weather place"));             // the name comes back with the next reply
  // fixed: used as it is, whatever the place says
  f = in_force(24, true, p); CHECK(f.secs == 330 * 60 && f.source == FIXED);
  printf("fixed:      %s\n", text(f, p.zone));
  CHECK(!strcmp(text(f, p.zone), "UTC+5:30, fixed (no summer time)"));
  f = in_force(1, false, p); CHECK(f.secs == -12 * 3600 && f.source == FIXED);
  f = in_force(N_FIXED, false, p); CHECK(f.secs == 14 * 3600);
  f = in_force(N_FIXED + 1, true, p); CHECK(f.source == PLACE);                        // an unknown choice counts as the place
  f = in_force(-1, true, p); CHECK(f.source == PLACE);
  // the place is cleared (0 and 0): the kept offset is forgotten, the clock goes back to UTC, also after a restart
  CHECK(keep(p, false, false, false, 0, "") && !p.have && p.secs == 0 && !p.zone[0]);
  f = in_force(0, false, p); CHECK(f.secs == 0 && f.source == NO_PLACE);
  CHECK(!keep(p, false, true, true, 3600, "Europe/Paris") && !p.have);                 // a late reply for the old place is not kept
  f = in_force(0, true, p); CHECK(f.secs == 0 && f.source == NO_REPLY);                // a new place: UTC until its first reply
  printf("all clock zone checks passed\n");
  return 0;
}
