// sampler: six pads. Record anything through the mic (up to 2.0 s at 24 kHz),
// auto-trim + DC remove + fade + normalise, play immediately (0 delay) with non-destructive pitch,
// reverse, ring-mod ("robot"), start/end crop, 1-level undo. Full 16-bit copy kept in PSRAM until
// power-off; persisted as 8-bit G.711 mu-law in LittleFS (capped for 128 KB min_spiffs), written
// only from the main loop while nothing is playing.
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zine.h"
#include "synth.h"
#include "scores.h"
#include "hw.h"

#ifndef SIM_BUILD
#include <LittleFS.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sampler {

enum {
  PADS = 6,
  MAX_LEN = 48000,          // 2.0 s at 24 kHz
  PRE_ROLL = 120,           // 5 ms before first sound at 24 kHz
  POST_TAIL = 72,           // 3 ms tail after last sound at 24 kHz
  FADE_LEN = 72,            // 3 ms fade at both ends
  NORM_PEAK = 26000,
  QUIET_PEAK = 250,
  MAX_STORE_BYTES = 96000,  // 4.0 s total across 6 pads (fits 128 KB min_spiffs with LittleFS overhead)
  MAX_STORE_BLOCKS = 28,    // 4 KB LittleFS blocks (of 32 total, leaving room for metadata + GC)
  WAVE_COLS = 228,          // full-width waveform columns on Screen 2
  AB_LEAVE_TICKS = 25,      // 0.50 s at 50 Hz -> leave app (Screen 1) / stop jam (Screen 3)
  REC_WAIT_TICKS = 3,       // 60 ms grace window before recording starts (A+B guard)
  REC_MIN_TICKS = 9,        // 0.18 s minimum hold to commit a recording
  B_WAIT_TICKS = 3,         // 60 ms grace window for B on Screen 1 (A+B guard)
  UNDO_OFFER_TICKS = 200,   // 4.0 s undo offer on Screen 1
  PREVIEW_GAP_TICKS = 13,   // 0.26 s min gap while repeating (<= 3.85/s, strictly <= 4/s)
};

enum Screen { SCR_PADS = 0, SCR_CHANGE = 1, SCR_JAM = 2 };
enum Choice { CH_PITCH = 0, CH_REV = 1, CH_ROBOT = 2, CH_START = 3, CH_END = 4, CH_RECOVR = 5, CH_DEL = 6, CH_COUNT = 7 };
enum UndoKind { UNDO_NONE = 0, UNDO_DELETE = 1, UNDO_RECOVR = 2 };

struct PadMeta {
  uint32_t len;             // 0 = empty, else 2..MAX_LEN
  uint32_t start;           // 0..len-2
  uint32_t end;             // start+2..len
  int8_t pitch;             // -12..+12 semitones
  uint8_t reverse;          // 0 or 1
  uint8_t robot;            // 0 or 1 (ring modulation)
  uint8_t pad;
};

struct StoreMeta {
  uint32_t magic;
  uint16_t ver;
  uint16_t pad;
  PadMeta p[PADS];
  uint32_t crc;
};

static constexpr uint32_t STORE_MAGIC = 0x534D5031u; // "SMP1"
static constexpr uint16_t STORE_VER = 1;

// ---- G.711 8-bit mu-law <-> 16-bit signed linear PCM ----
static inline uint8_t ulawEnc(int16_t pcm) {
  static constexpr int32_t BIAS = 0x84;
  static constexpr int32_t CLIP = 32635;
  int32_t sign = (pcm < 0) ? 0x80 : 0x00;
  int32_t mag = (pcm < 0) ? -(int32_t)pcm : (int32_t)pcm;
  if (mag > CLIP) mag = CLIP;
  mag += BIAS;
  int exp = 7;
  for (int32_t mask = 0x4000; (mag & mask) == 0 && exp > 0; exp--, mask >>= 1) {}
  int mant = (mag >> (exp + 3)) & 0x0F;
  return (uint8_t)(~(sign | (exp << 4) | mant));
}

static inline int16_t ulawDec(uint8_t code) {
  static constexpr int32_t BIAS = 0x84;
  uint8_t u = (uint8_t)(~code);
  int sign = u & 0x80;
  int exp = (u >> 4) & 0x07;
  int mant = u & 0x0F;
  int32_t mag = (((mant << 3) + BIAS) << exp) - BIAS;
  return (int16_t)(sign ? -mag : mag);
}

// ---- post-recording DSP: DC remove -> silence gate -> trim (keep 5 ms pre-roll) -> DC -> norm 26000 -> 3 ms fades ----
static bool processCapture(int16_t *buf, uint32_t inLen, uint32_t &outLen) {
  outLen = 0;
  if (!buf || inLen < 48) return false;
  if (inLen > MAX_LEN) inLen = MAX_LEN;

  // 1. Remove DC over raw capture so DC offset does not defeat silence trim
  int64_t sum = 0;
  for (uint32_t i = 0; i < inLen; i++) sum += buf[i];
  int32_t dc = (int32_t)(sum / (int64_t)inLen);
  int32_t pk = 0;
  for (uint32_t i = 0; i < inLen; i++) {
    int32_t v = (int32_t)buf[i] - dc;
    if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
    buf[i] = (int16_t)v;
    int32_t a = v < 0 ? -v : v;
    if (a > pk) pk = a;
  }
  if (pk < QUIET_PEAK) return false;

  // 2. Trim silence at both ends, keeping 5 ms (120 samples) before first sound
  int32_t thr = pk / 25;
  if (thr < 160) thr = 160;
  if (thr >= pk) thr = pk - 1;
  uint32_t s0 = 0, s1 = inLen - 1;
  while (s0 < inLen) {
    int32_t v = buf[s0]; if ((v < 0 ? -v : v) >= thr) break;
    s0++;
  }
  if (s0 >= inLen) return false;
  while (s1 > s0) {
    int32_t v = buf[s1]; if ((v < 0 ? -v : v) >= thr) break;
    s1--;
  }
  uint32_t st = (s0 > PRE_ROLL) ? (s0 - PRE_ROLL) : 0;
  uint32_t en = (s1 + 1 + POST_TAIL < inLen) ? (s1 + 1 + POST_TAIL) : inLen;
  uint32_t n = en - st;
  if (n < 2) return false;
  if (st > 0) memmove(buf, buf + st, n * sizeof(int16_t));

  // 3. Second-pass DC removal on trimmed slice
  sum = 0;
  for (uint32_t i = 0; i < n; i++) sum += buf[i];
  dc = (int32_t)(sum / (int64_t)n);
  int32_t pk2 = 0;
  for (uint32_t i = 0; i < n; i++) {
    int32_t v = (int32_t)buf[i] - dc;
    if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
    buf[i] = (int16_t)v;
    int32_t a = v < 0 ? -v : v;
    if (a > pk2) pk2 = a;
  }
  if (pk2 < QUIET_PEAK) return false;

  // 4. Normalise to peak of 26000
  float scale = (float)NORM_PEAK / (float)pk2;
  for (uint32_t i = 0; i < n; i++) {
    int32_t v = (int32_t)lroundf((float)buf[i] * scale);
    if (v > 32767) v = 32767; else if (v < -32767) v = -32767;
    buf[i] = (int16_t)v;
  }

  // 5. Fade 3 ms at both ends (zero-crossing endpoints, click-free)
  uint32_t fl = FADE_LEN;
  if (fl * 2 > n) fl = n / 2;
  for (uint32_t i = 0; i < fl; i++) {
    float w = (float)i / (float)fl;
    buf[i] = (int16_t)lroundf((float)buf[i] * w);
    buf[n - 1 - i] = (int16_t)lroundf((float)buf[n - 1 - i] * w);
  }
  outLen = n;
  return true;
}

// ---- state (PSRAM buffers allocated once, never in audio task) ----
static int16_t *pcm[PADS] = {};
static int16_t *recBuf = nullptr;
static int16_t *undoPcm = nullptr;
static PadMeta meta[PADS] = {};
static PadMeta undoMeta[PADS] = {};
static int undoPcmPad = -1;
static uint32_t undoPcmLen = 0;
static bool hasUndo = false;
static bool loaded = false;
static bool fsReady = false;
static bool dirtyMeta = false;
static bool dirtyPcm[PADS] = {};
static uint8_t waveHi[PADS][WAVE_COLS];   // precomputed 0..23 px positive envelope
static uint8_t waveLo[PADS][WAVE_COLS];   // precomputed 0..23 px negative envelope

