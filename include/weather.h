// Today's weather for the clock and weather screens.
//
// The garage asks open-meteo.com (free, no account) for the place set on the control page (two numbers, latitude and
// longitude; 0 and 0 = no place set, nothing is asked). The request runs on its own small task, so the lights, the
// screens and a show never wait for the network. Asked again every 20 minutes; after a failure, in 2 minutes.
// The place is sent rounded to 2 decimals (about 1 km), over an encrypted connection.
// Each reply also says the place's offset from UTC (summer time included) and its zone's name; parker.yaml sets the
// clock's time zone from them when the control page says so (clock_zone.h).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "clock_zone.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace sky {

enum Kind : uint8_t { CLEAR = 0, PARTLY, CLOUDY, FOG, DRIZZLE, RAIN, SNOW, THUNDER, N_KINDS };
static const char *const KIND_NAME[N_KINDS] = {"clear", "partly cloudy", "cloudy", "fog", "drizzle", "rain", "snow", "thunderstorm"};

// WMO weather code (what open-meteo sends) -> one of our eight kinds
inline uint8_t kind_of(int code) {
  if (code == 0) return CLEAR;
  if (code == 1 || code == 2) return PARTLY;
  if (code == 3) return CLOUDY;
  if (code == 45 || code == 48) return FOG;
  if (code >= 51 && code <= 57) return DRIZZLE;
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return RAIN;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return SNOW;
  if (code >= 95) return THUNDER;
  return CLOUDY;
}

struct Info {
  bool have = false;             // a report has arrived since the start
  float temp = 0, hi = 0, lo = 0, wind = 0;      // deg C, deg C, deg C, km/h
  int code = 0;
  bool day = true;
  uint8_t kind = CLOUDY;
  uint32_t at_ms = 0;            // when it arrived (millis)
  bool has_offset = false;       // the reply said the place's offset from UTC
  int32_t utc_offset = 0;        // seconds east of UTC, summer time included
  char zone[40] = "";            // the zone's name, for example Europe/London (empty if not sent)
};
struct Job {
  volatile bool running = false;
  volatile bool done = false;    // the task has finished; `fresh` and `ok` are for the main loop to take
  volatile bool ok = false;
  Info fresh;
  char url[256];
  uint32_t next_ms = 30000;      // first try half a minute after the start
  int fails = 0;
  int last_status = 0;           // 200 = fine; 0 = no answer; -1 = answer not understood
  int stack_free = -1;           // bytes of the task's stack never used in its last run (to check its size on the board)
  float lat = 0, lon = 0;        // the place of the last request (a changed place asks again at once)
};
inline Info &info() { static Info i; return i; }
inline Job &job() { static Job j; return j; }

// the number after "key": inside `from`
inline bool num_after(const char *from, const char *key, float &out) {
  if (!from) return false;
  const char *p = strstr(from, key);
  if (!p) return false;
  p += strlen(key);
  while (*p == ' ' || *p == ':' || *p == '[' || *p == '"') p++;
  char *end = nullptr;
  const float v = strtof(p, &end);
  if (end == p) return false;
  if (*end != ',' && *end != ']' && *end != '}') return false;      // the number itself was cut off ("[1" of "[18.3]")
  out = v;
  return true;
}
inline bool parse(const char *body, Info &o) {
  const char *cur = strstr(body, "\"current\":{");
  const char *day = strstr(body, "\"daily\":{");
  float t, c, d, w, hi, lo;
  if (!num_after(cur, "\"temperature_2m\"", t) || !num_after(cur, "\"weather_code\"", c) || !num_after(cur, "\"is_day\"", d)) return false;
  if (!num_after(cur, "\"wind_speed_10m\"", w)) w = 0;
  // today's high and low come last in the answer: without them the answer was cut off, and is refused (G2-13)
  if (!num_after(day, "\"temperature_2m_max\"", hi) || !num_after(day, "\"temperature_2m_min\"", lo)) return false;
  if (t < -80 || t > 70) return false;
  o.has_offset = clockzone::offset_of(body, o.utc_offset, o.zone, sizeof(o.zone));
  o.temp = t; o.code = (int) c; o.day = d > 0.5f; o.wind = w; o.hi = hi; o.lo = lo; o.kind = kind_of((int) c); o.have = true;
  return true;
}

