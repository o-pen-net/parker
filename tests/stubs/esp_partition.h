// PC stand-in for the board's flash areas: one "sounds" area kept in memory, with flash's rules (erase sets every
// bit, a write can only clear bits, both must stay inside the area), a count of what was done, and a way to make
// an operation fail or to "cut the power" (tests only).
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#define ESP_OK 0
#define ESP_FAIL -1
enum { ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_ANY = 0xff, ESP_PARTITION_MMAP_DATA = 0 };
typedef int esp_partition_mmap_handle_t;
struct esp_partition_t { uint32_t size; };
struct FakeFlash {
  std::vector<uint8_t> mem; esp_partition_t part; int erases = 0, writes = 0; long fail_after_ops = -1; long ops = 0; bool exists = true;
  std::vector<uint32_t> log;                     // offsets of writes, in order (to check the index is written last)
};
inline FakeFlash &fake() { static FakeFlash f; return f; }
inline bool fake_op() { FakeFlash &f = fake(); f.ops++; return f.fail_after_ops < 0 || f.ops <= f.fail_after_ops; }
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) { return fake().exists ? &fake().part : nullptr; }
inline int esp_partition_mmap(const esp_partition_t *, size_t, size_t, int, const void **out, esp_partition_mmap_handle_t *) { *out = fake().mem.data(); return ESP_OK; }
inline int esp_partition_erase_range(const esp_partition_t *p, size_t off, size_t len) {
  if (off % 4096 || len % 4096 || off + len > p->size) return ESP_FAIL;
  if (!fake_op()) return ESP_FAIL;
  memset(fake().mem.data() + off, 0xFF, len); fake().erases++; return ESP_OK;
}
inline int esp_partition_write(const esp_partition_t *p, size_t off, const void *src, size_t len) {
  if (off + len > p->size) return ESP_FAIL;
  if (!fake_op()) return ESP_FAIL;
  const uint8_t *s = (const uint8_t *) src; uint8_t *d = fake().mem.data() + off;
  for (size_t i = 0; i < len; i++) d[i] &= s[i];           // flash can only clear bits: a write over unerased bytes corrupts
  fake().writes++; fake().log.push_back((uint32_t) off); return ESP_OK;
}
inline int esp_partition_read(const esp_partition_t *p, size_t off, void *dst, size_t len) {
  if (off + len > p->size) return ESP_FAIL;
  memcpy(dst, fake().mem.data() + off, len); return ESP_OK;
}
