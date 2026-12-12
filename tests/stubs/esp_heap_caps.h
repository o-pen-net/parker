// PC stand-in for the board's memory header (tests only)
#pragma once
#include <cstdlib>
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_8BIT 0
inline int stub_block_limit = -1;
inline void *heap_caps_malloc(size_t n, int) {
  if (stub_block_limit == 0) return nullptr;
  if (stub_block_limit > 0) stub_block_limit--;
  return malloc(n);
}
inline void heap_caps_free(void *p) { free(p); }
