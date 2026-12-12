// An ESPHome entity with a saved value and a separate published state.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace esphome {
struct ESPPreferenceObject {
  float *saved = nullptr;
  template<class T> bool load(T *out) {
    if (!saved) return false;
    *out = *saved;
    return true;
  }
  template<class T> bool save(const T *in) {
    if (!saved) return false;
    *saved = *in;
    return true;
  }
};
struct Entity {
  float state = 0, stored = 0;
  bool have = true;
  template<class T> ESPPreferenceObject make_entity_preference() { return {have ? &stored : nullptr}; }
  void publish_state(float value) { state = value; }
};
namespace number {
struct Number : Entity {
  struct {
    float get_min_value() const { return -72; }
    float get_max_value() const { return -10; }
  } traits;
};
}
namespace switch_ { struct Switch : Entity {}; }
}

#define SETTINGS_PC_TEST
#include "../include/workshop_settings.h"

int main() {
  esphome::number::Number n;
  auto &setting = workshop_settings::doors_open_pos;
  n.state = -70;
  for (float v : {-100.f, -9.f, 100.f, NAN, INFINITY}) {
    n.stored = v;
    setting.begin(&n);
    assert(n.state == -70);
    n.stored = -70;
    setting.set(v, true);
    assert(n.state == -70 && n.stored == -70);
  }
  n.stored = -72;
  setting.begin(&n);
  assert(n.state == -72);
  setting.set(-20, false);
  assert(n.state == -72 && n.stored == -72);
  setting.set(-10, true);
  assert(n.state == -10 && n.stored == -10);
  setting.set(-72, true);
  assert(n.state == -72 && n.stored == -72);

  esphome::switch_::Switch sw;
  auto &rest = workshop_settings::gate_rest_open;
  sw.have = false;
  rest.begin(&sw);
  assert(sw.state);
  sw.have = true;
  rest.begin(&sw);
  assert(!sw.state);
  rest.set(true, false);
  assert(!sw.state && !sw.stored);
  rest.set(true, true);
  rest.set(false, false);
  assert(sw.state && sw.stored);
  esphome::number::Number lat, lon;
  workshop_settings::weather_lat.begin(&lat);
  workshop_settings::weather_lon.begin(&lon);
  lat.state = lat.stored = 51;
  lon.state = lon.stored = 20;
  assert(!workshop_settings::clear_location(false, [] { assert(false); return true; }));
  assert(lat.stored == 51 && lon.stored == 20);
  assert(!workshop_settings::clear_location(true, [] { return false; }));
  assert(lat.state == 51 && lon.state == 20);
  assert(workshop_settings::clear_location(true, [] { return true; }));
  assert(!lat.state && !lon.state && !lat.stored && !lon.stored);
  puts("All workshop settings checks passed");
}
