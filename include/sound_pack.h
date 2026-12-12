// The songs' own storage area, so that songs are stored once while updates over Wi-Fi still work.
//
// The program is kept twice on the 16 MB chip (the running one and the one before, for the fall-back after a bad
// update), so a song inside the program would take its room twice. The chip is therefore divided into two program
// slots of 3.5 MiB and ONE area of 8.5 MiB called "sounds" (partitions/parker.csv). The songs live there once, as
// one "song pack"; program updates over Wi-Fi do not carry them.
//
// The pack (made by tools/make_pack.py):
//   bytes 0 .. 4095      the index: "MGSP", version, number of songs, total length, a SHA-256, then per song a key
//                        (the same key as in make_shows.py), where it starts, how long it is, a CRC-32 of the file
//                        and its kind (1 = MP3, 2 = WAV)
//   bytes 4096 ..        the song files, one after the other
// The SHA-256 covers the index's own numbers and entries AND all the songs: a pack is used only if it matches.
// The firmware maps the whole area into memory once at start (reading it is then like reading an array) and gives the
// player a pointer to each song: the player code is the same as for a song stored in the program.
//
// Songs are offered only after the whole pack has been checked against its SHA-256: at every start (about a second,
// on this file's own task), and after a new pack has arrived. Until then, and whenever the check fails (a transfer
// or a flash over USB that broke off, a damaged chip), the garage has no songs and says why; everything else works.
//
// A new pack arrives over Wi-Fi on TCP port 7778 (tools/send_pack.py): only while the switch "Songs: accept a new
// pack" is on and the workshop is unlocked. The main loop stops the player and closes the songs to readers.
// Receive the whole pack into PSRAM and check its SHA-256 before touching flash. The single songs area is then
// replaced in place, the songs read back and checked, the index written last and read back. Cutting power during
// that final write can still cost the old songs. The sender supplies the checksum, so use a trusted network.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace pack {

static const uint32_t MAGIC = 0x5053474D;        // "MGSP", little-endian
static const uint16_t VERSION = 2;
static const int MAX_SONGS = 32;
static const uint32_t INDEX_BYTES = 4096;        // one flash sector; written last by an upload
static const int KEY_LEN = 16;
enum Kind : uint8_t { K_MP3 = 1, K_WAV = 2 };

#pragma pack(push, 1)
struct Entry { char key[KEY_LEN]; uint32_t offset; uint32_t length; uint32_t crc32; uint8_t kind; uint8_t pad[3]; };   // 32 bytes
struct Index { uint32_t magic; uint16_t version; uint16_t count; uint32_t total; uint8_t sha256[32]; Entry e[MAX_SONGS]; };
#pragma pack(pop)
static const int HEAD_BYTES = 12;                // magic, version, count, total: the part before the SHA-256

// Is this a sound index? Checks everything a pointer handed to the player depends on: every song lies inside the
// pack and after the index, they do not overlap (they must be in rising order), keys end and are not repeated.
// Returns nullptr if it is fine, else what is wrong (for the log and the page). (Whether the songs themselves are
// whole is the SHA-256's job.)
inline const char *check(const Index &ix, uint32_t area_bytes) {
  if (ix.magic != MAGIC) return "no song pack here";
  if (ix.version != VERSION) return "song pack of another version";
  if (ix.count == 0) return "song pack: no songs";
  if (ix.count > MAX_SONGS) return "song pack: too many songs";
  if (ix.total < INDEX_BYTES || ix.total > area_bytes) return "song pack: longer than the songs area";
  uint32_t at = INDEX_BYTES;
  for (int i = 0; i < ix.count; i++) {
    const Entry &e = ix.e[i];
    if (e.key[0] == 0 || memchr(e.key, 0, KEY_LEN) == nullptr) return "song pack: a key is damaged";
    if (e.kind != K_MP3 && e.kind != K_WAV) return "song pack: unknown kind of file";
    if (e.length == 0 || e.offset < at || e.offset > ix.total || e.length > ix.total - e.offset) return "song pack: a song lies outside the pack";
    at = e.offset + e.length;
    for (int k = 0; k < i; k++) if (strncmp(ix.e[k].key, e.key, KEY_LEN) == 0) return "song pack: a key is there twice";
  }
  return nullptr;
}
inline int find(const Index &ix, const char *key) {
  for (int i = 0; i < ix.count && i < MAX_SONGS; i++) if (strncmp(ix.e[i].key, key, KEY_LEN) == 0) return i;
  return -1;
}

}  // namespace pack