// UI state
static Screen screen = SCR_PADS;
static int sel = 0;                       // 0..5 = pads 1..6, 6 = jam
static int jamCol = 0;                    // column 0..2 remembered when stepping onto jam
static int curPad = 0;                    // pad being edited on Screen 2
static int changeChoice = CH_PITCH;       // 0..6 on Screen 2
static bool deleteArmed = false;

static bool recording = false;            // active recording screen
static bool recPending = false;           // 60 ms A+B guard before recording screen opens
static bool recFromChange = false;        // true when recording over from Screen 2
static bool recWaitRel = false;           // ignore A until released after auto-stop at 2.0 s
static int recPad = 0;
static int recHoldTicks = 0;
static Key recKey = K_A;
static float recLevelVis = 0, recPeakVis = 0;

static bool bPending = false;             // 60 ms A+B guard before B acts on Screen 1
static int bPendingTicks = 0;
static bool abBlock = false;              // wait until both A & B released after chord
static bool abHeld = false;
static int ab = 0;
static int rep = 0, repDir = 0;
static int previewCooldown = 0;
static bool previewPending = false;

static UndoKind undoKind = UNDO_NONE;
static int undoPad = -1;
static int undoTicks = 0;

static char stripAlert[40] = {};
static int stripAlertTicks = 0;
static int stripShake = 0;
static int quietTicks = 0;
static float t = 0;
static uint8_t padGlow[PADS] = {};

#ifdef SIM_BUILD
static const char *simDir = "/tmp/pigeon-sampler";
static uint32_t simWriteCount = 0;
static uint32_t simWriteBlockedWhileBusy = 0;
#endif

static void setStripAlert(const char *msg, bool shake = true) {
  strlcpy_(stripAlert, msg, sizeof stripAlert);
  stripAlertTicks = 125; // 2.5 s
  if (shake) stripShake = 14;
}

static void triggerStripShake() {
  stripShake = 14;
}

static void clearStripAlert() {
  stripAlert[0] = 0;
  stripAlertTicks = 0;
}

static inline uint32_t blocksFor(uint32_t bytes) { return bytes ? (bytes + 4095u) / 4096u : 0u; }

static uint32_t storedBytes(int skipPad = -1) {
  uint32_t sum = 0;
  for (int i = 0; i < PADS; i++) if (i != skipPad) sum += meta[i].len;
  return sum;
}

static uint32_t storedBlocks(int skipPad = -1) {
  uint32_t sum = 0;
  for (int i = 0; i < PADS; i++) if (i != skipPad) sum += blocksFor(meta[i].len);
  return sum;
}

static uint32_t remainingSamples() {
  uint32_t ub = storedBytes();
  uint32_t ubl = storedBlocks();
  uint32_t rb = (ub < MAX_STORE_BYTES) ? (MAX_STORE_BYTES - ub) : 0u;
  uint32_t rbl = (ubl < MAX_STORE_BLOCKS) ? (MAX_STORE_BLOCKS - ubl) * 4096u : 0u;
  return rb < rbl ? rb : rbl;
}

static bool canFit(int targetPad, uint32_t newLen) {
  if (newLen > MAX_LEN) return false;
  uint32_t b = storedBytes(targetPad) + newLen;
  uint32_t bl = storedBlocks(targetPad) + blocksFor(newLen);
  return b <= MAX_STORE_BYTES && bl <= MAX_STORE_BLOCKS;
}

static bool canFitAny(int targetPad) {
  return canFit(targetPad, 2400u); // at least 0.1 s left
}

static void buildWave(int p) {
  if (p < 0 || p >= PADS) return;
  memset(waveHi[p], 0, WAVE_COLS);
  memset(waveLo[p], 0, WAVE_COLS);
  uint32_t n = meta[p].len;
  if (!pcm[p] || n < 2) return;
  const int16_t *s = pcm[p];
  for (int col = 0; col < WAVE_COLS; col++) {
    uint32_t a = (uint32_t)((uint64_t)col * n / WAVE_COLS);
    uint32_t b = (uint32_t)((uint64_t)(col + 1) * n / WAVE_COLS);
    if (b <= a) b = a + 1;
    if (b > n) b = n;
    int32_t hi = 0, lo = 0;
    uint32_t step = (b - a) > 96 ? (b - a) / 96 : 1;
    for (uint32_t i = a; i < b; i += step) {
      int32_t v = s[i];
      if (v > hi) hi = v;
      if (v < lo) lo = v;
    }
    int h = (int)((hi * 23 + 14000) / 28000);
    int l = (int)(((-lo) * 23 + 14000) / 28000);
    if (h > 23) h = 23;
    if (l > 23) l = 23;
    if (h < 1 && hi > 200) h = 1;
    if (l < 1 && (-lo) > 200) l = 1;
    waveHi[p][col] = (uint8_t)h;
    waveLo[p][col] = (uint8_t)l;
  }
}

static void allocBuffers() {
  for (int i = 0; i < PADS; i++) {
    if (!pcm[i]) pcm[i] = (int16_t *)hwBigAlloc(MAX_LEN * sizeof(int16_t));
  }
  if (!recBuf) recBuf = (int16_t *)hwBigAlloc(MAX_LEN * sizeof(int16_t));
  if (!undoPcm) undoPcm = (int16_t *)hwBigAlloc(MAX_LEN * sizeof(int16_t));
}

static bool initFs() {
#ifndef SIM_BUILD
  if (fsReady) return true;
  fsReady = LittleFS.begin(true);
#else
  mkdir(simDir, 0755);
  fsReady = true;
#endif
  return fsReady;
}

static void padPath(int i, char *out, size_t n) {
#ifndef SIM_BUILD
  snprintf(out, n, "/s_%d.ul", i);
#else
  snprintf(out, n, "%s/s_%d.ul", simDir, i);
#endif
}

static void metaPath(char *out, size_t n) {
#ifndef SIM_BUILD
  snprintf(out, n, "/s_meta.bin");
#else
  snprintf(out, n, "%s/s_meta.bin", simDir);
#endif
}

static bool validMeta(const StoreMeta &sm) {
  if (sm.magic != STORE_MAGIC || sm.ver != STORE_VER) return false;
  if (scores_detail::fnv1a(&sm, offsetof(StoreMeta, crc)) != sm.crc) return false;
  uint32_t totB = 0, totBl = 0;
  for (int i = 0; i < PADS; i++) {
    const PadMeta &m = sm.p[i];
    if (m.len > MAX_LEN || m.pitch < -12 || m.pitch > 12 || m.reverse > 1 || m.robot > 1) return false;
    if (m.len == 1) return false;
    if (m.len >= 2 && (m.start >= m.len || m.end > m.len || m.end < m.start + 2)) return false;
    totB += m.len;
    totBl += blocksFor(m.len);
  }
  return totB <= MAX_STORE_BYTES && totBl <= MAX_STORE_BLOCKS;
}

