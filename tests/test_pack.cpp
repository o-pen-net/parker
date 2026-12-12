// PC test of sound_pack.h's index check against real packs made by tools/make_pack.py, and against damaged ones.
#define PACK_PC_TEST
#include <cassert>
#include <cstdio>
#include <vector>
#include "../include/sound_pack.h"
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)
static std::vector<uint8_t> load(const char *path) {
  std::vector<uint8_t> d; FILE *f = fopen(path, "rb"); if (!f) return d;
  fseek(f, 0, SEEK_END); d.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); fclose(f); return d;
}
int main(int argc, char **argv) {
  const uint32_t AREA = 0x880000;
  CHECK(sizeof(pack::Entry) == 32 && sizeof(pack::Index) == 44 + 32 * pack::MAX_SONGS && sizeof(pack::Index) <= pack::INDEX_BYTES);
  for (int a = 1; a < argc; a++) {
    std::vector<uint8_t> d = load(argv[a]); CHECK(d.size() > pack::INDEX_BYTES);
    pack::Index ix; memcpy(&ix, d.data(), sizeof(ix));
    const char *bad = pack::check(ix, AREA);
    printf("%s: %s, %d songs, %u bytes\n", argv[a], bad ? bad : "fine", ix.count, ix.total);
    CHECK(!bad && ix.total == d.size());
    for (int i = 0; i < ix.count; i++) {                      // every song starts like an MP3 (ID3 tag or frame sync)
      const uint8_t *s = d.data() + ix.e[i].offset;
      CHECK((s[0] == 0xFF && (s[1] & 0xE0) == 0xE0) || memcmp(s, "ID3", 3) == 0);
    }
    CHECK(pack::find(ix, ix.e[0].key) == 0 && pack::find(ix, ix.e[ix.count - 1].key) == ix.count - 1 && pack::find(ix, "nothing") < 0);
    // damage of every kind must be refused
    pack::Index b = ix; b.magic ^= 1; CHECK(pack::check(b, AREA));
    b = ix; b.version = 1; CHECK(pack::check(b, AREA));
    b = ix; b.count = 0; CHECK(pack::check(b, AREA));
    b = ix; b.count = 33; CHECK(pack::check(b, AREA));
    b = ix; b.total = AREA + 1; CHECK(pack::check(b, AREA));
    b = ix; b.e[1].offset = 100; CHECK(pack::check(b, AREA));                         // inside the index
    b = ix; b.e[1].offset = b.e[0].offset + 4; CHECK(pack::check(b, AREA));           // overlaps the song before
    b = ix; b.e[ix.count - 1].length += 8; CHECK(pack::check(b, AREA));               // runs past the end
    b = ix; b.e[2].length = 0xFFFFFFF0u; CHECK(pack::check(b, AREA));                 // a length that wraps round
    b = ix; memset(b.e[0].key, 'x', pack::KEY_LEN); CHECK(pack::check(b, AREA));      // a key that does not end
    b = ix; memcpy(b.e[1].key, b.e[0].key, pack::KEY_LEN); CHECK(pack::check(b, AREA));
    b = ix; b.e[0].kind = 9; CHECK(pack::check(b, AREA));
    CHECK(pack::check(ix, ix.total - 1));                                             // an area smaller than the pack
  }
  std::vector<uint8_t> blank(4096, 0xFF); pack::Index e; memcpy(&e, blank.data(), sizeof(e)); CHECK(pack::check(e, AREA));   // an erased area
  printf("ALL PASS\n");
  return 0;
}