#ifndef PACK_PC_TEST
#include <atomic>
#include <lwip/sockets.h>
#include "workshop.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "esphome/components/audio/audio.h"

namespace pack {

static const int PORT = 7778;
static const int64_t UPLOAD_MAX_US = 600000000;  // the workshop itself also closes after ten minutes
enum UploadState : uint8_t { U_IDLE = 0, U_ASKING, U_RECEIVING, U_CHECKING, U_DONE, U_FAILED };

struct State {
  const esp_partition_t *part = nullptr;
  const uint8_t *map = nullptr;                  // the whole area, readable like memory
  // What the player may use: a copy of the index in memory, made by the main loop from a pack whose SHA-256 was
  // found right. Nothing here points at the chip's index, so erasing the area cannot change it under a reader.
  bool valid = false;
  Index ix;
  esphome::audio::AudioFile file[MAX_SONGS];
  const char *problem = "being checked";
  // between the two tasks (single words, written by one side each)
  bool lock = false;                    // main loop: the songs are closed (a new pack is coming, or its index is not read yet)
  std::atomic<bool> want = false;                    // worker: "may I start?"; main loop answers with grant or refuse
  std::atomic<bool> grant = false, refuse = false;
  std::atomic<bool> xfer = false;                    // main loop sets it with the grant; the worker clears it when it is done
  std::atomic<bool> playing_now = true;              // main loop, every pass: is anything playing right now
  std::atomic<bool> accept = false;                  // the switch "Songs: accept a new pack"
  std::atomic<bool> checked = false, check_ok = false;      // worker: the pack in the area has been checked against its SHA-256
  std::atomic<bool> reload = false;                  // worker: finished; the main loop reads the index again and opens the songs
  std::atomic<uint8_t> up = U_IDLE;
  std::atomic<uint32_t> up_total = 0, up_done = 0;
  const char *refuse_why = "";
  std::atomic<const char *> up_text{""};
  bool task_started = false;
};
inline State &st() { static State s; return s; }

// from the grant until the worker has finished (also before the first byte has arrived)
inline bool uploading() { const State &s = st(); return s.xfer || s.up == U_RECEIVING || s.up == U_CHECKING; }
inline bool open() { const State &s = st(); return s.valid && !s.lock; }
// A song for the player, or nullptr (no checked pack, no such song, or a new pack is coming in).
inline const esphome::audio::AudioFile *file(const char *key) {
  State &s = st();
  if (!open()) return nullptr;
  const int i = find(s.ix, key);
  return i < 0 ? nullptr : &s.file[i];
}
inline uint32_t length(const char *key) { State &s = st(); if (!open()) return 0; const int i = find(s.ix, key); return i < 0 ? 0 : s.ix.e[i].length; }
// The song with this key, but only if it is the very file a show was made from (length and CRC-32 from show_data.h).
inline const esphome::audio::AudioFile *file_for_show(const char *key, uint32_t bytes, uint32_t crc) {
  State &s = st();
  if (!open()) return nullptr;
  const int i = find(s.ix, key);
  return i >= 0 && s.ix.e[i].length == bytes && s.ix.e[i].crc32 == crc ? &s.file[i] : nullptr;
}
inline int count() { return open() ? st().ix.count : 0; }
inline uint32_t used() { return open() ? st().ix.total : 0; }
inline uint32_t area() { return st().part ? st().part->size : 0; }
// receiving fills the bar to nine tenths; reading it back and writing the index are the rest
inline float progress() {
  const State &s = st();
  if (s.up == U_CHECKING) return 0.95f;
  return s.up_total ? 0.9f * (float) s.up_done / (float) s.up_total : 0.0f;
}

// SHA-256 over the index's numbers and entries and over the songs, as make_pack.py computes it.
inline bool sha_begin(mbedtls_sha256_context &c, const Index &ix) {
  mbedtls_sha256_init(&c);
  return mbedtls_sha256_starts(&c, 0) == 0 &&
         mbedtls_sha256_update(&c, (const unsigned char *) &ix, HEAD_BYTES) == 0 &&
         mbedtls_sha256_update(&c, (const unsigned char *) ix.e, sizeof(Entry) * ix.count) == 0;
}
// The pack that is in the area now: is it whole? Reads the whole pack (worker task; about a second).
inline bool verify_area() {
  State &s = st();
  if (!s.part || !s.map) return false;
  Index ix; memcpy(&ix, s.map, sizeof(ix));
  if (check(ix, s.part->size)) return false;
  mbedtls_sha256_context c;
  bool ok = sha_begin(c, ix);
  for (uint32_t p = INDEX_BYTES; ok && p < ix.total; p += 65536) {
    ok = mbedtls_sha256_update(&c, s.map + p, ix.total - p < 65536 ? ix.total - p : 65536) == 0;
    vTaskDelay(1);
  }
  uint8_t got[32];
  ok = ok && mbedtls_sha256_finish(&c, got) == 0 && memcmp(got, ix.sha256, 32) == 0;
  mbedtls_sha256_free(&c);
  return ok;
}
// Main loop: take the index of the checked pack into memory and build what the player gets.
inline void load() {
  State &s = st();
  s.valid = false;
  if (!s.part) { s.problem = "this garage's storage has no songs area (old layout)"; return; }
  if (!s.map) { s.problem = "the songs area could not be opened"; return; }
  if (!s.checked) { s.problem = "being checked"; return; }
  memcpy(&s.ix, s.map, sizeof(s.ix));
  const char *bad = check(s.ix, s.part->size);
  if (bad) { s.problem = bad; return; }
  if (!s.check_ok) { s.problem = "song pack is damaged or incomplete: send it again"; return; }
  for (int i = 0; i < s.ix.count; i++) {
    s.file[i].data = s.map + s.ix.e[i].offset;
    s.file[i].length = s.ix.e[i].length;
    s.file[i].file_type = s.ix.e[i].kind == K_WAV ? esphome::audio::AudioFileType::WAV : esphome::audio::AudioFileType::MP3;
  }
  s.problem = nullptr;
  s.valid = true;
}
inline void begin() {
  State &s = st();
  s.part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "sounds");
  if (s.part) {
    esp_partition_mmap_handle_t h;
    const void *p = nullptr;
    if (esp_partition_mmap(s.part, 0, s.part->size, ESP_PARTITION_MMAP_DATA, &p, &h) == ESP_OK) s.map = (const uint8_t *) p;
  }
  load();                                        // "being checked" (or: no area)
}