static void load() {
  if (loaded) return;
  loaded = true;
  allocBuffers();
  memset(meta, 0, sizeof meta);
  for (int i = 0; i < PADS; i++) { dirtyPcm[i] = false; buildWave(i); }
  dirtyMeta = false;
  if (!initFs()) return;

  char mp[96];
  metaPath(mp, sizeof mp);
  StoreMeta sm = {};
  bool ok = false;
#ifndef SIM_BUILD
  if (LittleFS.exists(mp)) {
    File f = LittleFS.open(mp, "r");
    if (f) {
      ok = (f.size() == sizeof(StoreMeta)) && (f.read((uint8_t *)&sm, sizeof(StoreMeta)) == sizeof(StoreMeta));
      f.close();
    }
  }
#else
  FILE *mf = fopen(mp, "rb");
  if (mf) {
    ok = (fread(&sm, 1, sizeof(StoreMeta), mf) == sizeof(StoreMeta));
    fclose(mf);
  }
#endif
  if (!ok || !validMeta(sm)) return;

  uint8_t chunk[256];
  for (int i = 0; i < PADS; i++) {
    if (sm.p[i].len < 2 || !pcm[i]) continue;
    char pp[96];
    padPath(i, pp, sizeof pp);
    uint32_t need = sm.p[i].len;
    uint32_t got = 0;
#ifndef SIM_BUILD
    File pf = LittleFS.open(pp, "r");
    if (pf && (uint32_t)pf.size() == need) {
      while (got < need) {
        size_t want = need - got > sizeof(chunk) ? sizeof(chunk) : (size_t)(need - got);
        size_t rd = pf.read(chunk, want);
        if (rd == 0) break;
        for (size_t k = 0; k < rd; k++) pcm[i][got + k] = ulawDec(chunk[k]);
        got += (uint32_t)rd;
      }
    }
    if (pf) pf.close();
#else
    FILE *pf = fopen(pp, "rb");
    if (pf) {
      while (got < need) {
        size_t want = need - got > sizeof(chunk) ? sizeof(chunk) : (size_t)(need - got);
        size_t rd = fread(chunk, 1, want, pf);
        if (rd == 0) break;
        for (size_t k = 0; k < rd; k++) pcm[i][got + k] = ulawDec(chunk[k]);
        got += (uint32_t)rd;
      }
      fclose(pf);
    }
#endif
    if (got == need) {
      meta[i] = sm.p[i];
      buildWave(i);
    }
  }
}

static bool writing = false;
static bool anyDirty() {
  if (dirtyMeta) return true;
  for (int i = 0; i < PADS; i++) if (dirtyPcm[i]) return true;
  return false;
}
static bool isRecording() { return recording || recPending; }
static bool isPlaying() { for (int i = 0; i < PADS; i++) if (smpPlayhead((uint8_t)(i + 1)) >= 0.0f) return true; return false; }
static bool isWriting() { return writing || anyDirty(); }

// Write to LittleFS ONLY from the main loop, NEVER while anything is playing (flash writes stall audio). force=true is for sleep.
static bool flushSave(bool force = false) {
  if (!anyDirty()) return false;
  if (!force && (recording || recPending || synthBusy())) {
#ifdef SIM_BUILD
    simWriteBlockedWhileBusy++;
#endif
    return false;
  }
  writing = true;
  if (!initFs()) { writing = false; return false; }

  uint8_t chunk[256];
  for (int i = 0; i < PADS; i++) {
    if (!dirtyPcm[i]) continue;
    char pp[96];
    padPath(i, pp, sizeof pp);
#ifndef SIM_BUILD
    if (LittleFS.exists(pp)) LittleFS.remove(pp);
    if (meta[i].len >= 2 && pcm[i]) {
      File pf = LittleFS.open(pp, "w");
      bool wroteOk = false;
      if (pf) {
        uint32_t done = 0, need = meta[i].len;
        wroteOk = true;
        while (done < need) {
          size_t n = need - done > sizeof(chunk) ? sizeof(chunk) : (size_t)(need - done);
          for (size_t k = 0; k < n; k++) chunk[k] = ulawEnc(pcm[i][done + k]);
          if (pf.write(chunk, n) != n) { wroteOk = false; break; }
          done += (uint32_t)n;
        }
        pf.close();
      }
      if (!wroteOk) {
        if (LittleFS.exists(pp)) LittleFS.remove(pp);
        setStripAlert("no room left. delete one");
        writing = false;
        return false;
      }
    }
#else
    unlink(pp);
    bool padOk = true;
    if (meta[i].len >= 2 && pcm[i]) {
      FILE *pf = fopen(pp, "wb");
      padOk = false;
      if (pf) {
        uint32_t done = 0, need = meta[i].len;
        padOk = true;
        while (done < need) {
          size_t n = need - done > sizeof(chunk) ? sizeof(chunk) : (size_t)(need - done);
          for (size_t k = 0; k < n; k++) chunk[k] = ulawEnc(pcm[i][done + k]);
          if (fwrite(chunk, 1, n, pf) != n) { padOk = false; break; }
          done += (uint32_t)n;
        }
        fclose(pf);
      }
    }
    if (!padOk) { writing = false; return false; }
#endif
    dirtyPcm[i] = false;
  }

  StoreMeta sm = {};
  sm.magic = STORE_MAGIC;
  sm.ver = STORE_VER;
  for (int i = 0; i < PADS; i++) sm.p[i] = meta[i];
  sm.crc = scores_detail::fnv1a(&sm, offsetof(StoreMeta, crc));

  char mp[96];
  metaPath(mp, sizeof mp);
  bool metaOk = false;
#ifndef SIM_BUILD
  File mf = LittleFS.open(mp, "w");
  if (mf) { metaOk = (mf.write((const uint8_t *)&sm, sizeof(StoreMeta)) == sizeof(StoreMeta)); mf.close(); }
#else
  FILE *mf = fopen(mp, "wb");
  if (mf) { metaOk = (fwrite(&sm, 1, sizeof(StoreMeta), mf) == sizeof(StoreMeta)); fclose(mf); }
  if (metaOk) simWriteCount++;
#endif
  if (metaOk) dirtyMeta = false;
  writing = false;
  return metaOk;
}

static void wipeStorage() {
  smpStopTag(0);
  if (initFs()) {
    char p[96];
    metaPath(p, sizeof p);
#ifndef SIM_BUILD
    if (LittleFS.exists(p)) LittleFS.remove(p);
    for (int i = 0; i < PADS; i++) { padPath(i, p, sizeof p); if (LittleFS.exists(p)) LittleFS.remove(p); }
#else
    unlink(p);
    for (int i = 0; i < PADS; i++) { padPath(i, p, sizeof p); unlink(p); }
#endif
  }
  memset(meta, 0, sizeof meta);
  for (int i = 0; i < PADS; i++) { dirtyPcm[i] = false; buildWave(i); }
  dirtyMeta = false;
  hasUndo = false;
  undoKind = UNDO_NONE;
  undoPad = -1;
  undoTicks = 0;
}

#ifdef SIM_BUILD
static void resetMemoryForReload() {
  smpStopTag(0);
  memset(meta, 0, sizeof meta);
  for (int i = 0; i < PADS; i++) {
    if (pcm[i]) memset(pcm[i], 0, MAX_LEN * sizeof(int16_t));
    dirtyPcm[i] = false;
    buildWave(i);
  }
  dirtyMeta = false;
  loaded = false;
  fsReady = false;
}
#endif

// ---- public pad queries & playback (used by sampler and beats) ----
static inline bool padFilled(int idx) {
  return idx >= 0 && idx < PADS && pcm[idx] != nullptr && meta[idx].len >= 2;
}

static void playPad(int idx, float gain, uint32_t atFrame) {
  if (!padFilled(idx)) return;
  const PadMeta &m = meta[idx];
  UserSmp u = { pcm[idx], m.len, m.start, m.end, m.reverse != 0, m.robot != 0 };
  smpUser(u, gain, (float)m.pitch, atFrame, (uint8_t)(idx + 1));
}

static void restartPad(int idx) {
  if (!padFilled(idx)) return;
  smpStopTag((uint8_t)(idx + 1));
  playPad(idx, 0.9f, audioNow());
  padGlow[idx] = 10;
}

// ---- undo helpers ----
static void snapSettings() {
  memcpy(undoMeta, meta, sizeof meta);
  undoPcmPad = -1;
  undoPcmLen = 0;
  hasUndo = true;
}

static void snapWithPcm(int padIdx) {
  memcpy(undoMeta, meta, sizeof meta);
  if (padIdx >= 0 && padIdx < PADS && pcm[padIdx] && undoPcm) {
    undoPcmPad = padIdx;
    undoPcmLen = meta[padIdx].len;
    if (undoPcmLen > 0) memcpy(undoPcm, pcm[padIdx], undoPcmLen * sizeof(int16_t));
  } else {
    undoPcmPad = -1;
    undoPcmLen = 0;
  }
  hasUndo = true;
}

