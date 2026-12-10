// Why the board last restarted, in four kinds the garage can show with its lights and on its page.
#pragma once
#include <esp_system.h>
#include "esp_log.h"
#include "esphome/core/defines.h"
#ifdef USE_ESP32_CRASH_HANDLER
#include "esphome/components/esp32/crash_handler.h"
#endif

namespace bootinfo {

enum Kind { POWER_ON = 0, RESTART, POWER_DIP, CRASH };

inline Kind kind() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: case ESP_RST_EXT: return POWER_ON;
    case ESP_RST_BROWNOUT: return POWER_DIP;
    case ESP_RST_PANIC: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return CRASH;
    default: return RESTART;                         // restarted by the program: after an update, or on purpose
  }
}
inline const char *text() {
  switch (kind()) {
    case POWER_ON: return "Power was switched on";
    case POWER_DIP: return "The power dipped (supply too weak)";
    case CRASH: return "The program stopped and restarted itself";
    default: return "Restarted by the program (for example after an update)";
  }
}

// Write the kept record of the last program crash (kind, place in the program as addresses) to the log, where a
// computer on the home network can read it (the page's log stream). The record lives in memory that survives a
// restart but not a power cut. Added 2026-12-06 after a crash whose record could not be read without a cable.
// The addresses belong to the build that crashed: keep each uploaded build's .elf file to decode them.
inline void print_crash() {
#ifdef USE_ESP32_CRASH_HANDLER
  if (esphome::esp32::crash_handler_has_data()) { esphome::esp32::crash_handler_log(); return; }
#endif
  ESP_LOGW("crash", "no crash record is kept (none since the power was switched on, or it was lost in an update); last restart reason number %d: %s", (int) esp_reset_reason(), text());
}

}  // namespace bootinfo
