// PC stand-in: lwIP's socket calls are the computer's own (tests only)
#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define lwip_socket socket
#define lwip_setsockopt setsockopt
#define lwip_bind bind
#define lwip_listen listen
#define lwip_accept accept
#ifdef STUB_PIPES
// Offline upload test. Read requests and write replies on separate anonymous pipes.
inline int reply_pipe;
#define lwip_recv(s, b, n, f) read(s, b, n)
inline ssize_t lwip_send(int, const void *buf, size_t n, int) { return write(reply_pipe, buf, n); }
#else
#define lwip_recv recv
#define lwip_send(s, b, n, f) send(s, b, n, MSG_NOSIGNAL)
#endif
#define lwip_close close