static bool applyUndo() {
  if (!hasUndo) return false;
  uint32_t tb = 0, tbl = 0;
  for (int i = 0; i < PADS; i++) { tb += undoMeta[i].len; tbl += blocksFor(undoMeta[i].len); }
  if (tb > MAX_STORE_BYTES || tbl > MAX_STORE_BLOCKS) return false;

  if (undoPcmPad >= 0 && undoPcmPad < PADS && pcm[undoPcmPad] && undoPcm) {
    smpStopTag((uint8_t)(undoPcmPad + 1));
    if (undoPcmLen > 0) memcpy(pcm[undoPcmPad], undoPcm, undoPcmLen * sizeof(int16_t));
    dirtyPcm[undoPcmPad] = true;
  }
  memcpy(meta, undoMeta, sizeof meta);
  if (undoPcmPad >= 0 && undoPcmPad < PADS) buildWave(undoPcmPad);
  dirtyMeta = true;
  hasUndo = false;
  return true;
}

// ---- recording lifecycle ----
static bool commitProcessed(int padIdx, const int16_t *src, uint32_t len) {
  if (padIdx < 0 || padIdx >= PADS || !pcm[padIdx] || len < 2 || len > MAX_LEN) return false;
  if (!canFit(padIdx, len)) {
    setStripAlert("no room left. delete one");
    return false;
  }
  snapWithPcm(padIdx);
  smpStopTag((uint8_t)(padIdx + 1));
  memcpy(pcm[padIdx], src, len * sizeof(int16_t));
  meta[padIdx] = { len, 0u, len, 0, 0, 0, 0 };
  buildWave(padIdx);
  dirtyPcm[padIdx] = true;
  dirtyMeta = true;
  return true;
}

static bool armCapture(int padIdx, Key key, bool fromChange) {
  if (padIdx < 0 || padIdx >= PADS || !recBuf || !pcm[padIdx]) return false;
  if (!canFitAny(padIdx)) {
    setStripAlert("no room left. delete one");
    return false;
  }
  clearStripAlert();
  smpStopTag(0);
  damp(-1);
  audioMute(true);
  micOn(true);
  micRecStart(recBuf, MAX_LEN);
  recPad = padIdx;
  recKey = key;
  recFromChange = fromChange;
  recHoldTicks = 1;
  recLevelVis = recPeakVis = 0.0f;
  if (fromChange) {
    recPending = false;
    recording = true;
  } else {
    // Wait 60 ms on Screen 1 before showing recording screen so A+B never starts a recording
    recPending = true;
    recording = false;
  }
  return true;
}

static void abortRecording() {
  if (!recording && !recPending) return;
  micRecStop();
  audioMute(false);
  recording = false;
  recPending = false;
  recHoldTicks = 0;
}

static void finishRecording() {
  uint32_t got = micRecStop();
  audioMute(false);
  recording = false;
  recPending = false;
  recHoldTicks = 0;

  uint32_t outLen = 0;
  if (!processCapture(recBuf, got, outLen)) {
    setStripAlert("too quiet. closer to the mic");
    return;
  }
  if (!commitProcessed(recPad, recBuf, outLen)) {
    return; // alert already set to "no room left. delete one"
  }
  clearStripAlert();
  if (recFromChange) {
    undoKind = UNDO_RECOVR;
    undoPad = recPad;
    undoTicks = UNDO_OFFER_TICKS;
  } else {
    undoKind = UNDO_NONE;
    undoPad = -1;
    undoTicks = 0;
  }
  // Play the result once by itself so she hears what she got
  restartPad(recPad);
}

static void begin() {
  load();
  t = 0;
  screen = SCR_PADS;
  sel = 0;
  jamCol = 0;
  curPad = 0;
  changeChoice = CH_PITCH;
  deleteArmed = false;
  recording = recPending = recFromChange = recWaitRel = false;
  recPad = 0;
  recHoldTicks = 0;
  bPending = abBlock = abHeld = false;
  bPendingTicks = 0;
  ab = rep = repDir = previewCooldown = 0;
  previewPending = false;
  hasUndo = false;
  undoKind = UNDO_NONE;
  undoPad = -1;
  undoTicks = 0;
  stripAlert[0] = 0;
  stripAlertTicks = stripShake = quietTicks = 0;
  recLevelVis = recPeakVis = 0.0f;
  for (uint8_t &g : padGlow) g = 0;
  setTone(T_WOOD);
  liveKeys(nullptr);
  micOn(true);
}

static bool flushForSleep() {
  abortRecording();
  smpStopTag(0);
  damp(-1);
  micOn(false);
  if (!anyDirty()) return true;
  bool ok = flushSave(true);
  return ok && !anyDirty();
}

static void exitApp() {
  abortRecording();
  smpStopTag(0);
  damp(-1);
  micOn(false);
  screen = SCR_PADS;
  bPending = false;
  flushSave();
  leave();
}

static void triggerPreview(bool isRepeat) {
  if (!padFilled(curPad)) return;
  if (!isRepeat || previewCooldown == 0) {
    restartPad(curPad);
    previewCooldown = PREVIEW_GAP_TICKS;
    previewPending = false;
  } else {
    previewPending = true;
  }
}

static void executePadsB(bool bStillHeld) {
  bPending = false;
  bPendingTicks = 0;
  // Active undo offer on this pad: B undoes once
  if (undoTicks > 0 && undoKind != UNDO_NONE && sel == undoPad) {
    if (applyUndo()) {
      clearStripAlert();
      undoKind = UNDO_NONE;
      undoPad = -1;
      undoTicks = 0;
    }
    return;
  }
  if (sel < PADS && padFilled(sel)) {
    curPad = sel;
    changeChoice = CH_PITCH;
    deleteArmed = false;
    previewCooldown = 0;
    previewPending = false;
    rep = 0;
    clearStripAlert();
    screen = SCR_CHANGE;
    (void)bStillHeld;
    return;
  }
  // B on an empty pad (or jam): nothing except the strip shakes
  triggerStripShake();
}

static void tickRecording(const Input &in) {
  // On Screen 1 (or pending), A+B cancels capture without saving and feeds the leave timer
  if (in.held[K_A] && in.held[K_B]) {
    if (!recFromChange) {
      abortRecording();
      abHeld = true;
      if (!abBlock && ++ab >= AB_LEAVE_TICKS) { abBlock = true; exitApp(); }
      return;
    }
  }
  // On Screen 2, B aborts recording and closes back to pads
  if (recFromChange && in.hit[K_B]) {
    abortRecording();
    screen = SCR_PADS;
    sel = curPad;
    clearStripAlert();
    return;
  }

  float lv = micRecLevel();
  recLevelVis += (lv - recLevelVis) * 0.45f;
  if (lv > recPeakVis) recPeakVis = lv; else recPeakVis *= 0.96f;

  // Released?
  if (!in.held[recKey]) {
    if (recHoldTicks < REC_MIN_TICKS) {
      abortRecording();
      setStripAlert("keep holding A");
    } else {
      finishRecording();
    }
    return;
  }

  recHoldTicks++;

  // Still in 60 ms A+B guard on Screen 1?
  if (recPending && recHoldTicks >= REC_WAIT_TICKS) {
    recPending = false;
    recording = true;
  }

  // Hit 2.0 s cap while held
  if (micRecCount() >= MAX_LEN) {
    finishRecording();
    recWaitRel = true;
  }
}

