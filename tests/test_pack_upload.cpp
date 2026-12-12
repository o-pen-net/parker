// End to end, offline. Run the same receiving code and tools/send_pack.py over two anonymous pipes.
// A good upload writes the index last. A refusal, interrupted transfer, checksum or memory error must preserve the
// old pack byte for byte. A fault during the final flash write must never offer damaged songs to the player.
//   g++ -std=gnu++17 -O1 -Itests/stubs -DSTUB_REAL_TASKS -o test_pack_upload tests/test_pack_upload.cpp -lcrypto -lpthread
// Run it from the top folder (it starts tools/send_pack.py): ./test_pack_upload <a pack> <a second pack with fewer songs>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>
#include <csignal>
#include <atomic>
#include <thread>
#define STUB_PIPES
#include "../include/sound_pack.h"
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); _exit(1); } } while (0)
static const uint32_t AREA = 0x880000;
static std::vector<uint8_t> load(const std::string &path) {
  std::vector<uint8_t> d; FILE *f = fopen(path.c_str(), "rb"); CHECK(f);
  fseek(f, 0, SEEK_END); d.resize(ftell(f)); fseek(f, 0, SEEK_SET); CHECK(fread(d.data(), 1, d.size(), f) == d.size()); fclose(f); return d;
}
// The main loop polls as on the board, but no TCP server is needed.
static bool playing = false, moving = false;
static int grants = 0;
static void loop_once() { if (pack::poll(playing, moving) == pack::GRANTED) grants++; }
static int send_with_loop(const char *file, const char *cut = "0") {
  int request[2], reply[2];
  CHECK(pipe(request) == 0 && pipe(reply) == 0);
  const pid_t child = fork();
  CHECK(child >= 0);
  if (!child) {
    close(request[0]);
    close(reply[1]);
    CHECK(dup2(reply[0], STDIN_FILENO) >= 0 && dup2(request[1], STDOUT_FILENO) >= 0);
    close(request[1]);
    close(reply[0]);
    execlp("python3", "python3", "-B", "tests/send_pack_local.py", "test", file,
           "--cut-after", cut, (char *) nullptr);
    _exit(127);
  }
  close(request[1]);
  close(reply[0]);
  reply_pipe = reply[1];
  std::atomic<bool> looping{true};
  std::thread poller([&] { while (looping) { usleep(5000); loop_once(); } });
  pack::receive(request[0]);
  close(request[0]);
  close(reply[1]);
  looping = false;
  poller.join();
  loop_once();
  int status;
  CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status));
  return WEXITSTATUS(status);
}
int main(int argc, char **argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  signal(SIGPIPE, SIG_IGN);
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
  auto &s = pack::st();
  s.task_started = true;
  s.check_ok = pack::verify_area(); s.checked = true; s.reload = true;
  loop_once();
  printf("empty area: \"%s\"\n", pack::text());
  CHECK(!pack::st().valid && pack::file(e0.key) == nullptr);

  printf("a stale accept switch is harmless when the workshop is locked\n");
  pack::st().accept = true;
  CHECK(send_with_loop(argv[1]) == 1 && fake().erases == 0 && fake().writes == 0 && grants == 0);
  CHECK(!pack::st().accept && s.refuse && strstr(s.refuse_why, "workshop locked"));
  workshop::open = true;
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

  const auto saved = fake().mem;
  const auto erases = fake().erases;
  const auto writes = fake().writes;
  auto unchanged = [&] {
    CHECK(pack::st().valid && !pack::st().lock && !pack::st().accept);
    CHECK(fake().mem == saved && fake().erases == erases && fake().writes == writes);
    CHECK(pack::count() == pi.count && pack::file(gone) == nullptr);
  };
  printf("the transfer breaks off: old songs untouched\n");
  pack::st().accept = true;
  CHECK(send_with_loop(argv[1], "300000") == 2);
  unchanged();

  printf("too little free memory for the pack: old songs untouched\n");
  pack::st().accept = true;
  stub_block_limit = 3;
  CHECK(send_with_loop(argv[1]) == 1);
  stub_block_limit = -1;
  unchanged();

  printf("the checksum is wrong: old songs untouched\n");
  pack::st().accept = true;
  stub_after_sha = [](unsigned char *digest) { digest[0] ^= 1; };
  CHECK(send_with_loop(argv[1]) == 1);
  stub_after_sha = nullptr;
  unchanged();

  printf("the workshop locks just before writing: old songs untouched\n");
  pack::st().accept = true;
  stub_after_sha = [](unsigned char *) { workshop::open = false; };
  CHECK(send_with_loop(argv[1]) == 1);
  stub_after_sha = nullptr;
  unchanged();
  CHECK(!workshop::unlocked());

  printf("a fresh unlock and another try\n");
  workshop::open = true;
  pack::st().accept = true;
  CHECK(send_with_loop(argv[1]) == 0);
  CHECK(pack::st().valid && pack::count() == n_songs && memcmp(fake().mem.data(), first.data(), first.size()) == 0);

  printf("flash faults during a write: the area never passes the check with wrong contents\n");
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
