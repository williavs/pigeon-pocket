// Per-game top-5 high scores + settings persistence (Preferences on ESP32, file in simulator) + RNG.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

#ifndef SIM_BUILD
#include <Preferences.h>
#endif

enum ScreenId { SCR_BOOT, SCR_MENU, SCR_SETTINGS, SCR_PLAY, SCR_PAUSE, SCR_OVER, SCR_SCORES };

struct ScoreRow {
  char init[4];
  int32_t pts;
};

struct ScoreTable {
  uint32_t magic;
  uint8_t count;
  uint8_t pad[3];
  ScoreRow row[5];
  uint32_t crc;
};


namespace scores_detail {

static constexpr uint32_t TABLE_MAGIC = 0x544E5331u; // "TNS1"
static uint32_t rngState = 0x12345678u;

#ifndef SIM_BUILD
static Preferences prefs;
static bool prefsOpen = false;
#else
static const char *simFile = "/tmp/tinsel-scores.dat";
struct SimRecord {
  uint32_t keyHash;
  ScoreTable tbl;
};
struct SimStore {
  uint32_t magic;
  int32_t vol, bright;
  uint32_t nRecs;
  SimRecord recs[16];
  uint32_t crc;
};
static SimStore simCache = {};
static bool simLoaded = false;
#endif

static uint32_t fnv1a(const void *data, size_t len) {
  const uint8_t *p = (const uint8_t *)data;
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

static ScoreTable emptyTable() {
  ScoreTable t = {};
  t.magic = TABLE_MAGIC;
  t.count = 0;
  t.crc = fnv1a(&t, offsetof(ScoreTable, crc));
  return t;
}

static bool validTable(const ScoreTable &t) {
  if (t.magic != TABLE_MAGIC || t.count > 5) return false;
  if (fnv1a(&t, offsetof(ScoreTable, crc)) != t.crc) return false;
  for (uint8_t i = 0; i < t.count; i++) {
    if (t.row[i].pts < 0 || t.row[i].init[3] != '\0') return false;
    for (int j = 0; j < 3; j++) {
      char ch = t.row[i].init[j];
      if (!((ch >= 'A' && ch <= 'Z') || ch == ' ' || (ch >= '0' && ch <= '9'))) return false;
    }
    if (i > 0 && t.row[i].pts > t.row[i - 1].pts) return false;
  }
  return true;
}

#ifdef SIM_BUILD
static void simSaveFile() {
  simCache.magic = TABLE_MAGIC;
  simCache.crc = fnv1a(&simCache, offsetof(SimStore, crc));
  FILE *f = fopen(simFile, "wb");
  if (!f) return;
  fwrite(&simCache, sizeof(simCache), 1, f);
  fclose(f);
}

static void simLoadFile() {
  if (simLoaded) return;
  simLoaded = true;
  simCache = {};
  simCache.magic = TABLE_MAGIC;
  simCache.vol = 7;
  simCache.bright = 8;
  FILE *f = fopen(simFile, "rb");
  if (!f) return;
  SimStore tmp = {};
  size_t got = fread(&tmp, 1, sizeof(tmp), f);
  fclose(f);
  if (got == sizeof(tmp) && tmp.magic == TABLE_MAGIC && tmp.nRecs <= 16 &&
      fnv1a(&tmp, offsetof(SimStore, crc)) == tmp.crc) {
    simCache = tmp;
    if (simCache.vol < 0 || simCache.vol > 10) simCache.vol = 7;
    if (simCache.bright < 1 || simCache.bright > 10) simCache.bright = 8;
  }
}
#endif

} // namespace scores_detail

static inline void rndSeed(uint32_t s) {
  scores_detail::rngState = s ? s : 0x6D2B79F5u;
}

uint32_t rnd(uint32_t n) {
  if (n <= 1) return 0;
  uint32_t x = scores_detail::rngState;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  scores_detail::rngState = x;
  return x % n;
}

static inline void scoresInit() {
#ifndef SIM_BUILD
  if (!scores_detail::prefsOpen) {
    scores_detail::prefsOpen = scores_detail::prefs.begin("tinsel", false);
  }
#else
  scores_detail::simLoadFile();
#endif
}

static inline ScoreTable scoresLoadRaw(const char *gameName) {
  scoresInit();
  if (!gameName) return scores_detail::emptyTable();
  uint32_t kh = scores_detail::fnv1a(gameName, strlen(gameName));
#ifndef SIM_BUILD
  char key[14];
  snprintf(key, sizeof(key), "s_%08lx", (unsigned long)kh);
  ScoreTable t = {};
  if (scores_detail::prefs.getBytesLength(key) == sizeof(ScoreTable)) {
    scores_detail::prefs.getBytes(key, &t, sizeof(ScoreTable));
    if (scores_detail::validTable(t)) return t;
  }
  return scores_detail::emptyTable();
#else
  for (uint32_t i = 0; i < scores_detail::simCache.nRecs; i++) {
    if (scores_detail::simCache.recs[i].keyHash == kh) {
      const ScoreTable &t = scores_detail::simCache.recs[i].tbl;
      return scores_detail::validTable(t) ? t : scores_detail::emptyTable();
    }
  }
  return scores_detail::emptyTable();
#endif
}

static inline ScoreTable scoresLoad(const char *gameName, int uncle) {   // somebody got there first: one score to beat
  ScoreTable t = scoresLoadRaw(gameName); if (!t.count && uncle > 0) { t.count = 1; memcpy(t.row[0].init, "WV3", 4); t.row[0].pts = uncle; } return t;
}

static inline void scoresSave(const char *gameName, ScoreTable t) {
  scoresInit();
  if (!gameName) return;
  t.magic = scores_detail::TABLE_MAGIC;
  t.crc = scores_detail::fnv1a(&t, offsetof(ScoreTable, crc));
  uint32_t kh = scores_detail::fnv1a(gameName, strlen(gameName));
#ifndef SIM_BUILD
  char key[14];
  snprintf(key, sizeof(key), "s_%08lx", (unsigned long)kh);
  scores_detail::prefs.putBytes(key, &t, sizeof(ScoreTable));
#else
  for (uint32_t i = 0; i < scores_detail::simCache.nRecs; i++) {
    if (scores_detail::simCache.recs[i].keyHash == kh) {
      scores_detail::simCache.recs[i].tbl = t;
      scores_detail::simSaveFile();
      return;
    }
  }
  if (scores_detail::simCache.nRecs < 16) {
    scores_detail::simCache.recs[scores_detail::simCache.nRecs++] = { kh, t };
    scores_detail::simSaveFile();
  }
#endif
}

static inline bool scoresQualifies(const ScoreTable &t, int pts) {
  if (pts <= 0) return false;
  return t.count < 5 || pts > t.row[4].pts;
}

static inline int scoresInsert(const char *gameName, const char *initials, int pts, int uncle) {
  ScoreTable t = scoresLoad(gameName, uncle);
  if (!scoresQualifies(t, pts)) return -1;
  int pos = t.count;
  for (int i = 0; i < t.count; i++) {
    if (pts > t.row[i].pts) { pos = i; break; }
  }
  if (pos >= 5) return -1;
  int end = (t.count < 5) ? t.count : 4;
  for (int i = end; i > pos; i--) t.row[i] = t.row[i - 1];
  for (int j = 0; j < 3; j++) {
    char c = initials ? initials[j] : 'A';
    t.row[pos].init[j] = ((c >= 'A' && c <= 'Z') || c == ' ') ? c : 'A';
  }
  t.row[pos].init[3] = '\0';
  t.row[pos].pts = pts;
  if (t.count < 5) t.count++;
  scoresSave(gameName, t);
  return pos;
}

static inline void settingsLoad(int &vol, int &bright) {
  scoresInit();
#ifndef SIM_BUILD
  int v = scores_detail::prefs.getInt("loud", 5);
  int b = scores_detail::prefs.getInt("bri", 8);
  vol = (v >= 0 && v <= 10) ? v : 5;
  bright = (b >= 1 && b <= 10) ? b : 8;
#else
  vol = scores_detail::simCache.vol;
  bright = scores_detail::simCache.bright;
#endif
}

static inline int hintsLoad() {
#ifndef SIM_BUILD
  return scores_detail::prefs.getInt("hints", 6);
#else
  return 6;
#endif
}
static inline void hintsSave(int n) {
#ifndef SIM_BUILD
  scores_detail::prefs.putInt("hints", n);
#else
  (void)n;
#endif
}

static inline void settingsSave(int vol, int bright) {
  scoresInit();
  if (vol < 0) vol = 0;
  if (vol > 10) vol = 10;
  if (bright < 1) bright = 1;
  if (bright > 10) bright = 10;
#ifndef SIM_BUILD
  scores_detail::prefs.putInt("loud", vol);
  scores_detail::prefs.putInt("bri", bright);
#else
  scores_detail::simCache.vol = vol;
  scores_detail::simCache.bright = bright;
  scores_detail::simSaveFile();
#endif
}