static void tickPads(const Input &in) {
  // Undo timer ticks down only on Screen 1
  if (undoTicks > 0) {
    if (--undoTicks == 0) { undoKind = UNDO_NONE; undoPad = -1; }
  }

  if (recWaitRel) {
    if (!in.held[K_A]) recWaitRel = false;
  }

  // A+B held 0.5 s leaves the app; never starts recording and never opens Screen 2
  if (in.held[K_A] && in.held[K_B]) {
    if (bPending) { bPending = false; bPendingTicks = 0; }
    abHeld = true;
    if (!abBlock) {
      if (++ab >= AB_LEAVE_TICKS) { abBlock = true; exitApp(); }
    }
    return;
  }
  ab = 0;
  if (abHeld) { abHeld = false; abBlock = true; }
  if (abBlock) {
    if (!in.held[K_A] && !in.held[K_B]) abBlock = false;
    else return;
  }

  // Pending B action (60 ms grace window so B-before-A chord never opens Screen 2)
  if (bPending) {
    if (!in.held[K_B] || ++bPendingTicks >= B_WAIT_TICKS) {
      executePadsB(in.held[K_B]);
      return;
    }
  }

  // Arrows move selection (silent, wraps sensibly; DOWN from lower row reaches jam)
  int dx = in.hit[K_RIGHT] - in.hit[K_LEFT];
  int dy = in.hit[K_DOWN] - in.hit[K_UP];
  bool anyArr = in.held[K_LEFT] || in.held[K_RIGHT] || in.held[K_UP] || in.held[K_DOWN];
  rep = anyArr ? rep + 1 : 0;
  if (rep > 18 && rep % 8 == 0) {
    dx = in.held[K_RIGHT] - in.held[K_LEFT];
    dy = in.held[K_DOWN] - in.held[K_UP];
  }
  if (dx || dy) {
    int prevSel = sel;
    if (sel < PADS) {
      int row = sel / 3, col = sel % 3;
      if (dx) col = (col + 3 + dx) % 3;
      if (dy > 0) {
        if (row == 0) sel = 3 + col;
        else { jamCol = col; sel = 6; }
      } else if (dy < 0) {
        if (row == 1) sel = col;
        else { jamCol = col; sel = 6; }
      } else {
        sel = row * 3 + col;
      }
    } else {
      // On jam tile
      if (dy < 0) sel = 3 + jamCol;
      else if (dy > 0) sel = jamCol;
    }
    if (sel != prevSel) {
      clearStripAlert();
      if (undoKind == UNDO_RECOVR) {
        undoKind = UNDO_NONE;
        undoPad = -1;
        undoTicks = 0;
      }
    }
  }

  // B press: enter 60 ms grace window
  if (in.hit[K_B] && !bPending) {
    bPending = true;
    bPendingTicks = 1;
    return;
  }

  // A press
  if (in.hit[K_A] && !recWaitRel) {
    if (sel == 6) {
      // Enter Screen 3 (jam)
      clearStripAlert();
      undoKind = UNDO_NONE;
      undoPad = -1;
      undoTicks = 0;
      screen = SCR_JAM;
      ab = 0;
      return;
    }
    if (padFilled(sel)) {
      // Full pad: play from start (0 delay); again while playing starts over
      restartPad(sel);
      return;
    }
    // Empty pad: hold A to record (60 ms grace before rec screen, 0.18 s min hold)
    armCapture(sel, K_A, false);
    return;
  }
}

static void tickChange(const Input &in) {
  if (recWaitRel) {
    if (!in.held[K_A]) recWaitRel = false;
  }

  if (previewCooldown > 0) previewCooldown--;
  if (previewPending && previewCooldown == 0) {
    restartPad(curPad);
    previewCooldown = PREVIEW_GAP_TICKS;
    previewPending = false;
  }

  // Delete confirmation: second A deletes, any other button cancels
  if (deleteArmed) {
    if (in.hit[K_A]) {
      snapWithPcm(curPad);
      smpStopTag((uint8_t)(curPad + 1));
      memset(&meta[curPad], 0, sizeof(PadMeta));
      buildWave(curPad);
      dirtyPcm[curPad] = true;
      dirtyMeta = true;
      deleteArmed = false;
      previewPending = false;
      undoKind = UNDO_DELETE;
      undoPad = curPad;
      undoTicks = UNDO_OFFER_TICKS;
      clearStripAlert();
      screen = SCR_PADS;
      sel = curPad;
      return;
    }
    if (in.hit[K_B]) {
      deleteArmed = false;
      return;
    }
    if (in.hit[K_UP] || in.hit[K_DOWN]) {
      deleteArmed = false;
      return;
    }
    if (in.hit[K_LEFT] || in.hit[K_RIGHT]) {
      deleteArmed = false;
      // fall through so LEFT/RIGHT also moves to adjacent choice
    } else {
      return;
    }
  }

  // B closes back to Screen 1 (A+B does nothing special on Screen 2)
  if (in.hit[K_B]) {
    previewPending = false;
    clearStripAlert();
    screen = SCR_PADS;
    sel = curPad;
    return;
  }

  // LEFT/RIGHT moves through the 7 choices (silent)
  int dx = in.hit[K_RIGHT] - in.hit[K_LEFT];
  if (dx) {
    changeChoice = (changeChoice + CH_COUNT + dx) % CH_COUNT;
    clearStripAlert();
    rep = 0;
  }

  // UP/DOWN changes value of pitch, start, end (repeats when held)
  int udHit = in.hit[K_UP] - in.hit[K_DOWN];
  int udHeld = in.held[K_UP] - in.held[K_DOWN];
  int ud = 0;
  bool isRepeat = false;
  if (udHit != 0) {
    ud = udHit;
    rep = 0;
    repDir = udHit;
  } else if (udHeld != 0 && udHeld == repDir) {
    rep++;
    if (rep >= 14 && (rep - 14) % 4 == 0) {
      ud = udHeld;
      isRepeat = true;
    }
  } else {
    rep = 0;
    repDir = udHeld;
  }

  PadMeta &m = meta[curPad];
  bool filled = padFilled(curPad);

  if (ud != 0 && filled) {
    bool changed = false;
    if (changeChoice == CH_PITCH) {
      int np = (int)m.pitch + ud;
      if (np < -12) np = -12; else if (np > 12) np = 12;
      if (np != m.pitch) { m.pitch = (int8_t)np; dirtyMeta = true; changed = true; }
    } else if (changeChoice == CH_START) {
      uint32_t step = m.len / 40u; if (step < 240u) step = 240u;
      uint32_t minSpan = m.len < 480u ? m.len : 480u; if (minSpan < 2u) minSpan = 2u;
      int32_t ns = (int32_t)m.start + ud * (int32_t)step;
      int32_t hi = (int32_t)m.end - (int32_t)minSpan;
      if (ns < 0) ns = 0; else if (ns > hi) ns = hi;
      if ((uint32_t)ns != m.start) { m.start = (uint32_t)ns; dirtyMeta = true; changed = true; }
    } else if (changeChoice == CH_END) {
      uint32_t step = m.len / 40u; if (step < 240u) step = 240u;
      uint32_t minSpan = m.len < 480u ? m.len : 480u; if (minSpan < 2u) minSpan = 2u;
      int32_t ne = (int32_t)m.end + ud * (int32_t)step;
      int32_t lo = (int32_t)m.start + (int32_t)minSpan;
      if (ne < lo) ne = lo; else if (ne > (int32_t)m.len) ne = (int32_t)m.len;
      if ((uint32_t)ne != m.end) { m.end = (uint32_t)ne; dirtyMeta = true; changed = true; }
    }
    if (changed) triggerPreview(isRepeat);
  }

  // A flips backwards/robot, does record over (hold), arms delete, or auditions value choices
  if (in.hit[K_A] && !recWaitRel) {
    switch (changeChoice) {
      case CH_REV:
        if (filled) { m.reverse ^= 1; dirtyMeta = true; triggerPreview(false); }
        break;
      case CH_ROBOT:
        if (filled) { m.robot ^= 1; dirtyMeta = true; triggerPreview(false); }
        break;
      case CH_RECOVR:
        armCapture(curPad, K_A, true);
        break;
      case CH_DEL:
        if (filled) { deleteArmed = true; clearStripAlert(); }
        break;
      case CH_PITCH:
      case CH_START:
      case CH_END:
        if (filled) triggerPreview(false);
        break;
      default:
        break;
    }
  }
}

static void tickJam(const Input &in) {
  // A+B held 0.5 s returns to Screen 1 (NOT out of the app)
  if (in.held[K_A] && in.held[K_B]) {
    if (++ab >= AB_LEAVE_TICKS) {
      ab = 0;
      abBlock = true; // require release on Screen 1 before Screen 1 A+B leave can count
      screen = SCR_PADS;
      sel = 6;
      clearStripAlert();
    }
    return;
  }
  ab = 0;

  // All 6 buttons play their pads at once; several can overlap
  for (int p = 0; p < PADS; p++) {
    Key k = STRING_KEY[p];
    if (!in.hit[k]) continue;
    if (padFilled(p)) {
      playPad(p, 0.9f, audioNow());
      padGlow[p] = 10;
    }
  }
}

