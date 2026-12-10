// Test aid: a tiny TCP server on the board (port 7777) that streams the mic's raw samples to whoever connects.
// Lets a computer on the home network record what the mic really delivers (noise, level, quality). Not needed for normal use.
// Since 2026-12-06 it is OFF unless the switch "Setup: microphone test stream" is on (off again at every start):
// nobody on the home network can listen in just by connecting. With the switch off a caller is hung up on at once.
#pragma once
#include <vector>
#include <cerrno>
#include <lwip/sockets.h>

namespace audiotap {
static int srv = -1;
static volatile int cli = -1;
static volatile bool enabled = false;

inline void begin() {
  srv = lwip_socket(AF_INET, SOCK_STREAM, 0);
  if (srv < 0) return;
  int yes = 1;
  lwip_setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(7777);
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  if (lwip_bind(srv, (struct sockaddr *) &a, sizeof(a)) != 0 || lwip_listen(srv, 1) != 0) { lwip_close(srv); srv = -1; return; }
  lwip_fcntl(srv, F_SETFL, O_NONBLOCK);
}

inline void poll() {
  if (srv < 0) return;
  if (!enabled && cli >= 0) { const int c = cli; cli = -1; lwip_close(c); }      // switched off: whoever was listening is dropped
  if (cli >= 0) return;
  int c = lwip_accept(srv, nullptr, nullptr);
  if (c < 0) return;
  if (!enabled) { lwip_close(c); return; }
  lwip_fcntl(c, F_SETFL, O_NONBLOCK); cli = c;
}

inline void feed(const std::vector<uint8_t> &d) {
  int c = cli;
  if (!enabled || c < 0 || d.empty()) return;
  int n = lwip_send(c, d.data(), d.size(), MSG_DONTWAIT);
  if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) { cli = -1; lwip_close(c); }
}
}  // namespace audiotap
