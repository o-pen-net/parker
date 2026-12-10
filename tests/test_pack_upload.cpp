// PC test of the pack upload in sound_pack.h, end to end: the real receiving code runs here as a thread on a made-up
// flash area (stubs/esp_partition.h keeps flash's rules), and the real tools/send_pack.py sends the real pack to
// it over the network. Checked: a good upload ends with exactly the pack in the area and the index written last; an
// upload that breaks off leaves a garage with no songs (never half a pack that passes the check); refusals change
// nothing; a flash fault at any step never leaves a pack that passes the check with wrong contents.
//   g++ -std=gnu++17 -O1 -Itests/stubs -DSTUB_REAL_TASKS -o test_pack_upload tests/test_pack_upload.cpp -lcrypto -lpthread
// Run it from the top folder (it starts tools/send_pack.py): ./test_pack_upload <a pack> <a second pack with fewer songs>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <unistd.h>
#include "../include/sound_pack.h"
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); _exit(1); } } while (0)
static const uint32_t AREA = 0x880000;
static std::vector<uint8_t> load(const std::string &path) {
  std::vector<uint8_t> d; FILE *f = fopen(path.c_str(), "rb"); CHECK(f);
  fseek(f, 0, SEEK_END); d.resize(ftell(f)); fseek(f, 0, SEEK_SET); CHECK(fread(d.data(), 1, d.size(), f) == d.size()); fclose(f); return d;
}
static int send_pack(const std::string &pack_file, const std::string &extra = "") {
  const std::string cmd = "python3 tools/send_pack.py 127.0.0.1 " + pack_file + " --port 7778 " + extra + " > /dev/shm/send_pack_test.log 2>&1";
  const int r = system(cmd.c_str());
  return WEXITSTATUS(r);
}
// the made-up main loop: polls like parker.yaml does; `playing` and `moving` as the test sets them
static bool playing = false, moving = false; static int grants = 0; static uint32_t fake_now = 1000;
static bool loop_once() { fake_now += 20; const uint8_t r = pack::poll(fake_now, playing, moving); if (r == pack::GRANTED) grants++; return r == pack::ENDED; }
static void settle() { for (int i = 0; i < 400; i++) { usleep(5000); if (loop_once()) return; } }
#include <atomic>
#include <thread>
static std::atomic<bool> looping{false};
static int send_with_loop(const std::string &f, const std::string &extra = "") {       // the sender runs while the main loop keeps polling
  looping = true; bool ended = false; std::thread th([&] { while (looping) { usleep(5000); if (loop_once()) ended = true; } });
  const int r = send_pack(f, extra); usleep(300000); looping = false; th.join(); if (!ended) settle(); return r;
}
int main(int argc, char **argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  CHECK(argc == 3);
  const std::vector<uint8_t> first = load(argv[1]), pub = load(argv[2]);
  const int n_songs = first.size() >= 8 ? (first[6] | first[7] << 8) : 0;   // the song count in the first pack's index
  CHECK(first.size() > sizeof(pack::Index) && pub.size() > sizeof(pack::Index) && n_songs >= 3);
  pack::Index fi, pi; memcpy(&fi, first.data(), sizeof(fi)); memcpy(&pi, pub.data(), sizeof(pi));
  CHECK(pi.count < fi.count);                                   // the second pack is the shorter one
  const pack::Entry &e0 = fi.e[0], &e1 = fi.e[1], &elast = fi.e[fi.count - 1];
  const char *gone = nullptr;                                   // a song of the first pack that the second one does not hold
  for (int i = 0; i < fi.count && !gone; i++) {
    bool in = false; for (int j = 0; j < pi.count; j++) in |= strcmp(fi.e[i].key, pi.e[j].key) == 0;
    if (!in) gone = fi.e[i].key;
  }
  CHECK(gone != nullptr);
  fake().part.size = AREA; fake().mem.assign(AREA, 0xFF);
  pack::begin(); CHECK(!pack::st().valid);                      // an empty area: no songs, and it says so
  settle();                                                     // starts the worker; it checks the (empty) area first
  printf("empty area: \"%s\"\n", pack::text());
  CHECK(!pack::st().valid && pack::file(e0.key) == nullptr);

  printf("refused while the switch is off, and while something plays: nothing changes\n");
  CHECK(send_with_loop(argv[1]) == 1 && fake().erases == 0 && fake().writes == 0 && grants == 0);
  pack::st().accept = true; playing = true;
  CHECK(send_with_loop(argv[1]) == 1 && fake().erases == 0 && fake().writes == 0 && grants == 0);
  playing = false; moving = true;
  CHECK(send_with_loop(argv[1]) == 1 && fake().erases == 0 && fake().writes == 0 && grants == 0);
  moving = false;

  printf("a good upload of the first pack\n");
  CHECK(send_with_loop(argv[1]) == 0 && grants == 1);
  CHECK(pack::st().valid && !pack::st().lock && pack::count() == n_songs && pack::used() == first.size());
  CHECK(memcmp(fake().mem.data(), first.data(), first.size()) == 0);
  CHECK(fake().log.back() == 0);                                // the index was the last thing written
  for (size_t i = 0; i + 1 < fake().log.size(); i++) CHECK(fake().log[i] >= pack::INDEX_BYTES);
  const esphome::audio::AudioFile *f = pack::file(elast.key); CHECK(f && f->length == elast.length && f->data == fake().mem.data() + elast.offset);
  CHECK(pack::file_for_show(e0.key, e0.length, e0.crc32) != nullptr);                         // the very file
  CHECK(pack::file_for_show(e0.key, e0.length, e1.crc32) == nullptr);                         // same length, another song's contents: refused
  CHECK(pack::file("nothing") == nullptr && pack::length(e0.key) == e0.length);
  CHECK(!pack::st().accept);                                    // one pack per switching on
  printf("  \"%s\"\n", pack::text());

  printf("a second pack over the first (the public one, shorter): old songs fully replaced\n");
  pack::st().accept = true;
  CHECK(send_with_loop(argv[2]) == 0);
  CHECK(pack::st().valid && pack::count() == pi.count && memcmp(fake().mem.data(), pub.data(), pub.size()) == 0 && pack::file(gone) == nullptr);

  printf("the transfer breaks off half way: no songs, never half a pack\n");
  pack::st().accept = true;
  CHECK(send_with_loop(argv[1], "--cut-after 3000000") == 2);
  for (int i = 0; i < 4000 && pack::st().up != pack::U_FAILED; i++) { usleep(5000); loop_once(); }      // the garage notices within its 10 s
  settle();
  CHECK(!pack::st().valid && !pack::st().lock && pack::file(e0.key) == nullptr && pack::count() == 0);
  { pack::Index ix; memcpy(&ix, fake().mem.data(), sizeof(ix)); CHECK(pack::check(ix, AREA) != nullptr); }
  printf("  \"%s\"\n", pack::text());
  printf("... and sending it again repairs it\n");
  pack::st().accept = true;
  CHECK(send_with_loop(argv[1]) == 0);
  CHECK(pack::st().valid && pack::count() == n_songs && memcmp(fake().mem.data(), first.data(), first.size()) == 0);

  printf("the flash fails at every tenth step of an upload in turn: the area never passes the check with wrong contents\n");
  int failed_runs = 0;
  for (long k = 0; k < 2200; k += 97) {
    fake().ops = 0; fake().fail_after_ops = k;
    pack::st().accept = true;
    const int r = send_with_loop(argv[2]);
    fake().fail_after_ops = -1;
    pack::Index ix; memcpy(&ix, fake().mem.data(), sizeof(ix));
    const bool passes = pack::check(ix, AREA) == nullptr;
    if (r != 0) failed_runs++;
    // if it passes, it is a whole pack: the new one, or (when the very first step failed) the one that was there, untouched
    if (passes) CHECK(memcmp(fake().mem.data(), pub.data(), pub.size()) == 0 || memcmp(fake().mem.data(), first.data(), first.size()) == 0);
    // (a pack that was left untouched by a failed first step is whole and stays in use)
    if (!passes) CHECK(!pack::st().valid);
    CHECK(!pack::st().lock);
    if (r == 0) break;
  }
  CHECK(failed_runs >= 5);
  printf("  %d uploads failed at different steps; none left a wrong pack that passes\n", failed_runs);
  printf("a pack damaged on the chip (one byte of a song flipped) is not offered after a restart\n");
  { pack::Index ix; memcpy(&ix, fake().mem.data(), sizeof(ix)); CHECK(pack::check(ix, AREA) == nullptr);
    fake().mem[ix.e[3].offset + 1000] ^= 0x10;
    CHECK(!pack::verify_area());
    fake().mem[ix.e[3].offset + 1000] ^= 0x10; CHECK(pack::verify_area());
    fake().mem[20 + 44] ^= 0x01;                                 // ... and one bit of the index's own entries
    CHECK(!pack::verify_area()); }
  printf("ALL PASS\n");
  _exit(0);
}
