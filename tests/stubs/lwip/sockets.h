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
#define lwip_recv recv
#define lwip_send(s, b, n, f) send(s, b, n, MSG_NOSIGNAL)
#define lwip_close close