// ---- receiving a new pack (the worker task) ---------------------------------------------------------------------------
inline void reply(int c, const char *text) { lwip_send(c, text, strlen(text), 0); }
inline bool read_all(int c, uint8_t *buf, size_t n, int64_t deadline_us) {
  size_t got = 0;
  while (got < n) {
    if (esp_timer_get_time() > deadline_us) return false;
    const int r = lwip_recv(c, buf + got, n - got, 0);
    if (r <= 0) return false;                    // closed, or 10 s without a byte
    got += r;
  }
  return true;
}
inline void fail(int c, const char *why) {
  State &s = st();
  s.up_text = why;
  ESP_LOGW("songs", "new pack refused or failed: %s", why);
  if (c >= 0) { reply(c, "ERR "); reply(c, why); reply(c, "\n"); }
}
// Small blocks fit around the sound buffers. Refuse a pack that will not fit, even if it would fit in flash.
struct Staging {
  static constexpr uint32_t BLOCK = 65536;
  uint8_t *blocks[0x880000 / BLOCK] = {};       // at most the size of the songs area
  bool reserve(uint32_t bytes) {
    if (bytes > sizeof(blocks) / sizeof(*blocks) * BLOCK) return false;
    for (uint32_t at = 0; at < bytes; at += BLOCK) {
      auto &b = blocks[at / BLOCK];
      b = (uint8_t *) heap_caps_malloc(bytes - at < BLOCK ? bytes - at : BLOCK, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!b) return false;
    }
    return true;
  }
  uint8_t *chunk(uint32_t at) const { return blocks[at / BLOCK] + at % BLOCK; }
  ~Staging() { for (auto *b : blocks) if (b) heap_caps_free(b); }
};

