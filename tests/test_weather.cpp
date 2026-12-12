// PC test of weather.h: reading open-meteo's answer (a real one, fetched 2026-12-05 for Greenwich; weather data by
// Open-Meteo.com, CC BY 4.0, see THIRD_PARTY.md), the eight kinds,
// answers that must be refused, and when the garage asks again.
#include <cassert>
#include <cstdio>
#include "../include/weather.h"
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main() {
  const char *real = "{\"latitude\":51.472404,\"longitude\":0.011566162,\"generationtime_ms\":0.118,\"utc_offset_seconds\":0,\"timezone\":\"Europe/London\",\"timezone_abbreviation\":\"GMT\",\"elevation\":17.0,"
    "\"current_units\":{\"time\":\"iso8601\",\"interval\":\"seconds\",\"temperature_2m\":\"\xC2\xB0""C\",\"weather_code\":\"wmo code\",\"is_day\":\"\",\"wind_speed_10m\":\"km/h\"},"
    "\"current\":{\"time\":\"2026-12-05T19:45\",\"interval\":900,\"temperature_2m\":8.6,\"weather_code\":3,\"is_day\":0,\"wind_speed_10m\":3.2},"
    "\"daily_units\":{\"time\":\"iso8601\",\"temperature_2m_max\":\"\xC2\xB0""C\",\"temperature_2m_min\":\"\xC2\xB0""C\"},\"daily\":{\"time\":[\"2026-12-05\"],\"temperature_2m_max\":[9.5],\"temperature_2m_min\":[8.3]}}";
  sky::Info i;
  CHECK(sky::parse(real, i));
  CHECK(i.have && fabsf(i.temp - 8.6f) < 0.01f && i.code == 3 && !i.day && i.kind == sky::CLOUDY && fabsf(i.hi - 9.5f) < 0.01f && fabsf(i.lo - 8.3f) < 0.01f && fabsf(i.wind - 3.2f) < 0.01f);
  const char *cold = "{\"current\":{\"temperature_2m\":-12.4,\"weather_code\":73,\"is_day\":1,\"wind_speed_10m\":0.0},\"daily\":{\"temperature_2m_max\":[-3.0],\"temperature_2m_min\":[-15.5]}}";
  sky::Info c; CHECK(sky::parse(cold, c) && c.temp < -12.3f && c.kind == sky::SNOW && c.day && c.lo < -15.4f);
  sky::Info bad;
  CHECK(!sky::parse("{\"error\":true,\"reason\":\"Latitude must be in range of -90 to 90\"}", bad) && !bad.have);
  CHECK(!sky::parse("<html>502 Bad Gateway</html>", bad));
  CHECK(!sky::parse("{\"current\":{\"temperature_2m\":null,\"weather_code\":3,\"is_day\":0}}", bad));
  CHECK(!sky::parse("", bad));
  CHECK(!sky::parse("{\"current\":{\"temperature_2m\":8.6,\"weather_code\":3,\"is_day\":0,\"wind_speed_10m\":3.2},\"daily\":{\"temperature_2m_max\":[19.5],\"temperature_2m_min\":[1", bad));   // cut inside a number
  CHECK(!sky::parse("{\"current\":{\"temperature_2m\":8.6,\"weather_code\":3,\"is_day\":0,\"wind_speed_10m\":3.2},\"daily_units\":{\"time\":\"iso", bad));   // cut off before today's high and low
  static const int CODE[] = {0, 1, 2, 3, 45, 48, 51, 55, 57, 61, 65, 67, 71, 75, 77, 80, 82, 85, 86, 95, 96, 99};
  static const int KIND[] = {0, 1, 1, 2, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 5, 5, 6, 6, 7, 7, 7};
  for (unsigned k = 0; k < sizeof(CODE) / sizeof(int); k++) CHECK(sky::kind_of(CODE[k]) == KIND[k]);
  // no place set: nothing is asked; a place: asked once Wi-Fi is up and nothing else is going on
  sky::tick(40000, 0, 0, true, true); CHECK(!sky::job().running && !strcmp(sky::text(0, 0), "no place set"));
  sky::tick(41000, 51.48f, 0.0f, false, true); CHECK(!sky::job().running);
  sky::tick(42000, 51.48f, 0.0f, true, false); CHECK(!sky::job().running);
  sky::tick(43000, 51.48f, 0.0f, true, true);
  CHECK(strstr(sky::job().url, "latitude=51.48&longitude=0.00") && strstr(sky::job().url, "https://api.open-meteo.com/"));
  printf("asked: %s\n", sky::job().url);
  sky::job().running = false; sky::job().fresh = i; sky::job().ok = true; sky::job().done = true;      // the task's answer arrives
  sky::tick(44000, 51.48f, 0.0f, true, true);
  CHECK(sky::info().have && !sky::job().running);
  printf("page line: %s\n", sky::text(51.48f, 0.0f));
  CHECK(!strcmp(sky::text(51.48f, 0.0f), "cloudy, 9 C (today 8 to 10), night"));
  sky::tick(44000 + 19 * 60000, 51.48f, 0.0f, true, true); CHECK(sky::job().next_ms == 44000 + 20 * 60000);   // not before 20 minutes
  sky::tick(44000 + 21 * 60000, 51.48f, 0.0f, true, true);
  CHECK(sky::job().next_ms == 44000 + 21 * 60000 + 2 * 60000);    // asked again: the retry time of a request that could not start
  sky::job().running = false;
  sky::tick(50000 + 21 * 60000, 10.0f, 10.0f, true, true);                                              // the place changed: old report dropped, asked at once
  CHECK(!sky::info().have && strstr(sky::job().url, "latitude=10.00&longitude=10.00"));
  // the place is changed while a request for the old place is still running: the old report is dropped at once
  sky::job().running = false; sky::info().have = true; sky::info().at_ms = 50000 + 21 * 60000; sky::job().lat = 10.0f; sky::job().lon = 10.0f;
  sky::job().running = true;
  sky::tick(60000 + 21 * 60000, 20.0f, 20.0f, true, true); CHECK(!sky::info().have);
  sky::job().fresh = i; sky::job().ok = true; sky::job().done = true; sky::job().running = false;      // the old place's answer arrives
  sky::tick(61000 + 21 * 60000, 20.0f, 20.0f, true, true); CHECK(!sky::info().have && strstr(sky::job().url, "latitude=20.00"));
  CHECK(sky::job().fails == 0 && !strcmp(sky::text(20.0f, 20.0f), "asking"));      // a dropped answer is not "no answer"
  printf("ALL PASS\n");
  return 0;
}
