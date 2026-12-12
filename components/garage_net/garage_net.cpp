#include "garage_net.h"

#include <cstring>
#include "bootloader_random.h"
#include "esp_wifi.h"

#include "esphome/components/socket/socket.h"
#include "esphome/components/wifi/scan_list.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#if defined(USE_CAPTIVE_PORTAL) || defined(USE_WEBSERVER_OTA)
#error "Use only the garage setup page and native ESPHome OTA."
#endif
#if defined(USE_WEBSERVER_ALLOWED_ORIGINS) || defined(USE_WEBSERVER_ALLOW_ANY_ORIGIN)
#error "Keep the same-origin rule for the garage page."
#endif
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_CONFIG
#error "Keep logger.level at INFO. More verbose Wi-Fi logs can include passwords."
#endif
#if defined(USE_LOG_LISTENERS) || defined(USE_LOGGER_BOOT_LOG_BUFFER) || defined(USE_API)
#error "Garage credentials are for the serial console only. Disable log listeners, boot log replay and API."
#endif

namespace esphome::garage_net {

static SetupKey setup_key;

const char *ap_password() {
  return wifi::global_wifi_component->is_ap_active() ? setup_key.text : nullptr;
}

static void use_network(const wifi::SavedWifiSettings &network) {
  wifi::WiFiAP sta;
  sta.set_ssid(network.ssid);
  sta.set_password(network.password);
  wifi::global_wifi_component->set_sta(sta);
}

void GarageNetwork::setup() {
  // No radio until the setup password is durable and updates are locked.
  auto *radio = wifi::global_wifi_component;
  auto pref = global_preferences->make_preference<SetupKey>(0x47504131, true);
  const bool stored = pref.load(&setup_key) && setup_key.valid();
  BootKeys keys;
  // Use the SAR ADC only during the early draws. Release it before any sensor or RF driver starts.
  bootloader_random_enable();
  // Install the private key first so even a later setup failure leaves updates locked.
  const bool generated = updates_.begin(*ota_, random_bytes) && keys.generate(setup_key, stored, random_bytes);
  bootloader_random_disable();
  if (!generated || (!stored && (!pref.save(&setup_key) || !global_preferences->sync()))) {
    ESP_LOGE("garage_net", "Could not secure setup. Wi-Fi stays off.");
    mark_failed();
    return;
  }
  // A separate random token lets the phone submit the Wi-Fi form without JavaScript.
  char hex[33];
  form_key_ = format_hex_to(hex, keys.form, sizeof(keys.form));
  control_key_ = format_hex_to(hex, keys.control, sizeof(keys.control));

  auto ap = radio->get_ap();
  ap.set_password(setup_key.text);
  radio->set_ap(ap);

  // ESPHome's own save_wifi_sta uses the build hash for a configured station.
  // Keep the family's choice under a fixed key so a newer build can still find it.
  station_ = global_preferences->make_preference<wifi::SavedWifiSettings>(0x47535431, true);
  wifi::SavedWifiSettings saved{};
  if (station_.load(&saved) && saved.ssid[0] && !saved.ssid[32] && !saved.password[64])
    use_network(saved);
#ifdef GARAGE_SETUP_PLACEHOLDER
  else {
    // Don't join a network using the example credentials.
    // Keep the normal scan and timeout so the phone sees the nearby networks.
    wifi::WiFiAP wait;
    wait.set_ssid("your Wi-Fi name");
    wait.set_password(format_hex_to(hex, keys.placeholder, sizeof(keys.placeholder)));
    radio->set_sta(wait);
  }
#endif

  // Before the stock page, REST handlers and event source. add_handler also
  // applies ESPHome's same-origin check to our own Wi-Fi form.
  local_name_ = App.get_name().str() + ".local";
  web_server_base::global_web_server_base->add_handler(this);
  radio->set_enable_on_boot(true);
}

void GarageNetwork::new_unlock() {
  if (is_failed()) return;
  // Withdraw the previous code now, even if the radio is between connection attempts.
  updates_.lock(*ota_);
  tick(true);
}

void GarageNetwork::tick(bool unlocked) {
  if (is_failed()) return;
  auto *radio = wifi::global_wifi_component;
  const bool up = radio->is_ap_active();
  setup_open_.store(up && !radio->is_connected());
  if (up && !ap_was_up_) {
    const auto ap = radio->get_ap();
    ESP_LOGI("garage_net", "Setup Wi-Fi: %s  Password: %s", ap.get_ssid().c_str(), setup_key.text);
  }
  ap_was_up_ = up;

  if (!unlocked) {
    updates_.lock(*ota_);
    return;
  }
  // ESPHome can stop the radio during reconnect. IDF reports NOT_STARTED even if a mode is set.
  // Wait for RF entropy in that gap. Never borrow the ADC again after setup.
  if (updates_.issue(*ota_, [](uint8_t *bytes, size_t count) {
        int8_t power;
        return esp_wifi_get_max_tx_power(&power) == ESP_OK && random_bytes(bytes, count);
      })) {
    ESP_LOGI("garage_net", "Workshop OPEN. Wi-Fi update code: %s", updates_.code());
  }
}

Route GarageNetwork::route_(AsyncWebServerRequest *request) const {
  // Compare Host with this socket's local address, never an address supplied by the browser.
  httpd_req_t *req = *request;
  sockaddr_storage addr{};
  auto *sa = reinterpret_cast<sockaddr *>(&addr);
  socklen_t len = sizeof(addr);
  char ip[socket::SOCKADDR_STR_LEN];
  if (getsockname(httpd_req_to_sockfd(req), sa, &len) != 0 || !socket::format_sockaddr_to(sa, len, ip))
    return Route::DENY;

  char host[64], marker[33];
  const size_t n = request->get_header_to("Host", host);
  if (!n || n == SIZE_MAX) return Route::DENY;
  const bool post = request->method() == HTTP_POST;
  const bool marked = post && request->get_header_to("X-Garage", marker) == 32 && control_key_ == marker;
  return route(setup_open_.load(), ip, {host, n}, local_name_, req->uri, request->method() == HTTP_GET, post, marked);
}

bool GarageNetwork::canHandle(AsyncWebServerRequest *request) const {
  return route_(request) != Route::PASS;
}

void GarageNetwork::handleRequest(AsyncWebServerRequest *request) {
  switch (route_(request)) {
    case Route::KEY: {
      // The control page gets a new token after each restart. Any local client can do this too.
      const auto origin = "http://" + local_name_;
      auto *response = request->beginResponseStream("text/plain");
      response->addHeader("Cache-Control", "no-store");
      response->addHeader("Access-Control-Allow-Origin", origin.c_str());
      response->addHeader("X-Content-Type-Options", "nosniff");
      response->print(control_key_);
      request->send(response);
      return;
    }
    case Route::FORM: show_form_(request); return;
    case Route::SAVE: save_network_(request); return;
    case Route::REDIRECT: request->redirect("http://192.168.4.1/"); return;
    default: request->send(403); return;
  }
}

void GarageNetwork::show_form_(AsyncWebServerRequest *request) const {
  auto *page = request->beginResponseStream("text/html; charset=utf-8");
  page->addHeader("Cache-Control", "no-store");
  page->addHeader("Access-Control-Allow-Origin", "http://192.168.4.1");
  page->addHeader("Content-Security-Policy", "default-src 'none'; form-action 'self'; frame-ancestors 'none'");
  page->print(R"html(<!doctype html><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Garage Wi-Fi</title><h1>Garage Wi-Fi</h1>
<p>Choose your 2.4 GHz home network or type its name.</p>
<form action="/wifisave" method="post" autocomplete="off">
<label>Network<br><input name="ssid" list="networks" maxlength="32" autocapitalize="off" required></label>
<datalist id="networks">)html");
  {
    auto *radio = wifi::global_wifi_component;
    wifi::ScanResultsLock lock(radio);
    const auto &results = radio->get_scan_result();
    for (const auto &scan : results) {
      bool secure;
      if (!wifi::should_show_scan_entry(results, scan, secure)) continue;
      page->print("<option value=\"");
      page->print(escape_ssid(scan.get_ssid().str()));
      page->print("\"></option>");
    }
  }
  page->print(R"html(</datalist>
<p><label>Home Wi-Fi password<br><input type="password" name="psk" maxlength="64"></label></p>
<input type="hidden" name="token" value=")html");
  page->print(form_key_);
  page->print("\"><button>Connect</button></form>");
  request->send(page);
}

void GarageNetwork::save_network_(AsyncWebServerRequest *request) {
  // The exact URI check in route() excludes query strings. Only the POST body can supply credentials.
  if (request->arg("token") != form_key_) {
    request->send(403);
    return;
  }
  const auto ssid = request->arg("ssid");
  const auto password = request->arg("psk");
  if (ssid.empty() || ssid.size() > 32 || password.size() > 64 || (!password.empty() && password.size() < 8)) {
    request->send(400, "text/plain", "Check the network name and password and try again.");
    return;
  }
  // NVS and the Wi-Fi retry machine belong to the main loop, not the HTTP task.
  defer([this, ssid, password]() {
    auto *radio = wifi::global_wifi_component;
    if (!radio->is_ap_active() || radio->is_connected()) return;
    wifi::SavedWifiSettings saved{};
    std::memcpy(saved.ssid, ssid.data(), ssid.size());
    std::memcpy(saved.password, password.data(), password.size());
    if (station_.save(&saved) && global_preferences->sync()) use_network(saved);
    else ESP_LOGE("garage_net", "Wi-Fi settings could not be saved.");
  });
  request->send(200, "text/plain", "Connecting. If the setup network stays on, go back and check your details.");
}

}  // namespace esphome::garage_net
