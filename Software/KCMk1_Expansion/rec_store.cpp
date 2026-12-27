/***************************************************************************************
   rec_store.cpp — the recorder's files (rec_store.h).
****************************************************************************************/
#include "rec_store.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *const FILE_NAMES[] = { "SUMMARY.TXT", "EVENTS.CSV", "TRACK.CSV" };
static void flightDir(char *p, size_t n, uint32_t f) { snprintf(p, n, "/FLIGHTS/%04lu", (unsigned long)f); }
static void flightFile(char *p, size_t n, uint32_t f, uint8_t which) {
  snprintf(p, n, "/FLIGHTS/%04lu/%s", (unsigned long)f, FILE_NAMES[which]);
}
static const char *INDEX = "/FLIGHTS/INDEX.CSV";
static const char *INDEX_HEADER = "number,vessel,date,mission_s,real_s,end";

/*-------------------------------------------------------------------------------------
  The card: a few calls, two ways
-------------------------------------------------------------------------------------*/
#if defined(KCM_HOST)
#include <string>
#include <vector>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

static std::string g_root = "/tmp/kcm_rec_card";
static bool     g_card = true;
static uint64_t g_free = 8ull << 30;
static size_t   g_slow = 0;
static uint64_t g_perDelete = 0;
static FILE    *g_open[2];

static std::string real(const char *p) { return g_root + p; }
static bool cardOk() { return g_card; }
static bool mkdirP(const char *p) { mkdir(real(p).c_str(), 0755); return true; }
static bool existsP(const char *p) { struct stat st; return stat(real(p).c_str(), &st) == 0; }
static void removeP(const char *p) { ::remove(real(p).c_str()); }
static void rmdirP(const char *p) { ::rmdir(real(p).c_str()); }
static bool writeWhole(const char *p, const std::string &s) {
  FILE *f = fopen(real(p).c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); fclose(f); return ok;
}
static bool readWhole(const char *p, std::string &s) {
  FILE *f = fopen(real(p).c_str(), "rb"); if (!f) return false;
  char b[512]; size_t k; s.clear();
  while ((k = fread(b, 1, sizeof b, f)) > 0) s.append(b, k);
  fclose(f); return true;
}
template <class F> static bool eachChunk(const char *p, F fn) {
  FILE *f = fopen(real(p).c_str(), "rb"); if (!f) return false;
  char b[512]; size_t k;
  while ((k = fread(b, 1, sizeof b, f)) > 0) fn(b, k);
  fclose(f); return true;
}
static bool openAppend(uint8_t i, const char *p) { g_open[i] = fopen(real(p).c_str(), "ab"); return g_open[i] != nullptr; }
static size_t writeOpen(uint8_t i, const uint8_t *b, size_t n) {
  if (!g_open[i]) return 0;
  if (g_slow && n > g_slow) n = g_slow;
  return fwrite(b, 1, n, g_open[i]);
}
static void flushOpen() { for (FILE *f : g_open) if (f) fflush(f); }
static void closeOpen() { for (FILE *&f : g_open) if (f) { fclose(f); f = nullptr; } }

void rsHostReset(const char *dir) {
  closeOpen();
  g_root = dir; g_card = true; g_free = 8ull << 30; g_slow = 0; g_perDelete = 0;
  std::string cmd = "rm -rf '" + g_root + "' && mkdir -p '" + g_root + "'";
  if (system(cmd.c_str()) != 0) fprintf(stderr, "rsHostReset: %s\n", cmd.c_str());
}
void rsHostCard(bool present) { g_card = present; }
void rsHostFree(uint64_t bytes, uint64_t perDelete) { g_free = bytes; g_perDelete = perDelete; }
void rsHostSlow(size_t n) { g_slow = n; }
int rsHostFlights() {
  DIR *d = opendir(real("/FLIGHTS").c_str()); if (!d) return 0;
  int n = 0; struct dirent *e;
  while ((e = readdir(d))) if (e->d_name[0] != '.' && strcmp(e->d_name, "INDEX.CSV")) n++;
  closedir(d); return n;
}
uint64_t rsFreeBytes() { return g_free; }
bool rsBegin() { if (!g_card) return false; mkdirP("/FLIGHTS"); return true; }
#else
#include <SD.h>
#include <string>
static File g_open[2];
static bool cardOk() { return true; }
static bool mkdirP(const char *p) { return SD.exists(p) || SD.mkdir(p); }
static bool existsP(const char *p) { return SD.exists(p); }
static void removeP(const char *p) { SD.remove(p); }
static void rmdirP(const char *p) { SD.rmdir(p); }
static bool writeWhole(const char *p, const std::string &s) {
  if (SD.exists(p)) SD.remove(p);
  File f = SD.open(p, FILE_WRITE); if (!f) return false;
  bool ok = f.write((const uint8_t *)s.data(), s.size()) == s.size(); f.close(); return ok;
}
static bool readWhole(const char *p, std::string &s) {
  File f = SD.open(p, FILE_READ); if (!f) return false;
  char b[512]; int k; s.clear();
  while ((k = f.read(b, sizeof b)) > 0) s.append(b, (size_t)k);
  f.close(); return true;
}
template <class F> static bool eachChunk(const char *p, F fn) {
  File f = SD.open(p, FILE_READ); if (!f) return false;
  char b[512]; int k;
  while ((k = f.read(b, sizeof b)) > 0) fn(b, (size_t)k);
  f.close(); return true;
}
static bool openAppend(uint8_t i, const char *p) { g_open[i] = SD.open(p, FILE_WRITE); return (bool)g_open[i]; }
static size_t writeOpen(uint8_t i, const uint8_t *b, size_t n) { return g_open[i] ? g_open[i].write(b, n) : 0; }
static void flushOpen() { for (File &f : g_open) if (f) f.flush(); }
static void closeOpen() { for (File &f : g_open) if (f) f.close(); }
uint64_t rsFreeBytes() { uint64_t t = SD.totalSize(), u = SD.usedSize(); return t > u ? t - u : 0; }
bool rsBegin() { if (!SD.begin(BUILTIN_SDCARD)) return false; mkdirP("/FLIGHTS"); return true; }
#endif

