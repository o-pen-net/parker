#pragma once
#include <cstddef>
#define ESP_OK 0
struct esp_http_client_config_t { const char *url; int timeout_ms; int (*crt_bundle_attach)(void *); };
typedef void *esp_http_client_handle_t;
inline esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *) { return nullptr; }
inline int esp_http_client_open(esp_http_client_handle_t, int) { return -1; }
inline int esp_http_client_fetch_headers(esp_http_client_handle_t) { return 0; }
inline int esp_http_client_get_status_code(esp_http_client_handle_t) { return 0; }
inline int esp_http_client_read(esp_http_client_handle_t, char *, int) { return 0; }
inline void esp_http_client_close(esp_http_client_handle_t) {}
inline void esp_http_client_cleanup(esp_http_client_handle_t) {}
