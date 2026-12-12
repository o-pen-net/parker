// Exercise the real key and request rules with a stand-in for the radio and OTA server.
#include "../components/garage_net/network_policy.h"
#include <cassert>
#include <cstring>

using namespace esphome::garage_net;

template<size_t N> void check_alphabet() {
  TypedKey<N> key;
  assert(!key.valid());
  assert(!key.generate([](uint8_t *, size_t) { return false; }));
  int frequencies[ALPHABET.size()]{};
  for (int n = 0; n < 256; ++n) {
    int calls = 0;
    assert(key.generate([&](uint8_t *bytes, size_t count) {
      memset(bytes, calls++ ? 0 : n, count);
      return true;
    }));
    assert(key.valid());
    assert(strlen(key.text) == N);
    assert(strpbrk(key.text, "01OIL") == nullptr);
    assert(calls == (n >= int(256 / ALPHABET.size() * ALPHABET.size()) ? 2 : 1));
    if (calls == 1) ++frequencies[ALPHABET.find(key.text[0])];
  }
  for (int count : frequencies) assert(count == int(256 / ALPHABET.size()));
  key.text[N] = 'A';
  assert(!key.valid());
  key.text[N] = 0;
  key.text[0] = 0;
  assert(!key.valid());
}

struct OTA {
  std::string password;
  int changes = 0;
  void set_auth_password(const std::string &key) {
    assert(!key.empty());
    password = key;
    ++changes;
  }
};

void check_keys() {
  SetupKey setup;
  BootKeys keys;
  int draws = 0;
  auto fill = [&](uint8_t *bytes, size_t count) {
    memset(bytes, ++draws, count);
    return true;
  };
  auto unavailable = [](uint8_t *, size_t) { return false; };
  OTA ota;
  UpdateAccess access;
  assert(!access.begin(ota, unavailable) && !access.issue(ota, fill) && !access.code() && !ota.changes);
  assert(access.begin(ota, [&](uint8_t *bytes, size_t count) {
    fill(bytes, count);
    bytes[0] = 0;  // A binary key can contain zero bytes.
    return true;
  }));
  const auto locked = ota.password;
  assert(locked.size() == 32 && locked.front() == 0 && locked.back() == 1);
  assert(!keys.generate(setup, false, unavailable));
  assert(!access.code() && ota.password == locked);
  assert(keys.generate(setup, false, fill) && draws == 5);
  assert(keys.form[15] == 2 && keys.control[15] == 3 && keys.placeholder[15] == 4);
  assert(setup.valid() && setup.text[0] == ALPHABET[5]);
  const std::string saved = setup.text;
  UpdateAccess reboot;
  OTA other;
  assert(reboot.begin(other, fill) && other.password != locked && !reboot.code());
  assert(keys.generate(setup, true, fill) && draws == 9);
  assert(saved == setup.text && keys.form[0] == 7 && keys.control[0] == 8);
  setup.text[0] = '0';  // A damaged record must be replaced.
  assert(keys.generate(setup, true, fill) && draws == 13 && setup.valid() && saved != setup.text);

  assert(!access.issue(ota, unavailable) && !access.code() && ota.password == locked);
  assert(access.issue(ota, fill) && ota.password == std::string(8, ALPHABET[14]));
  const auto first = ota.password;
  assert(first == access.code());
  assert(!access.issue(ota, fill) && ota.changes == 2 && draws == 14);
  // A second hold withdraws the first code even if the radio is currently stopped.
  access.lock(ota);
  assert(!access.code() && !access.issue(ota, unavailable) && ota.password == locked);
  assert(access.issue(ota, fill) && ota.password == access.code() && ota.password != first);
  assert(ota.password.size() == 8);
  access.lock(ota);
  access.lock(ota);
  assert(!access.code() && ota.password == locked && ota.changes == 5);
}

int main() {
  check_alphabet<12>();
  check_alphabet<8>();
  check_keys();
  const auto ok = [](std::string_view host) { return allowed_host(host, "192.168.1.12", "parker.local"); };
  assert(ok("parker.local") && ok("parker.local:80") && ok("192.168.1.12") && ok("192.168.1.12:80"));
  assert(!ok("parker.lan") && !ok("parker.home"));
  assert(!ok("") && !ok("192.168.1.1") && !ok("parker.local.other") && !ok("parker.local:8080"));
  assert(!allowed_host("parker.local", "", "parker.local"));
  const auto lan = [](std::string_view path, bool is_get, bool marked) {
    return route(false, "192.168.1.12", "parker.local", "parker.local", path, is_get, !is_get, marked);
  };
  assert(lan("/events", true, false) == Route::PASS);
  assert(lan("/control-key", true, false) == Route::KEY);
  assert(lan("/control-key", false, true) == Route::DENY);
  assert(route(false, "10.0.0.2", "other.test", "parker.local", "/control-key", true, false, false) == Route::DENY);
  assert(lan("/switch/Microphone/turn_off", false, false) == Route::DENY);
  assert(lan("/switch/Microphone/turn_off", false, true) == Route::PASS);
  assert(lan("/wifisave", false, true) == Route::DENY);
  assert(lan("/update", false, true) == Route::DENY);
  assert(route(false, "10.0.0.2", "10.0.0.2", "parker.local", "/", false, false, false) == Route::DENY);
  const auto setup = [](std::string_view host, std::string_view path, bool post) {
    return route(true, "192.168.4.1", host, "parker.local", path, !post, post, false);
  };
  assert(setup("phone.test", "/probe", false) == Route::REDIRECT);
  assert(setup("192.168.4.1", "/", false) == Route::FORM);
  assert(setup("192.168.4.1", "/control-key", false) == Route::REDIRECT);
  assert(setup("192.168.4.1", "/wifisave", false) == Route::DENY);
  assert(setup("192.168.4.1", "/wifisave", true) == Route::SAVE);
  assert(setup("192.168.4.1", "/wifisave?q=1", true) == Route::DENY);
  assert(setup("192.168.4.1", "/update", true) == Route::DENY);
  assert(setup("phone.test", "/wifisave", true) == Route::DENY);
  assert(escape_ssid("<A & \"B\">'") == "&lt;A &amp; &quot;B&quot;&gt;&#39;");
}