/*-------------------------------------------------------------------------------------
  The index
-------------------------------------------------------------------------------------*/
static bool readIndex(std::string &s) { return cardOk() && readWhole(INDEX, s); }

template <class F> static void eachIndexEntry(const std::string &s, F fn) {
  size_t i = 0;
  while (i < s.size()) {
    size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size();
    std::string line = s.substr(i, e - i);
    if (!line.empty() && line[0] >= '0' && line[0] <= '9') fn((uint32_t)strtoul(line.c_str(), nullptr, 10), line);
    i = e + 1;
  }
}

uint32_t rsNextNumber() {
  std::string s; uint32_t hi = 0;
  if (readIndex(s)) eachIndexEntry(s, [&](uint32_t n, const std::string &) { if (n > hi) hi = n; });
  // A folder with no index line (a power cut before the index was written) is not reused
  char p[32];
  while (true) { flightDir(p, sizeof p, hi + 1); if (!cardOk() || !existsP(p)) break; hi++; }
  return hi + 1;
}

uint32_t rsOldest() {
  std::string s; uint32_t lo = 0;
  if (readIndex(s)) eachIndexEntry(s, [&](uint32_t n, const std::string &) { if (!lo || n < lo) lo = n; });
  return lo;
}

bool rsIndexSet(uint32_t n, const char *line) {
  if (!cardOk()) return false;
  std::string s, out = std::string(INDEX_HEADER) + "\n";
  bool put = false;
  if (readIndex(s)) eachIndexEntry(s, [&](uint32_t m, const std::string &l) {
    if (m == n) { if (line) { out += line; out += "\n"; } put = true; }
    else { out += l; out += "\n"; }
  });
  if (!put && line) { out += line; out += "\n"; }
  return writeWhole(INDEX, out);
}

bool rsEachIndexLine(void (*fn)(const char *)) {
  std::string s;
  if (!readIndex(s)) return false;
  fn(INDEX_HEADER);
  eachIndexEntry(s, [&](uint32_t, const std::string &l) { fn(l.c_str()); });
  return true;
}

/*-------------------------------------------------------------------------------------
  A flight
-------------------------------------------------------------------------------------*/
static bool writeAll(uint8_t i, const char *t) {     // a slow card takes it in pieces
  size_t n = strlen(t), done = 0;
  for (int tries = 0; done < n && tries < 1000; tries++) {
    size_t w = writeOpen(i, (const uint8_t *)t + done, n - done);
    if (!w) return false;
    done += w;
  }
  return done == n;
}

bool rsOpenFlight(uint32_t n, const char *eventsHeader, const char *trackHeader) {
  if (!cardOk()) return false;
  char p[40];
  flightDir(p, sizeof p, n);
  if (!mkdirP("/FLIGHTS") || !mkdirP(p)) return false;
  closeOpen();
  flightFile(p, sizeof p, n, RS_EVENTS_FILE);
  if (!openAppend(RS_EVENTS, p)) return false;
  flightFile(p, sizeof p, n, RS_TRACK_FILE);
  if (!openAppend(RS_TRACK, p)) { closeOpen(); return false; }
  return writeAll(RS_EVENTS, eventsHeader) && writeAll(RS_TRACK, trackHeader);
}

size_t rsWrite(uint8_t file, const uint8_t *b, size_t n) { return file < 2 && cardOk() ? writeOpen(file, b, n) : 0; }
void rsFlush() { flushOpen(); }
void rsCloseFlight() { closeOpen(); }

bool rsWriteSummary(uint32_t n, const char *text) {
  if (!cardOk()) return false;
  char p[40]; flightFile(p, sizeof p, n, RS_SUMMARY);
  return writeWhole(p, text);
}

bool rsDelete(uint32_t n) {
  if (!cardOk()) return false;
  char p[40];
  for (uint8_t w = 0; w < 3; w++) { flightFile(p, sizeof p, n, w); removeP(p); }
  flightDir(p, sizeof p, n);
  bool had = existsP(p);
  rmdirP(p);
#if defined(KCM_HOST)
  if (had) g_free += g_perDelete;
#endif
  rsIndexSet(n, nullptr);
  return had;
}

bool rsEachLine(uint32_t n, uint8_t which, void (*fn)(const char *)) {
  if (!cardOk() || which > 2) return false;
  flushOpen();
  char p[40]; flightFile(p, sizeof p, n, which);
  // A line at a time, so a track of megabytes never sits in RAM
  char line[400]; size_t len = 0;
  bool ok = eachChunk(p, [&](const char *b, size_t k) {
    for (size_t i = 0; i < k; i++) {
      if (b[i] == '\n') { line[len] = 0; fn(line); len = 0; }
      else if (len < sizeof line - 1) line[len++] = b[i];
    }
  });
  if (ok && len) { line[len] = 0; fn(line); }
  return ok;
}
