#pragma once

#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/esphome/ota/ota_esphome.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "network_policy.h"

#include <atomic>

namespace esphome::garage_net {

const char *ap_password();

class GarageNetwork final : public Component, public AsyncWebHandler {
 public:
  explicit GarageNetwork(ESPHomeOTAComponent *ota) : ota_(ota) {}
  // The S3 entropy source shares registers with the temperature sensor. Run before either sensor or radio setup.
  float get_setup_priority() const override { return setup_priority::POWER + 1.0f; }
  void setup() override;
  void tick(bool unlocked);
  void new_unlock();
  const char *update_code() const { return updates_.code(); }

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;

 private:
  Route route_(AsyncWebServerRequest *request) const;
  void show_form_(AsyncWebServerRequest *request) const;
  void save_network_(AsyncWebServerRequest *request);

  ESPHomeOTAComponent *ota_;
  ESPPreferenceObject station_;
  UpdateAccess updates_;
  std::string local_name_;
  std::string form_key_;
  std::string control_key_;
  bool ap_was_up_{false};
  std::atomic<bool> setup_open_{false};
};

}  // namespace esphome::garage_net
