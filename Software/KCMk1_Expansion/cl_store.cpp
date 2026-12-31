/***************************************************************************************
   cl_store.cpp — the N/A files (cl_store.h). The record is built and checked here; the
   card itself is Teensy's SD library on BUILTIN_SDCARD, or a map on the host.
****************************************************************************************/
#include "cl_store.h"
#include "checklist.h"
#include <string.h>
#include <stdio.h>

static const uint8_t NAME_LEN = 32, MAX_LISTS = 64;
static const size_t  REC_MAX = 4 + 1 + NAME_LEN + 1 + MAX_LISTS * 8 + 1;

static size_t build(uint8_t *r, const char *name, const uint64_t *masks, uint8_t n) {
  size_t o = 0;
  memcpy(r, "KCNA", 4); o = 4;
  r[o++] = 1;
  memset(r + o, 0, NAME_LEN); strncpy((char *)r + o, name, NAME_LEN - 1); o += NAME_LEN;
  r[o++] = n;
  memcpy(r + o, masks, (size_t)n * 8); o += (size_t)n * 8;
  uint8_t x = 0; for (size_t i = 0; i < o; i++) x ^= r[i];
  r[o++] = x;
  return o;
}

static bool parse(const uint8_t *r, size_t len, const char *name, uint64_t *masks, uint8_t n) {
  if (len < 4 + 1 + NAME_LEN + 1 + 1 || memcmp(r, "KCNA", 4) || r[4] != 1) return false;
  char nm[NAME_LEN + 1]; memcpy(nm, r + 5, NAME_LEN); nm[NAME_LEN] = 0;
  if (strncmp(nm, name, NAME_LEN - 1)) return false;      // another vessel with the same hash
  uint8_t cnt = r[5 + NAME_LEN];
  size_t need = 4 + 1 + NAME_LEN + 1 + (size_t)cnt * 8 + 1;
  if (len != need) return false;
  uint8_t x = 0; for (size_t i = 0; i + 1 < len; i++) x ^= r[i];
  if (x != r[len - 1]) return false;
  memset(masks, 0, (size_t)n * 8);
  memcpy(masks, r + 6 + NAME_LEN, (size_t)(cnt < n ? cnt : n) * 8);
  return true;
}

static bool allZero(const uint64_t *m, uint8_t n) { for (uint8_t i = 0; i < n; i++) if (m[i]) return false; return true; }

#if defined(KCM_HOST)
#include <map>
#include <vector>
static std::map<uint32_t, std::vector<uint8_t>> g_files;
static bool g_hostCard = true;
void clStoreHostCard(bool present) { g_hostCard = present; }
void clStoreHostReset() { g_files.clear(); g_hostCard = true; }
int  clStoreHostFiles() { return (int)g_files.size(); }
bool clStoreBegin() { return g_hostCard; }
bool clStoreLoad(uint32_t hash, const char *name, uint64_t *masks, uint8_t n) {
  if (!g_hostCard) return false;
  auto it = g_files.find(hash);
  return it != g_files.end() && parse(it->second.data(), it->second.size(), name, masks, n);
}
bool clStoreSave(uint32_t hash, const char *name, const uint64_t *masks, uint8_t n) {
  if (!g_hostCard) return false;
  if (allZero(masks, n)) { g_files.erase(hash); return true; }
  uint8_t r[REC_MAX]; size_t len = build(r, name, masks, n);
  g_files[hash] = std::vector<uint8_t>(r, r + len);
  return true;
}
#else
#include <SD.h>
static void path(char *p, size_t n, uint32_t hash) { snprintf(p, n, "/CHECK/%08lX.NA", (unsigned long)hash); }
bool clStoreBegin() {
  if (!SD.begin(BUILTIN_SDCARD)) return false;
  if (!SD.exists("/CHECK")) SD.mkdir("/CHECK");
  return true;
}
bool clStoreLoad(uint32_t hash, const char *name, uint64_t *masks, uint8_t n) {
  char p[24]; path(p, sizeof p, hash);
  File f = SD.open(p, FILE_READ);
  if (!f) return false;
  uint8_t r[REC_MAX]; size_t len = f.read(r, sizeof r);
  f.close();
  return parse(r, len, name, masks, n);
}
bool clStoreSave(uint32_t hash, const char *name, const uint64_t *masks, uint8_t n) {
  char p[24]; path(p, sizeof p, hash);
  if (SD.exists(p)) SD.remove(p);
  if (allZero(masks, n)) return true;
  File f = SD.open(p, FILE_WRITE);
  if (!f) return false;
  uint8_t r[REC_MAX]; size_t len = build(r, name, masks, n);
  bool ok = f.write(r, len) == len;
  f.close();
  return ok;
}
#endif