static void tick(const Input &in) {
  t += DT;
  frontLight(recording ? 1 : 0); if (recording) backLight(INKS_EMBER[X_SPOT], .9f);   // both lights on = it is listening
  if (stripAlertTicks > 0) {
    if (--stripAlertTicks == 0) stripAlert[0] = 0;
  }
  if (stripShake > 0) stripShake--;
  for (uint8_t &g : padGlow) if (g) g--;

  if (recording || recPending) {
    tickRecording(in);
    return;
  }

  // Deferred main-loop LittleFS flush once nothing is playing
  if (anyDirty()) {
    if (!synthBusy()) {
      if (++quietTicks >= 6) { quietTicks = 0; flushSave(); }
    } else {
      quietTicks = 0;
    }
  }

  if (screen == SCR_PADS) tickPads(in);
  else if (screen == SCR_CHANGE) tickChange(in);
  else tickJam(in);
}

// ---- drawing helpers (photocopied gig-flyer look, cut-paper waveforms, TYPE font or bigger) ----
static void drawStrip(GFXcanvas16 &c, Inks in, const char *msg, bool alert, float holdProg = 0.0f) {
  const int SY = 120, SH = 15;
  int sx = 0;
  if (stripShake > 0) {
    static const int8_t OFF[8] = { -3, 3, -2, 2, -2, 1, -1, 0 };
    sx = OFF[(14 - stripShake) & 7];
  }
  bool hi = alert || (stripShake > 0);
  uint16_t bg = hi ? in[X_SPOT] : in[X_INK];
  uint16_t fg = hi ? in[X_INK] : in[X_PAPER];
  c.fillRect(0, SY, W, SH, bg);
  c.drawFastHLine(0, SY, W, in[X_INK]);
  if (holdProg > 0.0f) {
    int pw = (int)(holdProg * W);
    if (pw > W) pw = W;
    c.fillRect(0, SY, pw, 3, in[X_SPOT]);
  }
  type(c, TYPE, 6 + sx, SY + 11, msg, fg, 0, W);
}

// Small cut-paper waveform inside a pad tile
static void drawMiniWave(GFXcanvas16 &c, Inks in, int p, int wx, int wy, int ww, int wh, bool onSpot) {
  if (!padFilled(p) || ww < 4 || wh < 8) return;
  const PadMeta &m = meta[p];
  int mid = wy + wh / 2;
  int ampMax = (wh / 2) - 2;
  if (ampMax < 3) ampMax = 3;

  int cStart = (int)((uint64_t)m.start * (WAVE_COLS - 1) / m.len);
  int cEnd = (int)((uint64_t)(m.end - 1) * (WAVE_COLS - 1) / m.len);
  if (cEnd <= cStart) cEnd = cStart + 1;

  c.drawFastHLine(wx, mid, ww, onSpot ? in[X_INK] : in[X_K2]);

  // Pass 1: off-register shadow on active region
  uint16_t shadCol = onSpot ? in[X_INK] : in[X_SPOT];
  for (int i = 0; i < ww; i++) {
    int c0 = i * WAVE_COLS / ww;
    int c1 = (i + 1) * WAVE_COLS / ww;
    if (c1 <= c0) c1 = c0 + 1;
    if (c1 > WAVE_COLS) c1 = WAVE_COLS;
    int hi = 0, lo = 0;
    for (int k = c0; k < c1; k++) {
      if (waveHi[p][k] > hi) hi = waveHi[p][k];
      if (waveLo[p][k] > lo) lo = waveLo[p][k];
    }
    int sh = (hi * ampMax + 11) / 23;
    int sl = (lo * ampMax + 11) / 23;
    if (sh + sl < 2) { sh = 1; sl = 1; }
    bool active = (c1 - 1 >= cStart && c0 <= cEnd);
    if (active && wx + i + 1 < wx + ww) {
      c.drawFastVLine(wx + i + 1, mid - sh + 1, sh + sl + 1, shadCol);
    }
  }

  // Pass 2: cut-paper silhouette
  for (int i = 0; i < ww; i++) {
    int c0 = i * WAVE_COLS / ww;
    int c1 = (i + 1) * WAVE_COLS / ww;
    if (c1 <= c0) c1 = c0 + 1;
    if (c1 > WAVE_COLS) c1 = WAVE_COLS;
    int hi = 0, lo = 0;
    for (int k = c0; k < c1; k++) {
      if (waveHi[p][k] > hi) hi = waveHi[p][k];
      if (waveLo[p][k] > lo) lo = waveLo[p][k];
    }
    int sh = (hi * ampMax + 11) / 23;
    int sl = (lo * ampMax + 11) / 23;
    if (sh + sl < 2) { sh = 1; sl = 1; }
    bool active = (c1 - 1 >= cStart && c0 <= cEnd);
    uint16_t body = active ? in[X_WHITE] : (onSpot ? in[X_PAPER2] : in[X_K3]);
    c.drawFastVLine(wx + i, mid - sh, sh + sl + 1, body);
  }

  // Playhead inside tile if playing
  float ph = smpPlayhead((uint8_t)(p + 1));
  if (ph >= 0.0f) {
    int px = wx + (int)lroundf(ph * (float)(ww - 1));
    c.fillRect(px, wy, 2, wh, onSpot ? in[X_INK] : in[X_SPOT]);
  }
}

static void drawPadTile(GFXcanvas16 &c, Inks in, int p, bool selected) {
  int col = p % 3, row = p / 3;
  int x = 3 + col * 79;
  int y = 3 + row * 48;
  int w = 76, h = 44;
  bool filled = padFilled(p);
  bool playing = (padGlow[p] > 0) || (smpPlayhead((uint8_t)(p + 1)) >= 0.0f);

  if (selected) { x -= 2; y -= 2; w += 4; h += 4; }

  // Offset ink shadow for selected tile so it visibly pops bigger
  if (selected) tape(c, x + 2, y + 2, w, h, in[X_INK], p + 17);

  uint16_t bg;
  if (selected) bg = in[X_SPOT];
  else if (filled) bg = in[X_INK];
  else bg = in[X_WHITE];

  tape(c, x, y, w, h, bg, p + 3);
  if (!filled && !selected) c.drawRect(x + 1, y, w - 2, h, in[X_K4]);
  if (selected) c.drawRect(x + 1, y, w - 2, h, in[X_INK]);
  else if (playing && filled) c.drawRect(x + 1, y, w - 2, h, in[X_SPOT]);

  // Pad number in HEAD font
  char nb[2] = { (char)('1' + p), 0 };
  uint16_t numCol = selected ? in[X_INK] : filled ? in[X_PAPER] : in[X_K3];
  type(c, HEAD, x + 5, y + 19, nb, numCol);

  if (filled) {
    drawMiniWave(c, in, p, x + 19, y + 5, w - 23, h - 10, selected);
  } else {
    uint16_t ec = selected ? in[X_INK] : in[X_K3];
    type(c, TYPE, x + 24, y + h / 2 + 4, "empty", ec);
  }
}

static void drawPadsScreen(GFXcanvas16 &c, Inks in) {
  // Draw unselected tiles first, then selected tile on top so its larger frame never gets clipped
  for (int p = 0; p < PADS; p++) if (p != sel) drawPadTile(c, in, p, false);
  if (sel < PADS) drawPadTile(c, in, sel, true);

  // Storage low warning (< 1/4 room left): small "room for 0.8 s" beside jam, never a percentage
  uint32_t rem = remainingSamples();
  bool lowRoom = rem < (MAX_STORE_BYTES / 4u);

  int jx = 3, jy = 99, jw = lowRoom ? 122 : 234, jh = 17;
  bool jamSel = (sel == 6);
  if (jamSel) { jx -= 2; jy -= 1; jw += 4; jh += 2; }
  if (jamSel) tape(c, jx + 2, jy + 2, jw, jh, in[X_INK], 31);
  tape(c, jx, jy, jw, jh, in[jamSel ? X_SPOT : X_INK], 21);
  if (jamSel) c.drawRect(jx + 1, jy, jw - 2, jh, in[X_INK]);
  type(c, TYPE, jx + 8, jy + (jamSel ? 13 : 12), "jam", in[jamSel ? X_INK : X_PAPER]);

  if (lowRoom) {
    char rb[24];
    float sec = (float)rem / (float)SMP_RATE;
    snprintf(rb, sizeof rb, "room for %.1f s", sec);
    int rw = typeW(TYPE, rb);
    type(c, TYPE, W - 5 - rw, 111, rb, in[X_INK]);
  }

  // Bottom strip
  const char *msg = "";
  bool alert = false;
  if (stripAlertTicks > 0 && stripAlert[0]) {
    msg = stripAlert;
    alert = true;
  } else if (undoTicks > 0 && undoKind != UNDO_NONE && sel == undoPad) {
    msg = "B to undo";
  } else if (sel == 6) {
    msg = "A to play all six";
  } else if (padFilled(sel)) {
    msg = "A play     B change it";
  } else if (!canFitAny(sel)) {
    msg = "no room left. delete one";
    alert = true;
  } else {
    msg = "hold A to record";
  }

  float prog = (ab > 0 && !abBlock) ? (float)ab / (float)AB_LEAVE_TICKS : 0.0f;
  drawStrip(c, in, msg, alert, prog);
}

