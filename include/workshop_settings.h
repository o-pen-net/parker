// TemplateNumber saves even a rejected set_action when restore_value is on. Keep that option off and use the same
// preference key here. This keeps older calibrations that fit today's travel limits, including on the very first move.
#pragma once
#include <cmath>
#ifndef SETTINGS_PC_TEST
#include "esphome/components/number/number.h"
#include "esphome/components/switch/switch.h"
#endif

namespace workshop_settings {

struct Number {
  esphome::number::Number *entity = nullptr;
  esphome::ESPPreferenceObject pref;

  bool valid(float value) const {
    return std::isfinite(value) && value >= entity->traits.get_min_value() && value <= entity->traits.get_max_value();
  }
  void begin(esphome::number::Number *n) {
    entity = n;
    pref = n->make_entity_preference<float>();
    float old;
    if (pref.load(&old) && valid(old)) n->publish_state(old);   // otherwise keep the initial value from the YAML
  }
  void set(float value, bool unlocked) {
    if (unlocked && entity && valid(value) && pref.save(&value)) entity->publish_state(value);
  }
};

inline Number doors_closed_pos, doors_open_pos, doors_steps, doors_pause, doors_open_time, doors_close_time,
              doors_hold, doors_ease, doors_test_cycles, doors_test_gap, gate_shut_pos, gate_open_pos, gate_move_time,
              weather_lat, weather_lon;

// The page waits for both zeroes. Only report them once the flash write has succeeded.
template<class Flush> bool clear_location(bool unlocked, Flush flush) {
  if (!unlocked || !weather_lat.entity || !weather_lon.entity) return false;
  const float zero = 0;
  if (!weather_lat.pref.save(&zero) || !weather_lon.pref.save(&zero) || !flush()) return false;
  weather_lat.entity->publish_state(zero);
  weather_lon.entity->publish_state(zero);
  return true;
}

struct Rest {
  esphome::switch_::Switch *entity = nullptr;
  esphome::ESPPreferenceObject pref;

  void begin(esphome::switch_::Switch *sw) {
    entity = sw;
    pref = sw->make_entity_preference<bool>();
    bool old;
    sw->publish_state(pref.load(&old) ? old : true);           // at rest by default, as before
  }
  void set(bool value, bool unlocked) {
    if (unlocked && entity && pref.save(&value)) entity->publish_state(value);
  }
};

inline Rest gate_rest_open;

}  // namespace workshop_settings