inline void task(void *) {
  Job &j = job();
  static char body[1536];
  int len = 0, status = 0, err = 0;
  esp_http_client_config_t cfg = {};
  cfg.url = j.url;
  cfg.timeout_ms = 8000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  bool ok = false;
  if (c) {
    err = (int) esp_http_client_open(c, 0);
    if (err == ESP_OK) {
      esp_http_client_fetch_headers(c);
      status = esp_http_client_get_status_code(c);
      while (len < (int) sizeof(body) - 1) {
        const int n = esp_http_client_read(c, body + len, sizeof(body) - 1 - len);
        if (n <= 0) break;
        len += n;
      }
      body[len] = 0;
      if (status == 200) { ok = parse(body, j.fresh); if (!ok) status = -1; }
    }
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
  }
  j.last_status = status;
  j.stack_free = (int) uxTaskGetStackHighWaterMark(nullptr);
  // one line in the garage's log per request (the place is not printed): what came back, and how much of the task's
  // stack was never used
  ESP_LOGI("weather", "status %d, open error 0x%x, %d bytes, understood %s, stack never used %d bytes", status, err, len, ok ? "yes" : "no", j.stack_free);
  j.ok = ok;
  j.done = true;
  j.running = false;
  vTaskDelete(nullptr);
}

inline bool place_set(float lat, float lon) { return std::fabs(lat) > 0.005f || std::fabs(lon) > 0.005f; }

// From the main loop, about once a second. `quiet` = nothing time-critical is going on (no show, no update).
inline void tick(uint32_t now, float lat, float lon, bool wifi, bool quiet) {
  Job &j = job();
  const bool moved = std::fabs(lat - j.lat) > 0.005f || std::fabs(lon - j.lon) > 0.005f;
  if (j.done) {                                        // the task has finished (it wrote `fresh` before setting `done`)
    j.done = false;
    // an answer for a place that has been changed meanwhile is dropped, not shown (review G1-17)
    if (j.ok && !moved) { info() = j.fresh; info().at_ms = now; j.fails = 0; j.next_ms = now + 20 * 60000; }
    else if (moved) j.next_ms = now;                   // not a failure: the new place is asked for at once (the page
                                                       // sets the two numbers one after the other; seen on the garage)
    else { j.fails++; j.next_ms = now + (j.fails < 5 ? 2 : 20) * 60000; }
  }
  // three hours old is no longer "now": checked before anything else, so it also holds while the WiFi is away (G1-18)
  if (info().have && (int32_t) (now - info().at_ms) > 3 * 3600000) info().have = false;
  if (!place_set(lat, lon) || moved) info().have = false;      // the report of another place is never shown, also while a request runs
  if (j.running) return;                               // one request at a time; its answer is dealt with above
  if (!place_set(lat, lon)) return;
  if (moved) j.fails = 0;
  if (!wifi || !quiet) return;
  if (!moved && (int32_t) (now - j.next_ms) < 0) return;
  j.lat = lat; j.lon = lon;
  snprintf(j.url, sizeof(j.url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day,wind_speed_10m"
           "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1", lat, lon);
  j.done = false;
  j.running = true;
  j.next_ms = now + 2 * 60000;                       // in case the task cannot even start
  if (xTaskCreate(task, "weather", 8192, nullptr, 3, nullptr) != pdPASS) j.running = false;
}
inline void ask_now(uint32_t now) { job().next_ms = now; }

// for the control page: "rain, 4 C (today 1 to 6), night" or why there is nothing
inline const char *text(float lat, float lon) {
  static char s[96];
  const Info &i = info();
  if (!place_set(lat, lon)) return "no place set";
  if (!i.have) return job().fails ? "no answer from the weather service" : "asking";
  snprintf(s, sizeof(s), "%s, %d C (today %d to %d), %s", KIND_NAME[i.kind], (int) lroundf(i.temp), (int) lroundf(i.lo), (int) lroundf(i.hi), i.day ? "day" : "night");
  return s;
}

}  // namespace sky