static void drawRecScreen(GFXcanvas16 &c, Inks in) {
  int jx = (step9(t) & 1) ? 1 : 0;
  // Big red-ink "rec" with off-register black shadow
  type(c, BIG, 14 + jx, 45, "rec", in[X_INK]);
  type(c, BIG, 12 + jx, 43, "rec", in[X_SPOT]);
  // Pulsing red dot
  if ((step9(t) & 2) == 0) c.fillCircle(94, 29, 7, in[X_SPOT]);
  c.drawCircle(94, 29, 7, in[X_INK]);

  // Pad number + elapsed time of 2.0 s
  char b[28];
  snprintf(b, sizeof b, "pad %d", recPad + 1);
  type(c, HEAD, 122, 31, b, in[X_INK]);
  float sec = (float)micRecCount() / (float)SMP_RATE;
  snprintf(b, sizeof b, "%.1f / 2.0 s", sec);
  type(c, TYPE, 122, 47, b, in[X_INK]);

  // Level bar
  const int BX = 12, BW = 216;
  const int LY = 60, LH = 18;
  c.fillRect(BX, LY, BW, LH, in[X_WHITE]);
  c.drawRect(BX, LY, BW, LH, in[X_INK]);
  int fillW = (int)(recLevelVis * (BW - 4));
  if (fillW > BW - 4) fillW = BW - 4;
  if (fillW > 0) c.fillRect(BX + 2, LY + 2, fillW, LH - 4, in[recLevelVis > 0.75f ? X_SPOT : X_INK]);
  int pkX = BX + 2 + (int)(recPeakVis * (BW - 6));
  if (pkX > BX + BW - 4) pkX = BX + BW - 4;
  c.fillRect(pkX, LY + 1, 2, LH - 2, in[X_SPOT]);

  // How much of the 2 s is used
  const int TY = 88, TH = 14;
  c.fillRect(BX, TY, BW, TH, in[X_PAPER2]);
  c.drawRect(BX, TY, BW, TH, in[X_INK]);
  int progW = (int)((uint64_t)micRecCount() * (BW - 2) / MAX_LEN);
  if (progW > BW - 2) progW = BW - 2;
  if (progW > 0) c.fillRect(BX + 1, TY + 1, progW, TH - 2, in[X_SPOT]);
  // 0.5 s / 1.0 s / 1.5 s tick marks
  for (int q = 1; q <= 3; q++) {
    int tx = BX + (BW * q) / 4;
    c.drawFastVLine(tx, TY + 1, TH - 2, in[X_INK]);
  }

  drawStrip(c, in, "let go to stop", false);
}

static void drawBigWaveform(GFXcanvas16 &c, Inks in) {
  const int WX = 6, WY = 21, WW = WAVE_COLS, WH = 52, MID = WY + WH / 2;
  shade(c, WX - 2, WY, WW + 4, WH, in[X_INK], .18f);
  c.drawFastHLine(WX - 2, WY, WW + 4, in[X_INK]);
  c.drawFastHLine(WX - 2, WY + WH - 1, WW + 4, in[X_INK]);
  c.drawFastHLine(WX, MID, WW, in[X_K4]);

  const PadMeta &m = meta[curPad];
  if (!padFilled(curPad)) return;

  int cStart = (int)((uint64_t)m.start * (WAVE_COLS - 1) / m.len);
  int cEnd = (int)((uint64_t)(m.end - 1) * (WAVE_COLS - 1) / m.len);
  if (cEnd <= cStart) cEnd = cStart + 1;
  if (cEnd >= WAVE_COLS) cEnd = WAVE_COLS - 1;

  // Pass 1: off-register spot shadow behind active region
  for (int i = cStart; i <= cEnd; i++) {
    int hi = waveHi[curPad][i], lo = waveLo[curPad][i];
    if (hi + lo < 2) { hi = 1; lo = 1; }
    int x = WX + i + 2;
    if (x < WX + WW + 2) c.drawFastVLine(x, MID - hi + 1, hi + lo + 1, in[X_SPOT]);
  }

  // Pass 2: cut-paper white body (dimmed outside start..end)
  for (int i = 0; i < WAVE_COLS; i++) {
    int hi = waveHi[curPad][i], lo = waveLo[curPad][i];
    if (hi + lo < 2) { hi = 1; lo = 1; }
    bool active = (i >= cStart && i <= cEnd);
    c.drawFastVLine(WX + i, MID - hi, hi + lo + 1, in[active ? X_WHITE : X_K4]);
  }

  // Pass 3: crisp black scissor-cut outline
  int prevTop = MID - (waveHi[curPad][0] ? waveHi[curPad][0] : 1);
  int prevBot = MID + (waveLo[curPad][0] ? waveLo[curPad][0] : 1);
  for (int i = 0; i < WAVE_COLS; i++) {
    int top = MID - (waveHi[curPad][i] ? waveHi[curPad][i] : 1);
    int bot = MID + (waveLo[curPad][i] ? waveLo[curPad][i] : 1);
    bool active = (i >= cStart && i <= cEnd);
    uint16_t ecol = in[active ? X_INK : X_K3];
    int y0 = top < prevTop ? top : prevTop, y1 = top > prevTop ? top : prevTop;
    c.drawFastVLine(WX + i, y0, y1 - y0 + 2, ecol);
    int b0 = bot < prevBot ? bot : prevBot, b1 = bot > prevBot ? bot : prevBot;
    c.drawFastVLine(WX + i, b0 - 1, b1 - b0 + 2, ecol);
    prevTop = top;
    prevBot = bot;
  }

  // Start & end marks (always drawn on Screen 2; highlighted when selected)
  int xs = WX + cStart;
  uint16_t sc = in[changeChoice == CH_START ? X_SPOT : X_INK];
  c.drawFastVLine(xs, WY + 1, WH - 2, sc);
  for (int k = 0; k < 6; k++) c.drawFastHLine(xs, WY + 1 + k, 6 - k, in[X_SPOT]);

  int xe = WX + cEnd;
  uint16_t ec = in[changeChoice == CH_END ? X_SPOT : X_INK];
  c.drawFastVLine(xe, WY + 1, WH - 2, ec);
  for (int k = 0; k < 6; k++) c.drawFastHLine(xe - (5 - k), WY + 1 + k, 6 - k, in[X_SPOT]);

  // Playhead while playing
  float ph = smpPlayhead((uint8_t)(curPad + 1));
  if (ph >= 0.0f) {
    int px = WX + (int)lroundf(ph * (float)(WAVE_COLS - 1));
    c.fillRect(px, WY + 1, 2, WH - 2, in[X_SPOT]);
    for (int k = 0; k < 5; k++) c.drawFastHLine(px - (4 - k), WY + 1 + k, (4 - k) * 2 + 2, in[X_INK]);
  }
}