inline void receive(int c) {
  State &s = st();
  const int64_t deadline = esp_timer_get_time() + UPLOAD_MAX_US;
  // the first line: "MGUP <total bytes> <the pack's SHA-256, 64 hex digits>\n"
  char line[128]; int n = 0;
  const int64_t line_deadline = esp_timer_get_time() + 20000000;
  while (n < (int) sizeof(line) - 1) {
    if (esp_timer_get_time() > line_deadline) return;          // a caller that says nothing useful is dropped
    if (lwip_recv(c, line + n, 1, 0) != 1) return;
    if (line[n] == '\n') break;
    n++;
  }
  line[n] = 0;
  unsigned long total = 0; char hex[80] = "";
  if (sscanf(line, "MGUP %lu %79s", &total, hex) != 2 || strlen(hex) != 64) { fail(c, "not a pack upload"); return; }
  if (!s.part || !s.map) { fail(c, "this garage has no songs area"); return; }
  if (total < INDEX_BYTES + 1 || total > s.part->size) { fail(c, "pack does not fit the songs area"); return; }
  uint8_t want[32];
  for (int i = 0; i < 32; i++) { unsigned v = 0; if (sscanf(hex + 2 * i, "%2x", &v) != 1) { fail(c, "bad checksum text"); return; } want[i] = (uint8_t) v; }
  static uint8_t first[INDEX_BYTES];             // the index is kept back and written last
  static uint8_t buf[4096];
  static Index ix;
  if (!read_all(c, first, INDEX_BYTES, deadline)) { fail(c, "transfer broke off before anything was changed"); return; }
  memcpy(&ix, first, sizeof(ix));
  {
    const char *bad = check(ix, s.part->size);
    if (bad || ix.total != total || memcmp(ix.sha256, want, 32) != 0) { fail(c, bad ? bad : "index does not match the upload"); return; }
  }
  // Ask the main loop. It grants only with the switch on, nothing playing and no motor moving; with the grant it has
  // already stopped the player and closed the songs. Only then is the first byte erased.
  s.grant = false; s.refuse = false; s.up = U_ASKING; s.want = true;
  for (int i = 0; i < 150 && !s.grant && !s.refuse; i++) vTaskDelay(pdMS_TO_TICKS(20));
  s.want = false;
  if (!s.grant) vTaskDelay(pdMS_TO_TICKS(80));   // a grant given in the very moment of giving up still counts
  if (!s.grant) { s.up = U_IDLE; fail(c, s.refuse ? s.refuse_why : "Parker did not answer"); return; }
  // Granted: the songs are closed and the player has been told to stop. Wait until the main loop has seen nothing
  // playing for half a second on end (the player's own task has then let go of what it was reading); if that does
  // not happen within 6 s, give the songs back untouched.
  {
    int quiet = 0;
    for (int i = 0; i < 300 && quiet < 25; i++) { vTaskDelay(pdMS_TO_TICKS(20)); quiet = s.playing_now ? 0 : quiet + 1; }
    if (quiet < 25) { s.accept = false; s.up = U_IDLE; fail(c, "Parker did not go quiet"); s.xfer = false; s.reload = true; return; }
  }
  s.up_total = total; s.up_done = 0; s.up = U_RECEIVING;
  Staging stage;
  bool ok = stage.reserve(total - INDEX_BYTES);
  const char *why = "not enough free memory for the pack: try a smaller one or use USB";
  if (ok) reply(c, "OK\n");

  uint32_t at = INDEX_BYTES, said = 0;
  mbedtls_sha256_context sha;
  if (!sha_begin(sha, ix)) { ok = false; why = "could not start the checksum"; }
  while (at < total && ok) {
    if (!workshop::unlocked() || !s.accept) { ok = false; why = "workshop locked or transfer cancelled"; break; }
    const uint32_t n = total - at < sizeof(buf) ? total - at : sizeof(buf);
    uint8_t *chunk = stage.chunk(at - INDEX_BYTES);      // 4096-byte chunks never straddle two blocks
    if (!read_all(c, chunk, n, deadline)) { ok = false; why = "transfer broke off before anything was changed"; break; }
    if (mbedtls_sha256_update(&sha, chunk, n) != 0) { ok = false; why = "could not check received songs"; break; }
    at += n; s.up_done = at;
    if (at - said >= 262144) { said = at; char p[32]; snprintf(p, sizeof(p), "P %lu\n", (unsigned long) at); reply(c, p); }
  }
  uint8_t got[32];
  if (ok && (mbedtls_sha256_finish(&sha, got) != 0 || memcmp(got, want, 32) != 0)) {
    ok = false; why = "checksum of what arrived is wrong: send the pack again";
  }
  mbedtls_sha256_free(&sha);

  // The workshop can have closed during the transfer. Check again at the point of no return. Once we start
  // replacing the single copy in flash, finish even if the workshop closes or the sender goes away.
  if (ok && (!workshop::unlocked() || !s.accept)) { ok = false; why = "workshop locked or transfer cancelled"; }
  const bool committing = ok;
  if (ok) {
    s.up = U_CHECKING;
    s.checked = false; s.check_ok = false;
    if (esp_partition_erase_range(s.part, 0, INDEX_BYTES) != ESP_OK) { ok = false; why = "could not erase the index"; }
  }
  for (at = INDEX_BYTES; ok && at < total; at += sizeof(buf)) {
    if ((at - INDEX_BYTES) % Staging::BLOCK == 0) {
      const uint32_t span = (total - at + 4095) & ~4095U;
      const uint32_t len = span < Staging::BLOCK ? span : Staging::BLOCK;
      if (esp_partition_erase_range(s.part, at, len) != ESP_OK) { ok = false; why = "could not erase"; break; }
      vTaskDelay(1);
    }
    const uint32_t n = total - at < sizeof(buf) ? total - at : sizeof(buf);
    memcpy(buf, stage.chunk(at - INDEX_BYTES), n);       // keep flash writes independent of PSRAM access
    if (esp_partition_write(s.part, at, buf, n) != ESP_OK) { ok = false; why = "could not write"; break; }
  }
  if (ok) {
    if (!sha_begin(sha, ix)) { ok = false; why = "could not start checking flash"; }
    for (uint32_t p = INDEX_BYTES; p < total && ok; p += sizeof(buf)) {
      const uint32_t len = total - p < sizeof(buf) ? total - p : sizeof(buf);
      if (esp_partition_read(s.part, p, buf, len) != ESP_OK || mbedtls_sha256_update(&sha, buf, len) != 0) {
        ok = false; why = "could not check what was written"; break;
      }
      if ((p & 0xFFFF) == 0) vTaskDelay(1);
    }
    if (ok && (mbedtls_sha256_finish(&sha, got) != 0 || memcmp(got, want, 32) != 0)) {
      ok = false; why = "what was written does not read back right";
    }
    mbedtls_sha256_free(&sha);
  }
  if (ok && esp_partition_write(s.part, 0, first, INDEX_BYTES) != ESP_OK) { ok = false; why = "could not write the index"; }
  if (ok && (esp_partition_read(s.part, 0, buf, INDEX_BYTES) != ESP_OK || memcmp(buf, first, INDEX_BYTES) != 0)) {
    ok = false; why = "the index does not read back right";
    esp_partition_erase_range(s.part, 0, INDEX_BYTES);          // no half-written index is left behind
  }
  if (ok) {
    ESP_LOGI("songs", "new pack stored, %lu bytes", (unsigned long) total);
    reply(c, "DONE\n");
  } else {
    fail(c, why);
  }
  if (committing) {                            // on a flash fault, see whether the old pack is still whole
    s.check_ok = ok || verify_area();
    s.checked = true;
  }
  s.up = ok ? U_DONE : U_FAILED;
  s.accept = false;                              // one pack per switching on
  s.xfer = false;
  s.reload = true;                               // the main loop reads the index and opens the songs again
}
inline void task(void *) {
  State &s = st();
  // first, the pack that is already there: whole? (after a start, also after a flash over USB)
  s.check_ok = verify_area(); s.checked = true; s.reload = true;
  ESP_LOGI("songs", "song pack on the chip: %s", s.check_ok ? "whole" : "none, or not whole");
  const int srv = lwip_socket(AF_INET, SOCK_STREAM, 0);
  int yes = 1;
  struct sockaddr_in a; memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(PORT);
  if (srv < 0 || lwip_setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) != 0 ||
      lwip_bind(srv, (struct sockaddr *) &a, sizeof(a)) != 0 || lwip_listen(srv, 1) != 0) {
    ESP_LOGW("songs", "the pack listener could not start (new packs cannot be received until the next restart)");
    if (srv >= 0) lwip_close(srv);
    vTaskDelete(nullptr);
    return;
  }
  for (;;) {
    const int c = lwip_accept(srv, nullptr, nullptr);
    if (c < 0) { vTaskDelay(pdMS_TO_TICKS(200)); continue; }
    struct timeval tv = {10, 0};
    lwip_setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    lwip_setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    receive(c);
    vTaskDelay(pdMS_TO_TICKS(100));
    lwip_close(c);
  }
}
// Results of poll() for the caller (parker.yaml).
enum Poll : uint8_t { NOTHING = 0, GRANTED, ENDED };
// From the main loop, every pass. `playing` = a sound, a show or a game is on; `moving` = a door or gate move runs
// or waits. GRANTED: an upload has just been allowed: the caller stops the player NOW (the songs are already closed).
// ENDED: an upload or the start-up check has just finished and the index has been read again.
inline uint8_t poll(bool playing, bool moving) {
  State &s = st();
  s.playing_now = playing;
  if (!s.task_started && s.part && s.map) { s.task_started = xTaskCreate(task, "packup", 6144, nullptr, 2, nullptr) == pdPASS; }
  const bool unlocked = workshop::unlocked();
  if (!unlocked) s.accept = false;
  // a finished check or transfer first: its index is read and the songs opened, unless another transfer has the lock
  if (s.reload) {
    s.reload = false;
    load();
    if (!s.xfer) s.lock = false;
    return ENDED;
  }
  if (s.want && !s.grant && !s.refuse && !s.xfer) {
    if (!unlocked) { s.refuse_why = "workshop locked: hold both pads together for 5 seconds"; s.refuse = true; }
    else if (!s.accept) { s.refuse_why = "switch 'Songs: accept a new pack' is off"; s.refuse = true; }
    else if (!s.checked) { s.refuse_why = "Parker is still checking its songs: try again in a moment"; s.refuse = true; }
    else if (playing) { s.refuse_why = "Parker is playing: stop it first"; s.refuse = true; }
    else if (moving) { s.refuse_why = "a door or the gate is moving: try again in a moment"; s.refuse = true; }
    else { s.lock = true; s.xfer = true; s.grant = true; return GRANTED; }
  }
  return NOTHING;
}
// one line for the page
inline const char *text() {
  static char b[128];
  State &s = st();
  if (s.up == U_RECEIVING || s.up == U_CHECKING) {
    snprintf(b, sizeof(b), "%s a new pack: %d %%", s.up == U_CHECKING ? "checking" : "receiving", (int) (progress() * 100.0f));
    return b;
  }
  if (!s.valid) { snprintf(b, sizeof(b), "no songs: %s", s.up == U_FAILED ? s.up_text.load() : (s.problem ? s.problem : "")); return b; }
  snprintf(b, sizeof(b), "%d songs, %.1f of %.1f MB", (int) s.ix.count, s.ix.total / 1e6, s.part->size / 1e6);
  return b;
}

}  // namespace pack
#endif
