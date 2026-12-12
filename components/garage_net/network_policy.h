#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace esphome::garage_net {

// Avoid similar pairs like 0/O and 1/I. Drop the uneven tail before taking a remainder.
constexpr std::string_view ALPHABET = "ABCDEFGHJKMNPQRTUVWXY34679";
template<size_t N> struct TypedKey {
  char text[N + 1]{};

  template<class Fill> bool generate(Fill fill) {
    size_t i = 0;
    while (i < sizeof(text) - 1) {
      uint8_t bytes[16];
      if (!fill(bytes, sizeof(bytes))) return false;
      for (uint8_t b : bytes) {
        if (b >= 256 / ALPHABET.size() * ALPHABET.size()) continue;
        text[i++] = ALPHABET[b % ALPHABET.size()];
        if (i == sizeof(text) - 1) break;
      }
    }
    text[i] = 0;
    return true;
  }

  bool valid() const {
    for (size_t i = 0; i < sizeof(text) - 1; ++i)
      if (ALPHABET.find(text[i]) == ALPHABET.npos) return false;
    return text[sizeof(text) - 1] == 0;
  }
};
using SetupKey = TypedKey<12>;
using UpdateCode = TypedKey<8>;
static_assert(sizeof(SetupKey) == 13);  // Keep the NVS record from earlier builds.

// Draw these before the radio starts, with the S3's extra entropy source enabled.
struct BootKeys {
  uint8_t form[16], control[16], placeholder[16];

  template<class Fill> bool generate(SetupKey &setup, bool stored, Fill fill) {
    return fill(form, sizeof(form)) && fill(control, sizeof(control)) && fill(placeholder, sizeof(placeholder)) &&
           ((stored && setup.valid()) || setup.generate(fill));
  }
};

// Main loop only. A second two-pad hold is a new unlock, even during the first ten minutes.
class UpdateAccess {
 public:
  template<class OTA, class Fill> bool begin(OTA &ota, Fill fill) {
    uint8_t bytes[32];
    if (!fill(bytes, sizeof(bytes))) return false;
    locked_.assign(reinterpret_cast<const char *>(bytes), sizeof(bytes));
    ota.set_auth_password(locked_);
    return true;
  }

  const char *code() const { return current_.text[0] ? current_.text : nullptr; }

  template<class OTA> void lock(OTA &ota) {
    if (!code()) return;
    ota.set_auth_password(locked_);
    current_ = {};
  }

  // Return true just once per new code. If Wi-Fi is down, keep the private key and try again later.
  template<class OTA, class Fill> bool issue(OTA &ota, Fill fill) {
    if (locked_.empty() || code()) return false;
    UpdateCode next;
    if (!next.generate(fill)) return false;
    ota.set_auth_password(next.text);
    current_ = next;
    return true;
  }

 private:
  std::string locked_;
  UpdateCode current_;
};

inline bool allowed_host(std::string_view host, std::string_view address, std::string_view local_name) {
  if (host.size() >= 3 && host.substr(host.size() - 3) == ":80") host.remove_suffix(3);
  return !host.empty() && !address.empty() && (host == address || host == local_name);
}

enum class Route { PASS, DENY, REDIRECT, FORM, SAVE, KEY };

inline Route route(bool setup_open, std::string_view address, std::string_view host, std::string_view local_name,
                   std::string_view uri, bool is_get, bool is_post, bool garage_header) {
  // The form is only for connections to the access point. Redirect phone probes to its own address.
  if (setup_open && address == "192.168.4.1") {
    const bool own = allowed_host(host, address, {});
    if (is_get && uri != "/wifisave" && uri != "/update")
      return own && uri == "/" ? Route::FORM : Route::REDIRECT;
    if (is_post && own && uri == "/wifisave") return Route::SAVE;
    return Route::DENY;
  }
  if (!allowed_host(host, address, local_name)) return Route::DENY;
  if (uri == "/control-key") return is_get ? Route::KEY : Route::DENY;
  // A foreign HTML form cannot add this header. CORS preflights are refused.
  if (!is_get && !(is_post && garage_header)) return Route::DENY;
  if (uri == "/wifisave" || uri == "/update") return Route::DENY;
  return Route::PASS;
}

// A nearby network chooses its own name. Only put it in a quoted HTML attribute after escaping.
inline std::string escape_ssid(std::string_view name) {
  std::string result;
  for (char c : name) {
    switch (c) {
      case '&': result += "&amp;"; break;
      case '<': result += "&lt;"; break;
      case '>': result += "&gt;"; break;
      case '"': result += "&quot;"; break;
      case '\'': result += "&#39;"; break;
      default: result += c;
    }
  }
  return result;
}

}  // namespace esphome::garage_net