static void formatChoiceLabel(int ch, bool selected, char *out, size_t n) {
  const PadMeta &m = meta[curPad];
  switch (ch) {
    case CH_PITCH:
      if (selected) {
        if (m.pitch == 0) snprintf(out, n, "pitch 0");
        else snprintf(out, n, "pitch %+d", (int)m.pitch);
      } else snprintf(out, n, "pitch");
      break;
    case CH_REV:
      if (selected) snprintf(out, n, "backwards %s", m.reverse ? "on" : "off");
      else snprintf(out, n, "backwards");
      break;
    case CH_ROBOT:
      if (selected) snprintf(out, n, "robot %s", m.robot ? "on" : "off");
      else snprintf(out, n, "robot");
      break;
    case CH_START:
      if (selected) snprintf(out, n, "start %.2f", (double)m.start / SMP_RATE);
      else snprintf(out, n, "start");
      break;
    case CH_END:
      if (selected) snprintf(out, n, "end %.2f", (double)m.end / SMP_RATE);
      else snprintf(out, n, "end");
      break;
    case CH_RECOVR:
      snprintf(out, n, "record over");
      break;
    case CH_DEL:
      snprintf(out, n, (selected && deleteArmed) ? "delete?" : "delete");
      break;
    default:
      out[0] = 0;
      break;
  }
}

static bool choiceIsActive(int ch) {
  const PadMeta &m = meta[curPad];
  switch (ch) {
    case CH_PITCH: return m.pitch != 0;
    case CH_REV:   return m.reverse != 0;
    case CH_ROBOT: return m.robot != 0;
    case CH_START: return m.start > 0;
    case CH_END:   return m.end < m.len;
    default:       return false;
  }
}

static void drawChoiceRow(GFXcanvas16 &c, Inks in, int firstCh, int count, int y) {
  char txt[4][24];
  int tw[4], bw[4];
  int pad = 8;
  int tot = 0;
  for (int i = 0; i < count; i++) {
    int ch = firstCh + i;
    formatChoiceLabel(ch, ch == changeChoice, txt[i], sizeof txt[i]);
    tw[i] = typeW(TYPE, txt[i]);
    bw[i] = tw[i] + pad;
    tot += bw[i];
  }
  int gap = 5;
  while (tot + gap * (count - 1) > W - 8 && gap > 3) gap--;
  if (tot + gap * (count - 1) > W - 4) {
    pad = 6;
    tot = 0;
    for (int i = 0; i < count; i++) { bw[i] = tw[i] + pad; tot += bw[i]; }
    gap = 5;
    while (tot + gap * (count - 1) > W - 6 && gap > 3) gap--;
  }
  int rowW = tot + gap * (count - 1);
  int x = (rowW <= W - 12) ? 6 : (W - rowW) / 2;
  if (x < 2) x = 2;
  for (int i = 0; i < count; i++) {
    int ch = firstCh + i;
    bool chosen = (ch == changeChoice);
    if (chosen) tape(c, x + 1, y + 1, bw[i], 15, in[X_INK], ch + 13);
    tape(c, x, y, bw[i], 15, in[chosen ? X_SPOT : X_WHITE], ch + 2);
    if (!chosen) c.drawRect(x + 1, y, bw[i] - 2, 15, in[X_K4]);
    else c.drawRect(x + 1, y, bw[i] - 2, 15, in[X_INK]);
    type(c, TYPE, x + pad / 2, y + 11, txt[i], in[X_INK], 0, x + bw[i]);
    if (!chosen && choiceIsActive(ch)) {
      c.fillRect(x + bw[i] - 4, y + 2, 3, 3, in[X_SPOT]);
    }
    x += bw[i] + gap;
  }
}

static void drawChangeScreen(GFXcanvas16 &c, Inks in) {
  char b[32];
  snprintf(b, sizeof b, "pad %d", curPad + 1);
  type(c, HEAD, 6, 17, b, in[X_INK]);

  if (padFilled(curPad)) {
    const PadMeta &m = meta[curPad];
    snprintf(b, sizeof b, "%.2f s", (double)(m.end - m.start) / SMP_RATE);
    type(c, TYPE, W - 6 - typeW(TYPE, b), 14, b, in[X_K2]);
  }

  drawBigWaveform(c, in);

  // Seven choices as small tape labels in two rows
  drawChoiceRow(c, in, CH_PITCH, 4, 78);   // pitch, backwards, robot, start
  drawChoiceRow(c, in, CH_END,   3, 98);   // end, record over, delete

  // Bottom strip
  const char *msg = "";
  bool alert = false;
  if (stripAlertTicks > 0 && stripAlert[0]) {
    msg = stripAlert;
    alert = true;
  } else if (deleteArmed) {
    msg = "A again to delete";
    alert = true;
  } else {
    switch (changeChoice) {
      case CH_PITCH:
      case CH_START:
      case CH_END:
        msg = "up/down change it   B done";
        break;
      case CH_REV:
      case CH_ROBOT:
        msg = "A switch   B done";
        break;
      case CH_RECOVR:
        msg = "hold A to record   B done";
        break;
      case CH_DEL:
        msg = "A delete   B done";
        break;
      default:
        msg = "B done";
        break;
    }
  }
  drawStrip(c, in, msg, alert);
}

static void drawJamScreen(GFXcanvas16 &c, Inks in) {
  for (int p = 0; p < PADS; p++) {
    int col = p % 3, row = p / 3;
    int x = 3 + col * 79;
    int y = 3 + row * 58;
    int w = 76, h = 54;
    bool filled = padFilled(p);
    bool flash = (padGlow[p] > 0);
    bool playing = flash || (smpPlayhead((uint8_t)(p + 1)) >= 0.0f);

    if (flash) tape(c, x + 2, y + 2, w, h, in[X_INK], p + 19);
    uint16_t bg = flash ? in[X_SPOT] : filled ? in[X_INK] : in[X_WHITE];
    tape(c, x, y, w, h, bg, p + 5);
    if (!filled && !flash) c.drawRect(x + 1, y, w - 2, h, in[X_K4]);
    if (flash) c.drawRect(x + 1, y, w - 2, h, in[X_INK]);

    // Pad number
    char nb[2] = { (char)('1' + p), 0 };
    uint16_t numCol = flash ? in[X_INK] : filled ? in[X_PAPER] : in[X_K3];
    type(c, HEAD, x + 6, y + 20, nb, numCol);

    // Button drawn on each tile via keyMark inside a crisp badge
    int bx = x + w - 20, by = y + 4;
    tape(c, bx, by, 16, 16, flash ? in[X_INK] : filled ? in[X_SPOT] : in[X_PAPER2], p + 9);
    keyMark(c, STRING_KEY[p], bx + 8, by + 8, flash ? in[X_PAPER] : in[X_INK]);

    if (filled) {
      drawMiniWave(c, in, p, x + 5, y + 25, w - 10, 24, flash || playing);
    } else {
      type(c, TYPE, x + 20, y + 41, "empty", in[X_K3]);
    }
  }

  float prog = (ab > 0) ? (float)ab / (float)AB_LEAVE_TICKS : 0.0f;
  drawStrip(c, in, "hold A+B to stop", false, prog);
}

static void draw(GFXcanvas16 &c) {
  Inks in = INKS_EMBER;
  print(c, A_SHEET, 0, 0, in);

  if (recording) {
    drawRecScreen(c, in);
  } else if (screen == SCR_PADS) {
    drawPadsScreen(c, in);
  } else if (screen == SCR_CHANGE) {
    drawChangeScreen(c, in);
  } else {
    drawJamScreen(c, in);
  }
}

static bool over() { return false; }
static int score() { return 0; }

static Input bot() {
  Input i = {};
  int k = (int)(t * 50);
  // Demo bot: hold A to record pad 1, tap A to play, B to change it, pitch +1, close, move to jam
  if (k >= 10 && k < 35) { i.held[K_A] = true; if (k == 10) i.hit[K_A] = true; }
  else if (k == 60) { i.hit[K_A] = true; i.held[K_A] = true; }
  else if (k >= 90 && k < 94) { i.held[K_B] = true; if (k == 90) i.hit[K_B] = true; }
  else if (k == 110) { i.hit[K_UP] = true; i.held[K_UP] = true; }
  else if (k == 130) { i.hit[K_B] = true; i.held[K_B] = true; }
  else if (k == 150) { i.hit[K_DOWN] = true; i.held[K_DOWN] = true; }
  else if (k == 165) { i.hit[K_DOWN] = true; i.held[K_DOWN] = true; }
  return i;
}

static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_SAMPLER, x, 0, INKS_EMBER); }

}  // namespace sampler

static const Game APP_SAMPLER = {
  "sampler", "record anything. make a beat", nullptr,
  sampler::begin, sampler::tick, sampler::draw,
  sampler::over, sampler::score, sampler::bot,
  sampler::poster, true, 0
};
