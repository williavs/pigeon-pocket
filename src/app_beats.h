// beats v2: 20 rows (10 kit sounds + bass + keys + kept guitar chords + pigeon coo + 6 sampler pads), 16 steps, 8 pages,
// song chain, 3 kits, 12 idiomatic beats, per-row mute, 1-level undo, finger drums with live recording, validated NVS persistence.
#pragma once
#include "app_chords.h"
#include "app_sampler.h"

namespace beats {

enum {
  ROWS_V1 = 14,
  ROWS_ = 20,
  STEPS_ = 16,
  PAGES_ = 8,
  VIS_ROWS = 6,
  MAX_CHAIN = 16,
  NUM_BEATS = 12,
  SHEET_ITEMS = 10,
  SHEET_VIS = 6,
  HOLD_B_TICKS = 18,    // 0.36 s at 50 Hz -> opens sheet
  HOLD_A_CLR = 22,      // 0.44 s -> clears song chain
  AB_LEAVE_TICKS = 25,  // 0.50 s -> leave finger drums or app
};

enum {
  ROW_KICK = 0, ROW_SNARE = 1, ROW_CLAP = 2, ROW_RIM = 3,
  ROW_HAT = 4, ROW_OHAT = 5, ROW_LTOM = 6, ROW_HTOM = 7,
  ROW_SHAKE = 8, ROW_BELL = 9,
  ROW_BASS = 10, ROW_KEYS = 11, ROW_CHORD = 12, ROW_COO = 13,
  ROW_PAD0 = 14, ROW_PAD1 = 15, ROW_PAD2 = 16, ROW_PAD3 = 17, ROW_PAD4 = 18, ROW_PAD5 = 19,
};

enum { ST_OFF = 0, ST_ON = 1, ST_LOUD = 2, ST_ROLL = 3 };

struct PageV1 {
  uint32_t step[ROWS_V1];
  uint8_t note[2][8];
};

struct BlobV1 {
  uint32_t magic;
  uint16_t ver;
  uint16_t mute;          // 14-bit mute mask
  uint8_t bpm;
  uint8_t swing;
  uint8_t kit;
  uint8_t pgCur;
  uint8_t songOn;
  uint8_t chainLen;
  uint8_t beatIdx;
  uint8_t pad;
  uint8_t chain[MAX_CHAIN];
  PageV1 pg[PAGES_];
  uint32_t crc;
};

struct Page {
  uint32_t step[ROWS_];   // 2 bits per step (step i at bits 2*i..2*i+1)
  uint8_t note[2][8];     // [0]=bass, [1]=keys; nibble-packed scale degree 0..7
};

struct Blob {
  uint32_t magic;
  uint16_t ver;
  uint16_t pad2;
  uint32_t mute;          // 20-bit mute mask
  uint8_t bpm;            // 50..200
  uint8_t swing;          // 0..3
  uint8_t kit;            // 0..2
  uint8_t pgCur;          // 0..7
  uint8_t songOn;         // 0..1
  uint8_t chainLen;       // 0..16
  uint8_t beatIdx;        // 0..11
  uint8_t pad;
  uint8_t chain[MAX_CHAIN];
  Page pg[PAGES_];
  uint32_t crc;
};

static_assert(sizeof(Blob) <= 1900, "beats2 NVS blob exceeds 1900 bytes");

static constexpr uint32_t BLOB_MAGIC = 0x42543256u; // "BT2V"
static constexpr uint16_t BLOB_VER_V1 = 1;
static constexpr uint16_t BLOB_VER = 2;

static const char *const ROW_NAME[ROWS_] = {
  "kick", "snare", "clap", "rim", "hat", "open", "ltom", "htom", "shake", "bell", "bass", "keys", "chord", "coo",
  "pad 1", "pad 2", "pad 3", "pad 4", "pad 5", "pad 6"
};
static const char *const KIT_NAME[KIT_COUNT] = { "garage", "808", "street" };
static const char *const SHEET_LABEL[SHEET_ITEMS] = {
  "beat", "page", "song", "speed", "swing", "kit", "row", "finger drums", "undo", "leave"
};

// Finger-drumming mapping: LEFT DOWN UP RIGHT B A -> kick snare hat clap bass keys
static const uint8_t PAD_ROW[K_COUNT] = { ROW_KICK, ROW_CLAP, ROW_HAT, ROW_SNARE, ROW_KEYS, ROW_BASS };

// ---- 12 idiomatic ready-made beats ----
struct PresetRow { uint8_t pg, row; const char *pat; const char *notes; };
struct Preset { const char *name; uint8_t bpm, swing, kit, pages; const PresetRow *rows; uint8_t nrows; };

static const PresetRow P_BOOMBAP[] = {
  { 0, ROW_KICK,  "X......x..X.....", nullptr },
  { 0, ROW_SNARE, "....X.......X...", nullptr },
  { 0, ROW_RIM,   ".........x......", nullptr },
  { 0, ROW_HAT,   "X.x.x.x.X.x.x.x.", nullptr },
  { 0, ROW_OHAT,  "..............x.", nullptr },
  { 0, ROW_BASS,  "X......x..x...x.", "0......0..3...4." },
  { 0, ROW_KEYS,  "x.....x...x.....", "2.....4...5....." },
  { 0, ROW_CHORD, "x...............", nullptr },
  { 1, ROW_KICK,  "X......x.xX...x.", nullptr },
  { 1, ROW_SNARE, "....X..x....X..r", nullptr },
  { 1, ROW_HAT,   "X.x.x.x.X.x.x...", nullptr },
  { 1, ROW_OHAT,  "..............X.", nullptr },
  { 1, ROW_SHAKE, "..x...x...x...x.", nullptr },
  { 1, ROW_BASS,  "X......x..x...x.", "0......2..3...1." },
  { 1, ROW_KEYS,  "x.....x...x...x.", "2.....4...3...5." },
  { 1, ROW_CHORD, "x...............", nullptr },
};

static const PresetRow P_TRAP[] = {
  { 0, ROW_KICK,  "X.........X.....", nullptr },
  { 0, ROW_SNARE, "........X.......", nullptr },
  { 0, ROW_CLAP,  "........X.......", nullptr },
  { 0, ROW_HAT,   "x.x.xrxx..x.xrxr", nullptr },
  { 0, ROW_OHAT,  "....x.......x...", nullptr },
  { 0, ROW_BASS,  "X.........X...x.", "0.........0...4." },
  { 0, ROW_KEYS,  "x.....x.....x...", "5.....4.....3..." },
  { 1, ROW_KICK,  "X.....x...X...x.", nullptr },
  { 1, ROW_SNARE, "........X.....x.", nullptr },
  { 1, ROW_CLAP,  "........X.......", nullptr },
  { 1, ROW_HAT,   "xrx.x.x.x.xrx.xr", nullptr },
  { 1, ROW_OHAT,  "....x...........", nullptr },
  { 1, ROW_RIM,   "...x.......x....", nullptr },
  { 1, ROW_BASS,  "X.....x...X...x.", "0.....3...0...1." },
  { 1, ROW_KEYS,  "x.....x...x.....", "5.....4...2....." },
};

static const PresetRow P_DRILL[] = {
  { 0, ROW_KICK,  "X.........X.....", nullptr },
  { 0, ROW_SNARE, "........X.......", nullptr },
  { 0, ROW_RIM,   "...x..x....x..x.", nullptr },
  { 0, ROW_HAT,   "X..x..x.X..x.rx.", nullptr },
  { 0, ROW_OHAT,  "....x...........", nullptr },
  { 0, ROW_BASS,  "X.........X..x..", "0.........0..5.." },
  { 0, ROW_KEYS,  "x..x..x.........", "4..3..0........." },
  { 1, ROW_KICK,  "X......x....X...", nullptr },
  { 1, ROW_SNARE, "..........X...x.", nullptr },
  { 1, ROW_CLAP,  "..........X.....", nullptr },
  { 1, ROW_HAT,   "X..x..x.x..x.rxr", nullptr },
  { 1, ROW_RIM,   "...x..x.........", nullptr },
  { 1, ROW_BASS,  "X......x....X.x.", "0......4....3.5." },
  { 1, ROW_KEYS,  "x..x..x.....x...", "4..3..1.....0..." },
};

static const PresetRow P_DETROIT[] = {
  { 0, ROW_KICK,  "X...X...X...X...", nullptr },
  { 0, ROW_CLAP,  "....X.......X...", nullptr },
  { 0, ROW_HAT,   "xx.xxx.xxx.xxx.x", nullptr },
  { 0, ROW_OHAT,  "..X...X...X...X.", nullptr },
  { 0, ROW_RIM,   "...x..x...x..x..", nullptr },
  { 0, ROW_BELL,  "x.....x...x.....", nullptr },
  { 0, ROW_BASS,  "X.xx..x.X.xx..x.", "0.05..3.0.04..2." },
  { 0, ROW_KEYS,  "...x..x....x..x.", "...2..4....5..3." },
  { 1, ROW_KICK,  "X...X...X...X..x", nullptr },
  { 1, ROW_SNARE, "....x.......x..r", nullptr },
  { 1, ROW_CLAP,  "....X.......X...", nullptr },
  { 1, ROW_HAT,   "xx.xxx.xxx.xxx.x", nullptr },
  { 1, ROW_OHAT,  "..X...X...X...X.", nullptr },
  { 1, ROW_BELL,  "x..x..x...x..x..", nullptr },
  { 1, ROW_LTOM,  ".............x..", nullptr },
  { 1, ROW_BASS,  "X.xx..x.X.xx.xx.", "0.05..3.0.45.32." },
  { 1, ROW_KEYS,  "...x..x....x..x.", "...4..5....2..0." },
};

static const PresetRow P_GHETTOTECH[] = {
  { 0, ROW_KICK,  "X..x..X...x.X...", nullptr },
  { 0, ROW_SNARE, "....X.......X...", nullptr },
  { 0, ROW_CLAP,  "....X.......X...", nullptr },
  { 0, ROW_HAT,   "x.x.xrx.x.x.xrx.", nullptr },
  { 0, ROW_OHAT,  "..x.......x.....", nullptr },
  { 0, ROW_BELL,  "X.x..x.xX.x..xx.", nullptr },
  { 0, ROW_BASS,  "X..x..X...x.X...", "0..5..0...3.4..." },
  { 0, ROW_KEYS,  "x.....x.....x...", "5.....3.....4..." },
  { 1, ROW_KICK,  "X.x...X.X..x..X.", nullptr },
  { 1, ROW_SNARE, "....X.......X..r", nullptr },
  { 1, ROW_CLAP,  "....X.......X.x.", nullptr },
  { 1, ROW_HAT,   "xrx.x.x.xrx.x.xr", nullptr },
  { 1, ROW_BELL,  "X.x..x.xX.x.xxX.", nullptr },
  { 1, ROW_BASS,  "X.x...X.X..x..X.", "0.5...3.0..4..5." },
  { 1, ROW_KEYS,  "x...x...x...x...", "5...4...3...5..." },
};

static const PresetRow P_HOUSE[] = {
  { 0, ROW_KICK,  "X...X...X...X...", nullptr },
  { 0, ROW_CLAP,  "....X.......X...", nullptr },
  { 0, ROW_HAT,   "x..xx..xx..xx..x", nullptr },
  { 0, ROW_OHAT,  "..X...X...X...X.", nullptr },
  { 0, ROW_SHAKE, "x.xxx.xxx.xxx.xx", nullptr },
  { 0, ROW_RIM,   ".......x.......x", nullptr },
  { 0, ROW_BASS,  "X..x..x...x...x.", "0..0..3...4...2." },
  { 0, ROW_KEYS,  "x..x..x....x..x.", "0..2..4....5..3." },
  { 0, ROW_CHORD, "x.........x.....", nullptr },
  { 1, ROW_KICK,  "X...X...X...X...", nullptr },
  { 1, ROW_CLAP,  "....X.......X...", nullptr },
  { 1, ROW_SNARE, "...............x", nullptr },
  { 1, ROW_HAT,   "x..xx..xx..xx..x", nullptr },
  { 1, ROW_OHAT,  "..X...X...X...X.", nullptr },
  { 1, ROW_SHAKE, "x.xxx.xxx.xxx.xx", nullptr },
  { 1, ROW_LTOM,  "..........x...x.", nullptr },
  { 1, ROW_BASS,  "X..x..x...x..xx.", "0..2..3...5..43." },
  { 1, ROW_KEYS,  "x..x..x....x..x.", "2..4..5....3..2." },
  { 1, ROW_CHORD, "x.........x.....", nullptr },
};

static const PresetRow P_JERSEY[] = {
  { 0, ROW_KICK,  "X...X...X..x..x.", nullptr },
  { 0, ROW_CLAP,  "....X.......X...", nullptr },
  { 0, ROW_HAT,   "x.x.x.x.x.x.x.x.", nullptr },
  { 0, ROW_OHAT,  "..x.......x.....", nullptr },
  { 0, ROW_BELL,  "...........x..x.", nullptr },
  { 0, ROW_BASS,  "X...X...X..x..x.", "0...0...3..4..5." },
  { 0, ROW_KEYS,  "x..x..x.x..x..x.", "5..3..4.5..3..2." },
  { 1, ROW_KICK,  "X...X...X..x..x.", nullptr },
  { 1, ROW_CLAP,  "....X.......X..r", nullptr },
  { 1, ROW_RIM,   "...x..x....x..x.", nullptr },
  { 1, ROW_HAT,   "x.x.xrx.x.x.x.xr", nullptr },
  { 1, ROW_OHAT,  "..x.......x.....", nullptr },
  { 1, ROW_BASS,  "X...X...X..x..x.", "0...3...4..5..3." },
  { 1, ROW_KEYS,  "x..x..x.x..x..x.", "5..4..3.2..4..5." },
};

static const PresetRow P_DEMBOW[] = {
  { 0, ROW_KICK,  "X...X...X...X...", nullptr },
  { 0, ROW_SNARE, "...X..x....X..x.", nullptr },
  { 0, ROW_RIM,   "...x..x....x..x.", nullptr },
  { 0, ROW_LTOM,  "......x.......x.", nullptr },
  { 0, ROW_SHAKE, "x.xxx.xxx.xxx.xx", nullptr },
  { 0, ROW_BASS,  "X..x..x.X..x..x.", "0..3..4.0..2..3." },
  { 0, ROW_KEYS,  "..x...x...x...x.", "..4...5...3...4." },
  { 1, ROW_KICK,  "X...X...X...X...", nullptr },
  { 1, ROW_SNARE, "...X..x....X..xr", nullptr },
  { 1, ROW_CLAP,  "....x.......x...", nullptr },
  { 1, ROW_RIM,   "...x..x....x..x.", nullptr },
  { 1, ROW_HTOM,  ".............x..", nullptr },
  { 1, ROW_SHAKE, "x.xxx.xxx.xxx.xx", nullptr },
  { 1, ROW_BASS,  "X..x..x.X..x..x.", "0..4..3.0..3..1." },
  { 1, ROW_KEYS,  "..x...x...x...x.", "..5...4...2...3." },
};

static const PresetRow P_DNB[] = {
  { 0, ROW_KICK,  "X.........X.....", nullptr },
  { 0, ROW_SNARE, "....X..x.x..X...", nullptr },
  { 0, ROW_HAT,   "X.x.x.x.X.x.x.x.", nullptr },
  { 0, ROW_OHAT,  "......x.......x.", nullptr },
  { 0, ROW_SHAKE, "x.xxx.xxx.xxx.xx", nullptr },
  { 0, ROW_BASS,  "X.....x...X...x.", "0.....4...3...1." },
  { 0, ROW_KEYS,  "x.........x.....", "4.........2....." },
  { 1, ROW_KICK,  "X.....x...X.....", nullptr },
  { 1, ROW_SNARE, "....X..x.x..X..r", nullptr },
  { 1, ROW_HAT,   "X.x.x.x.X.x.xrx.", nullptr },
  { 1, ROW_OHAT,  "......x.........", nullptr },
  { 1, ROW_LTOM,  ".............x..", nullptr },
  { 1, ROW_BASS,  "X.....x...X...x.", "0.....3...4...2." },
  { 1, ROW_KEYS,  "x.........x.....", "5.........3....." },
};

static const PresetRow P_INDIE[] = {
  { 0, ROW_KICK,  "X.....x.X.x.....", nullptr },
  { 0, ROW_SNARE, "....X.......X...", nullptr },
  { 0, ROW_HAT,   "X.x.x.x.X.x.x.x.", nullptr },
  { 0, ROW_OHAT,  "..............x.", nullptr },
  { 0, ROW_BASS,  "X.x.x.x.X.x.x.x.", "0.0.2.3.4.4.3.2." },
  { 0, ROW_KEYS,  "x...x...x...x...", "4...5...4...2..." },
  { 0, ROW_CHORD, "X.....x...x.....", nullptr },
  { 1, ROW_KICK,  "X.....x.X.x...x.", nullptr },
  { 1, ROW_SNARE, "....X.......X...", nullptr },
  { 1, ROW_HAT,   "X.x.x.x.X.x.x...", nullptr },
  { 1, ROW_HTOM,  ".............x..", nullptr },
  { 1, ROW_LTOM,  "..............xx", nullptr },
  { 1, ROW_BASS,  "X.x.x.x.X.x.x.x.", "0.0.3.4.5.4.3.1." },
  { 1, ROW_KEYS,  "x...x...x...x...", "5...4...3...2..." },
  { 1, ROW_CHORD, "X.....x...x.....", nullptr },
};

static const PresetRow P_LOFI[] = {
  { 0, ROW_KICK,  "X......x..X.....", nullptr },
  { 0, ROW_SNARE, "....X.......X...", nullptr },
  { 0, ROW_RIM,   ".........x......", nullptr },
  { 0, ROW_HAT,   "x.x.x.x.x.x.x.x.", nullptr },
  { 0, ROW_SHAKE, "..x...x...x...x.", nullptr },
  { 0, ROW_BASS,  "X.........x...x.", "0.........3...4." },
  { 0, ROW_KEYS,  "x...x..x..x...x.", "0...2..4..5...3." },
  { 0, ROW_CHORD, "x...............", nullptr },
  { 1, ROW_KICK,  "X......x..X...x.", nullptr },
  { 1, ROW_SNARE, "....X..x....X...", nullptr },
  { 1, ROW_RIM,   ".........x......", nullptr },
  { 1, ROW_HAT,   "x.x.x.x.x.x.x...", nullptr },
  { 1, ROW_OHAT,  "..............x.", nullptr },
  { 1, ROW_BASS,  "X.........x...x.", "0.........4...2." },
  { 1, ROW_KEYS,  "x...x..x..x.....", "2...4..5..3....." },
  { 1, ROW_CHORD, "x...............", nullptr },
  { 1, ROW_COO,   "..............x.", nullptr },
};

static const PresetRow P_PUNK[] = {
  { 0, ROW_KICK,  "X..x..X.X..x..X.", nullptr },
  { 0, ROW_SNARE, "....X.......X...", nullptr },
  { 0, ROW_HAT,   "x.x.x.x.x.x.x.x.", nullptr },
  { 0, ROW_OHAT,  "X...X...X...X...", nullptr },
  { 0, ROW_BASS,  "X.x.x.x.X.x.x.x.", "0.0.0.0.3.3.4.4." },
  { 0, ROW_KEYS,  "X.......X.......", "0.......4......." },
  { 0, ROW_CHORD, "X...X...X...X...", nullptr },
  { 1, ROW_KICK,  "X..x..X.X..x....", nullptr },
  { 1, ROW_SNARE, "....X.......X...", nullptr },
  { 1, ROW_HAT,   "x.x.x.x.x.x.....", nullptr },
  { 1, ROW_OHAT,  "X...X...X.......", nullptr },
  { 1, ROW_HTOM,  "............xx..", nullptr },
  { 1, ROW_LTOM,  "..............xx", nullptr },
  { 1, ROW_BASS,  "X.x.x.x.X.x.x.x.", "0.0.0.0.4.4.3.2." },
  { 1, ROW_KEYS,  "X.......X.......", "3.......2......." },
  { 1, ROW_CHORD, "X...X...X...X...", nullptr },
};

#define MK_PRESET(nm, bp, sw, kt, pg, arr) { nm, bp, sw, kt, pg, arr, (uint8_t)(sizeof(arr) / sizeof(arr[0])) }
static const Preset PRESET[NUM_BEATS] = {
  MK_PRESET("boom bap",      90, 2, KIT_GARAGE, 2, P_BOOMBAP),
  MK_PRESET("trap",         140, 0, KIT_808,    2, P_TRAP),
  MK_PRESET("drill",        142, 0, KIT_808,    2, P_DRILL),
  MK_PRESET("detroit",      130, 0, KIT_808,    2, P_DETROIT),
  MK_PRESET("ghettotech",   156, 0, KIT_808,    2, P_GHETTOTECH),
  MK_PRESET("house",        124, 2, KIT_808,    2, P_HOUSE),
  MK_PRESET("jersey club",  140, 0, KIT_808,    2, P_JERSEY),
  MK_PRESET("dembow",        98, 0, KIT_STREET, 2, P_DEMBOW),
  MK_PRESET("drum and bass",170, 0, KIT_GARAGE, 2, P_DNB),
  MK_PRESET("indie",        118, 1, KIT_GARAGE, 2, P_INDIE),
  MK_PRESET("lo-fi",         76, 3, KIT_STREET, 2, P_LOFI),
  MK_PRESET("punk",         178, 0, KIT_GARAGE, 2, P_PUNK),
};
#undef MK_PRESET

// ---- runtime state (all static, zero heap allocation) ----
static Blob s, undoSnap;
static bool loaded, hasUndo, dirty, on, sheetOpen, liveMode;
static int cx, cy, scrollTarget, sheetRow, sheetScroll;
static float scrollY, t;
static int holdB, holdA, ab, rep, stepNo, bar, chainPos;
static uint32_t nextFrame, nextRem;
static bool bOpened, bWaitRel, aDown, aEditedNote, aSnapped, abWaitRel, liveSnapped;
static int8_t skipRecStep[ROWS_];
static uint8_t padGlow[K_COUNT];
static char toast[24];
static int toastT;

#ifdef SIM_BUILD
static void (*simOnHit)(uint32_t at, int row, int st) = nullptr;
#endif

// ---- step & note helpers ----
static inline int getStep(const Page &p, int r, int i) { return (int)((p.step[r] >> (i * 2)) & 3u); }
static inline void setStep(Page &p, int r, int i, int v) {
  uint32_t mask = 3u << (i * 2);
  p.step[r] = (p.step[r] & ~mask) | ((uint32_t)(v & 3) << (i * 2));
}
static inline int getNote(const Page &p, int r, int i) {
  int k = r == ROW_KEYS ? 1 : 0;
  return (p.note[k][i >> 1] >> ((i & 1) * 4)) & 7;
}
static inline void setNote(Page &p, int r, int i, int deg) {
  int k = r == ROW_KEYS ? 1 : 0;
  uint8_t &b = p.note[k][i >> 1];
  if (i & 1) b = (uint8_t)((b & 0x0Fu) | ((deg & 7) << 4));
  else b = (uint8_t)((b & 0xF0u) | (deg & 7));
}
static bool pageEmpty(int pgIdx) {
  const Page &p = s.pg[pgIdx];
  for (int r = 0; r < ROWS_; r++) if (p.step[r]) return false;
  return true;
}

static void showToast(const char *msg) { strlcpy_(toast, msg, sizeof toast); toastT = 55; }
static void snapshot() { undoSnap = s; hasUndo = true; }

static void applyPreset(int idx) {
  if (idx < 0 || idx >= NUM_BEATS) idx = 0;
  const Preset &pr = PRESET[idx];
  memset(&s, 0, sizeof s);
  s.magic = BLOB_MAGIC;
  s.ver = BLOB_VER;
  s.bpm = pr.bpm;
  s.swing = pr.swing;
  s.kit = pr.kit;
  s.pgCur = 0;
  s.beatIdx = (uint8_t)idx;
  s.chainLen = pr.pages;
  for (int i = 0; i < pr.pages && i < MAX_CHAIN; i++) s.chain[i] = (uint8_t)i;
  s.songOn = pr.pages > 1 ? 1 : 0;
  for (int i = 0; i < pr.nrows; i++) {
    const PresetRow &prw = pr.rows[i];
    if (prw.pg >= PAGES_ || prw.row >= ROWS_) continue;
    Page &p = s.pg[prw.pg];
    for (int k = 0; k < STEPS_ && prw.pat[k]; k++) {
      char ch = prw.pat[k];
      int st = ch == 'X' ? ST_LOUD : ch == 'x' ? ST_ON : ch == 'r' ? ST_ROLL : ST_OFF;
      setStep(p, prw.row, k, st);
      if (prw.notes && prw.notes[k] >= '0' && prw.notes[k] <= '7') setNote(p, prw.row, k, prw.notes[k] - '0');
    }
  }
  chainPos = 0;
}

// ---- validated NVS persistence ("beats2"), with v1 -> v2 migration ----
static bool validBlobV1(const BlobV1 &q) {
  if (q.magic != BLOB_MAGIC || q.ver != BLOB_VER_V1) return false;
  if (scores_detail::fnv1a(&q, offsetof(BlobV1, crc)) != q.crc) return false;
  if (q.bpm < 50 || q.bpm > 200) return false;
  if (q.swing > 3 || q.kit >= KIT_COUNT || q.pgCur >= PAGES_) return false;
  if (q.songOn > 1 || q.chainLen > MAX_CHAIN || q.beatIdx >= NUM_BEATS) return false;
  if ((q.mute & ~((1u << ROWS_V1) - 1u)) != 0) return false;
  for (int i = 0; i < MAX_CHAIN; i++) if (q.chain[i] >= PAGES_) return false;
  for (int p = 0; p < PAGES_; p++) {
    for (int k = 0; k < 2; k++) {
      for (int j = 0; j < 8; j++) if (q.pg[p].note[k][j] & 0x88u) return false;
    }
  }
  return true;
}

static bool validBlob(const Blob &q) {
  if (q.magic != BLOB_MAGIC || q.ver != BLOB_VER) return false;
  if (scores_detail::fnv1a(&q, offsetof(Blob, crc)) != q.crc) return false;
  if (q.bpm < 50 || q.bpm > 200) return false;
  if (q.swing > 3 || q.kit >= KIT_COUNT || q.pgCur >= PAGES_) return false;
  if (q.songOn > 1 || q.chainLen > MAX_CHAIN || q.beatIdx >= NUM_BEATS) return false;
  if ((q.mute & ~((1u << ROWS_) - 1u)) != 0) return false;
  for (int i = 0; i < MAX_CHAIN; i++) if (q.chain[i] >= PAGES_) return false;
  for (int p = 0; p < PAGES_; p++) {
    for (int k = 0; k < 2; k++) {
      for (int j = 0; j < 8; j++) if (q.pg[p].note[k][j] & 0x88u) return false;
    }
  }
  return true;
}

static bool decodeBlob(const void *raw, size_t n, Blob &out, bool &migrated) {
  migrated = false;
  if (!raw) return false;
  if (n == sizeof(Blob)) {
    Blob q;
    memcpy(&q, raw, sizeof(Blob));
    if (validBlob(q)) { out = q; return true; }
    return false;
  }
  if (n == sizeof(BlobV1)) {
    BlobV1 q1;
    memcpy(&q1, raw, sizeof(BlobV1));
    if (!validBlobV1(q1)) return false;
    memset(&out, 0, sizeof(Blob));
    out.magic = BLOB_MAGIC;
    out.ver = BLOB_VER;
    out.mute = q1.mute;
    out.bpm = q1.bpm;
    out.swing = q1.swing;
    out.kit = q1.kit;
    out.pgCur = q1.pgCur;
    out.songOn = q1.songOn;
    out.chainLen = q1.chainLen;
    out.beatIdx = q1.beatIdx;
    memcpy(out.chain, q1.chain, MAX_CHAIN);
    for (int p = 0; p < PAGES_; p++) {
      for (int r = 0; r < ROWS_V1; r++) out.pg[p].step[r] = q1.pg[p].step[r];
      memcpy(out.pg[p].note, q1.pg[p].note, sizeof(out.pg[p].note));
    }
    out.crc = scores_detail::fnv1a(&out, offsetof(Blob, crc));
    migrated = true;
    return true;
  }
  return false;
}

static void load() {
  if (loaded) return;
  loaded = true;
  applyPreset(0);
  dirty = false;
#ifndef SIM_BUILD
  scoresInit();
  size_t blen = scores_detail::prefs.getBytesLength("beats2");
  if (blen == sizeof(Blob)) {
    Blob q;
    scores_detail::prefs.getBytes("beats2", &q, sizeof(Blob));
    bool mig = false;
    if (decodeBlob(&q, sizeof(Blob), s, mig)) dirty = mig;
  } else if (blen == sizeof(BlobV1)) {
    BlobV1 q1;
    scores_detail::prefs.getBytes("beats2", &q1, sizeof(BlobV1));
    bool mig = false;
    if (decodeBlob(&q1, sizeof(BlobV1), s, mig)) dirty = mig;
  }
#endif
}

static void save() {
  if (!dirty) return;
  s.magic = BLOB_MAGIC;
  s.ver = BLOB_VER;
  s.crc = scores_detail::fnv1a(&s, offsetof(Blob, crc));
#ifndef SIM_BUILD
  scores_detail::prefs.putBytes("beats2", &s, sizeof(Blob));
#endif
  dirty = false;
}

// ---- musical scale & sound triggering ----
static lib::Pick barChord(int bIdx) {
  lib::load();
  int n = lib::kept.count;
  return n ? lib::kept.p[bIdx % n] : lib::cur;
}

static int scaleMidi(int row, int deg, const lib::Pick &ch) {
  static const uint8_t MIN_P[8] = { 0, 3, 5, 7, 10, 12, 15, 17 };
  static const uint8_t MAJ_P[8] = { 0, 2, 4, 7,  9, 12, 14, 16 };
  bool minor = (ch.kind == 1 || ch.kind == 3 || ch.kind == 11 || ch.kind == 12);
  int iv = (minor ? MIN_P : MAJ_P)[deg & 7];
  if (row == ROW_BASS) return 36 + (int)ch.root + iv;                                // C2 = 36
  int base = ch.root >= 7 ? (int)ch.root - 12 : (int)ch.root;
  return 60 + base + iv;                                                             // C4 = 60
}

static void noteLabel(int row, int deg, const lib::Pick &ch, char *out, size_t n) {
  int m = scaleMidi(row, deg, ch);
  if (m < 12) m = 12; else if (m > 119) m = 119;
  snprintf(out, n, "%s%d", ROOT[m % 12], m / 12 - 1);
}

static float rowGain(int r, int st) {
  static const float BASE[ROWS_] = {
    .95f, .86f, .78f, .62f, .52f, .56f, .80f, .76f, .46f, .60f, .84f, .62f, .58f, .70f,
    .84f, .84f, .84f, .84f, .84f, .84f
  };
  float g = BASE[r];
  if (st == ST_LOUD) g *= 1.24f;
  else if (st == ST_ROLL) g *= .88f;
  return g;
}

static void fireOnce(int r, uint32_t at, int st, int deg, bool upStrum) {
#ifdef SIM_BUILD
  if (simOnHit) simOnHit(at, r, st);
#endif
  float g = rowGain(r, st);
  if (r < KIT_SOUNDS) {
    smp((int)s.kit * KIT_SOUNDS + r, g, 0.0f, at);
    if (r == ROW_KICK) syn::pushAt(at, syn::E_BUZZ, 0, 48, st == ST_LOUD ? 1.0f : .7f);
    else if (r == ROW_SNARE) syn::pushAt(at, syn::E_BUZZ, 0, 18, .3f);
  } else if (r == ROW_BASS) {
    lib::Pick ch = barChord(bar);
    float semi = (float)(scaleMidi(ROW_BASS, deg, ch) - 36);
    smp(SMP_BASS, g, semi, at);
  } else if (r == ROW_KEYS) {
    lib::Pick ch = barChord(bar);
    float semi = (float)(scaleMidi(ROW_KEYS, deg, ch) - 60);
    smp(SMP_KEYS, g, semi, at);
  } else if (r == ROW_CHORD) {
    lib::Pick ch = barChord(bar);
    uint8_t m[6]; lib::midi(ch, m);
    strum(syn::E_PLUCK, m, upStrum, g, at);
  } else if (r == ROW_COO) {
    smp(SMP_COO, g, 0.0f, at);
  } else if (r >= ROW_PAD0 && r < ROW_PAD0 + sampler::PADS) {
    sampler::playPad(r - ROW_PAD0, g, at);
  }
}

static void fireStep(int r, uint32_t at, int st, int deg, uint32_t stepDur) {
  fireOnce(r, at, st, deg, false);
  if (st == ST_ROLL) {
    uint32_t half = stepDur >> 1;
    fireOnce(r, at + half, ST_LOUD, deg, true);
  }
}

static void previewRow(int r) {
  int deg = (r == ROW_BASS || r == ROW_KEYS) ? getNote(s.pg[s.pgCur], r, cx) : 0;
  fireOnce(r, audioNow(), ST_ON, deg, false);
}

static void play(bool y) {
  on = y;
  for (int i = 0; i < ROWS_; i++) skipRecStep[i] = -1;
  if (y) {
    nextFrame = audioNow() + 2400;
    nextRem = 0;
    stepNo = 0;
    bar = 0;
    if (s.songOn && s.chainLen > 0) {
      chainPos = 0;
      s.pgCur = s.chain[0];
    }
  } else {
    damp(-1);
    save();
  }
}

static void loadBeat(int idx, bool recordUndo = true) {
  if (idx < 0) idx = NUM_BEATS - 1;
  if (idx >= NUM_BEATS) idx = 0;
  if (recordUndo) snapshot();
  applyPreset(idx);
  dirty = true;
  play(true);
}

// ---- transport & timing ----
static uint32_t stepBaseLen() { return 720000u / s.bpm; }

static int heardStep() {
  int l = (int)stepBaseLen();
  if (l < 1) l = 1;
  int rem = (int32_t)(nextFrame - audioNow() + LATENCY_FRAMES);
  int behind = rem > 0 ? (rem + l - 1) / l : 0;
  return (stepNo + 32 - behind) & 15;
}

static int nearestStep() {
  float l = (float)stepBaseLen();
  float rem = (float)(int32_t)(nextFrame - audioNow() + LATENCY_FRAMES);
  float frac = (float)stepNo - rem / l;
  int ns = (int)floorf(frac + 0.5f);
  return ((ns % 16) + 16) % 16;
}

static void scheduleAudio() {
  if (!on) return;
  while ((int32_t)(nextFrame - audioNow()) < 2900) {
    if (nextRem >= s.bpm) nextRem %= s.bpm;
    uint32_t num = 720000u + nextRem;
    uint32_t base = num / s.bpm;
    nextRem = num % s.bpm;
    uint32_t sw = (720000u / s.bpm) * s.swing / 9u;
    uint32_t dur = (stepNo & 1) ? (base - sw) : (base + sw);

    const Page &p = s.pg[s.pgCur];
    for (int r = 0; r < ROWS_; r++) {
      if ((s.mute >> r) & 1u) continue;
      if (skipRecStep[r] == stepNo) { skipRecStep[r] = -1; continue; }
      int st = getStep(p, r, stepNo);
      if (st != ST_OFF) {
        int deg = (r == ROW_BASS || r == ROW_KEYS) ? getNote(p, r, stepNo) : 0;
        fireStep(r, nextFrame, st, deg, dur);
      }
    }
    nextFrame += dur;
    if (++stepNo == STEPS_) {
      stepNo = 0;
      bar++;
      if (s.songOn && s.chainLen > 0) {
        chainPos = (chainPos + 1) % s.chainLen;
        s.pgCur = s.chain[chainPos];
      }
    }
  }
}

// ---- scroll helpers ----
static void keepCursorVisible() {
  if (cy < scrollTarget) scrollTarget = cy;
  else if (cy > scrollTarget + VIS_ROWS - 1) scrollTarget = cy - (VIS_ROWS - 1);
  if (scrollTarget < 0) scrollTarget = 0;
  if (scrollTarget > ROWS_ - VIS_ROWS) scrollTarget = ROWS_ - VIS_ROWS;
}

static void keepSheetVisible() {
  if (sheetRow < sheetScroll) sheetScroll = sheetRow;
  else if (sheetRow > sheetScroll + SHEET_VIS - 1) sheetScroll = sheetRow - (SHEET_VIS - 1);
  if (sheetScroll < 0) sheetScroll = 0;
  if (sheetScroll > SHEET_ITEMS - SHEET_VIS) sheetScroll = SHEET_ITEMS - SHEET_VIS;
}

static void closeSheet() {
  sheetOpen = false;
  holdA = 0;
  save();
}

static void begin() {
  load();
  sampler::load();
  t = 0;
  cx = cy = scrollTarget = sheetRow = sheetScroll = 0;
  scrollY = 0;
  holdB = holdA = ab = rep = toastT = 0;
  sheetOpen = liveMode = bOpened = bWaitRel = aDown = aEditedNote = aSnapped = abWaitRel = liveSnapped = false;
  hasUndo = false;
  toast[0] = 0;
  for (uint8_t &g : padGlow) g = 0;
  for (int8_t &sk : skipRecStep) sk = -1;
  setTone(T_WOBBLE);
  liveKeys(nullptr);
  play(true);
}

// ---- sheet input ----
static void tickSheet(const Input &in) {
  if (bWaitRel) { if (!in.held[K_B]) bWaitRel = false; }
  else if (in.hit[K_B]) { closeSheet(); return; }

  int dx = in.hit[K_RIGHT] - in.hit[K_LEFT];
  int dy = in.hit[K_DOWN] - in.hit[K_UP];
  bool any = in.held[K_LEFT] || in.held[K_RIGHT] || in.held[K_UP] || in.held[K_DOWN];
  rep = any ? rep + 1 : 0;
  if (rep > 16 && rep % 4 == 0) {
    dx = in.held[K_RIGHT] - in.held[K_LEFT];
    dy = in.held[K_DOWN] - in.held[K_UP];
  }

  if (dy) {
    sheetRow = (sheetRow + SHEET_ITEMS + dy) % SHEET_ITEMS;
    keepSheetVisible();
    holdA = 0;
    drum(D_TICK, .35f);
  }

  // Row 2 (song) has tap A = add page, hold A = clear chain
  if (sheetRow == 2) {
    if (in.hit[K_A]) holdA = 1;
    else if (in.held[K_A] && holdA > 0) {
      if (++holdA == HOLD_A_CLR) {
        snapshot();
        s.chainLen = 0;
        s.songOn = 0;
        chainPos = 0;
        dirty = true;
        holdA = -1;
        showToast("chain cleared");
        drum(D_SNARE, .4f);
      }
    } else if (!in.held[K_A]) {
      if (holdA > 0 && holdA < HOLD_A_CLR) {
        if (s.chainLen < MAX_CHAIN) {
          snapshot();
          s.chain[s.chainLen++] = s.pgCur;
          dirty = true;
          char msg[20]; snprintf(msg, sizeof msg, "added p%d", s.pgCur + 1);
          showToast(msg);
          drum(D_TICK, .55f);
        } else {
          showToast("chain full");
        }
      }
      holdA = 0;
    }
  } else {
    holdA = 0;
  }

  if (dx) {
    switch (sheetRow) {
      case 0: // beat
        loadBeat((s.beatIdx + NUM_BEATS + dx) % NUM_BEATS, true);
        showToast(PRESET[s.beatIdx].name);
        break;
      case 1: // page
        s.pgCur = (uint8_t)((s.pgCur + PAGES_ + dx) & 7);
        dirty = true;
        drum(D_TICK, .4f);
        break;
      case 2: // song on/off
        snapshot();
        s.songOn ^= 1;
        if (s.songOn && s.chainLen > 0) { chainPos = 0; s.pgCur = s.chain[0]; }
        dirty = true;
        drum(D_TICK, .4f);
        break;
      case 3: { // speed
        if (rep == 0 || rep == 17) snapshot();
        int v = (int)s.bpm + dx * 2;
        s.bpm = (uint8_t)(v < 50 ? 50 : v > 200 ? 200 : v);
        dirty = true;
        break;
      }
      case 4: { // swing
        snapshot();
        int v = (int)s.swing + dx;
        s.swing = (uint8_t)(v < 0 ? 0 : v > 3 ? 3 : v);
        dirty = true;
        drum(D_TICK, .4f);
        break;
      }
      case 5: // kit
        snapshot();
        s.kit = (uint8_t)((s.kit + KIT_COUNT + dx) % KIT_COUNT);
        dirty = true;
        if (!on) smp((int)s.kit * KIT_SOUNDS + ROW_KICK, .9f, 0.0f, audioNow());
        break;
      case 6: // row mute
        snapshot();
        s.mute ^= (uint32_t)(1u << cy);
        dirty = true;
        drum(D_TICK, .4f);
        break;
      default:
        break;
    }
  }

  if (in.hit[K_A] && sheetRow != 2) {
    switch (sheetRow) {
      case 0: // beat: reload & play at once
        loadBeat(s.beatIdx, false);
        showToast(PRESET[s.beatIdx].name);
        break;
      case 1: { // page: copy to next empty
        int dst = -1;
        for (int k = 1; k < PAGES_; k++) {
          int cand = (s.pgCur + k) & 7;
          if (pageEmpty(cand)) { dst = cand; break; }
        }
        if (dst >= 0) {
          snapshot();
          s.pg[dst] = s.pg[s.pgCur];
          s.pgCur = (uint8_t)dst;
          dirty = true;
          char msg[20]; snprintf(msg, sizeof msg, "copied -> p%d", dst + 1);
          showToast(msg);
          drum(D_TICK, .6f);
        } else {
          showToast("no empty page");
        }
        break;
      }
      case 5: // kit preview
        smp((int)s.kit * KIT_SOUNDS + ROW_KICK, .9f, 0.0f, audioNow());
        break;
      case 6: // row clear
        snapshot();
        s.pg[s.pgCur].step[cy] = 0;
        dirty = true;
        showToast("row cleared");
        drum(D_SNARE, .4f);
        break;
      case 7: // finger drums
        liveMode = true;
        liveSnapped = false;
        ab = 0;
        closeSheet();
        break;
      case 8: // undo
        if (hasUndo) {
          s = undoSnap;
          hasUndo = false;
          dirty = true;
          if (s.chainLen > 0) chainPos %= s.chainLen; else chainPos = 0;
          showToast("undone");
          drum(D_TICK, .5f);
        } else {
          showToast("nothing to undo");
        }
        break;
      case 9: // leave
        on = false;
        sheetOpen = false;
        save();
        damp(-1);
        leave();
        break;
      default:
        break;
    }
  }
}

// ---- finger drumming input ----
static void tickLive(const Input &in) {
  for (uint8_t &g : padGlow) if (g) g--;
  if (in.held[K_A] && in.held[K_B]) {
    if (++ab >= AB_LEAVE_TICKS) {
      liveMode = false;
      ab = 0;
      abWaitRel = true;
      save();
    }
    return;
  }
  ab = 0;
  for (int k = 0; k < K_COUNT; k++) {
    if (!in.hit[k]) continue;
    int r = PAD_ROW[k];
    int deg = 0;
    if (r == ROW_BASS || r == ROW_KEYS) {
      int ns = on ? nearestStep() : cx;
      deg = getNote(s.pg[s.pgCur], r, ns);
      if (r == ROW_KEYS && deg == 0) deg = 2;
    }
    // Immediate hit with least delay possible
    fireOnce(r, audioNow(), ST_ON, deg, false);
    padGlow[k] = 9;
    if (on) {
      int ns = nearestStep();
      if (!liveSnapped) { snapshot(); liveSnapped = true; }
      Page &p = s.pg[s.pgCur];
      if (getStep(p, r, ns) == ST_OFF) setStep(p, r, ns, ST_ON);
      if (r == ROW_BASS || r == ROW_KEYS) setNote(p, r, ns, deg);
      if (ns == stepNo) skipRecStep[r] = (int8_t)ns;
      dirty = true;
    }
  }
}

// ---- main tick ----
static void tick(const Input &in) {
  t += DT;
  if (toastT) toastT--;
  scrollY += ((float)scrollTarget - scrollY) * 0.38f;
  if (fabsf((float)scrollTarget - scrollY) < 0.02f) scrollY = (float)scrollTarget;

  scheduleAudio();

  if (liveMode) { tickLive(in); return; }

  // Wait for A and B to be released after exiting finger drums before allowing app-exit A+B
  if (abWaitRel) {
    if (!in.held[K_A] && !in.held[K_B]) abWaitRel = false;
    return;
  }

  // A+B held leaves the app (works from grid or sheet)
  if (in.held[K_A] && in.held[K_B]) {
    holdB = 0; aDown = false; bOpened = true;
    if (++ab == AB_LEAVE_TICKS) { on = false; sheetOpen = false; save(); damp(-1); leave(); }
    return;
  }
  ab = 0;

  if (sheetOpen) { tickSheet(in); return; }

  // B: tap = play/stop, hold 0.35 s = open sheet
  if (in.hit[K_B]) { holdB = 1; bOpened = false; }
  else if (in.held[K_B] && holdB > 0) {
    if (++holdB == HOLD_B_TICKS) {
      sheetOpen = true;
      bOpened = true;
      bWaitRel = true;
      aDown = false;
      holdB = 0;
      keepSheetVisible();
      drum(D_TICK, .45f);
      return;
    }
  } else if (!in.held[K_B]) {
    if (holdB > 0 && !bOpened) play(!on);
    holdB = 0;
  }

  // Arrows with repeat
  int dx = in.hit[K_RIGHT] - in.hit[K_LEFT];
  int dy = in.hit[K_DOWN] - in.hit[K_UP];
  bool any = in.held[K_LEFT] || in.held[K_RIGHT] || in.held[K_UP] || in.held[K_DOWN];
  rep = any ? rep + 1 : 0;
  if (rep > 16 && rep % 4 == 0) {
    dx = in.held[K_RIGHT] - in.held[K_LEFT];
    dy = in.held[K_DOWN] - in.held[K_UP];
  }

  // On bass/keys: hold A + UP/DOWN edits note degree 0..7 and plays it
  bool isNoteRow = (cy == ROW_BASS || cy == ROW_KEYS);
  if (isNoteRow) {
    if (in.hit[K_A]) { aDown = true; aEditedNote = false; aSnapped = false; }
    if (in.held[K_A] && aDown) {
      int nd = -dy; // UP -> higher degree, DOWN -> lower degree
      if (nd != 0) {
        if (!aSnapped) { snapshot(); aSnapped = true; }
        aEditedNote = true;
        Page &p = s.pg[s.pgCur];
        if (getStep(p, cy, cx) == ST_OFF) setStep(p, cy, cx, ST_ON);
        int deg = getNote(p, cy, cx) + nd;
        if (deg < 0) deg = 0; else if (deg > 7) deg = 7;
        setNote(p, cy, cx, deg);
        dirty = true;
        fireOnce(cy, audioNow(), getStep(p, cy, cx), deg, false);
      }
      if (dx) cx = (cx + STEPS_ + dx) & 15;
      return;
    }
    if (!in.held[K_A] && aDown) {
      aDown = false;
      if (!aEditedNote) {
        snapshot();
        Page &p = s.pg[s.pgCur];
        int st = (getStep(p, cy, cx) + 1) & 3;
        setStep(p, cy, cx, st);
        dirty = true;
        rumble(14, .4f);
        if (!on && st != ST_OFF) fireOnce(cy, audioNow(), st, getNote(p, cy, cx), false);
      }
    }
  } else {
    aDown = false;
    if (in.hit[K_A]) {
      snapshot();
      Page &p = s.pg[s.pgCur];
      int st = (getStep(p, cy, cx) + 1) & 3;
      setStep(p, cy, cx, st);
      dirty = true;
      rumble(14, .4f);
      if (!on && st != ST_OFF) previewRow(cy);
    }
  }

  if (dx) cx = (cx + STEPS_ + dx) & 15;
  if (dy) {
    cy = (cy + ROWS_ + dy) % ROWS_;
    keepCursorVisible();
    if (!on) previewRow(cy);
  }
}

// ---- drawing ----
static void drawGrid(GFXcanvas16 &c, Inks in) {
  print(c, A_SHEET, 0, 0, in);
  char b[32];
  const Page &p = s.pg[s.pgCur];
  const int X0 = 47, Y0 = 31, SX = 12, SY = 17, GTOP = 21, GBOT = 125;
  int h = on ? heardStep() : -1;

  // Playhead halftone column
  if (h >= 0) shade(c, X0 + h * SX - 6, GTOP, SX, GBOT - GTOP, in[X_SPOT], .55f);

  // Visible scrolling rows (6 rows visible out of 20)
  for (int r = 0; r < ROWS_; r++) {
    int y = Y0 + (int)lroundf(((float)r - scrollY) * (float)SY);
    if (y < GTOP + 5 || y > GBOT - 6) continue;
    bool isCur = (r == cy);
    bool muted = ((s.mute >> r) & 1u) != 0;
    bool emptyPad = (r >= ROW_PAD0 && !sampler::padFilled(r - ROW_PAD0));
    bool dim = muted || emptyPad;
    uint16_t nameCol = dim ? in[X_K4] : in[isCur ? X_INK : X_K3];
    type(c, TYPE, 4, y + 4, ROW_NAME[r], nameCol);
    if (dim) {
      int nw = typeW(TYPE, ROW_NAME[r]);
      c.drawFastHLine(3, y, nw + 3, in[X_SPOT]);
      c.drawFastHLine(3, y + 1, nw + 3, in[X_INK]);
    }

    bool isNote = (r == ROW_BASS || r == ROW_KEYS);
    for (int i = 0; i < STEPS_; i++) {
      int x = X0 + i * SX;
      int st = getStep(p, r, i);
      bool hitNow = (st != ST_OFF) && (i == h) && !dim;
      if (st != ST_OFF) {
        int dy = 0;
        if (isNote) {
          int deg = getNote(p, r, i);
          dy = 5 - (deg * 10 + 3) / 7;  // degree 0 = +5 (low), degree 7 = -5 (high)
        }
        int yy = y + dy;
        uint16_t mainCol = dim ? in[X_K4] : in[X_INK];
        uint16_t spotCol = dim ? in[X_K5] : in[X_SPOT];
        if (st == ST_ROLL) {
          // Two small dots side-by-side
          int rr = hitNow ? 3 : 2;
          c.fillCircle(x - 3, yy, rr, mainCol);
          c.fillCircle(x + 3, yy, rr, mainCol);
          if (hitNow) dot(c, x, yy, spotCol, 32);
        } else if (st == ST_LOUD) {
          // Bigger dot with off-register spot halo
          int R = hitNow ? 6 : 5;
          c.fillCircle(x + 1, yy + 1, R + 1, spotCol);
          c.fillCircle(x, yy, R, mainCol);
          dot(c, x - 2, yy - 1, in[X_PAPER], 32);
        } else {
          // Normal hit (keeps v1 photocopied speckle look)
          int R = hitNow ? 5 : 4;
          if (hash2(i, r) & 1) c.fillCircle(x + 1, yy + 1, R, spotCol);
          c.fillCircle(x, yy, R, mainCol);
          if (hash2(i, r) % 3 == 0) { dot(c, x - 1, yy + 1, in[X_K5], 32); dot(c, x + 1, yy - 1, in[X_K5], 32); }
        }
      } else {
        if (i % 4 == 0) c.fillRect(x - 1, y - 1, 3, 3, in[X_K3]);
        else dot(c, x, y, in[X_K2], 32);
      }
    }

    // Blinking cursor corners on current cell
    if (isCur && !sheetOpen) {
      int x = X0 + cx * SX;
      bool bl = (step9(t) & 4) != 0;
      uint16_t cc = in[bl ? X_SPOT : X_INK];
      for (int k = -7; k <= 7; k++) {
        int ak = k < 0 ? -k : k;
        if (ak > 3) {
          for (int q = -7; q <= 7; q += 14) {
            dot(c, x + k, y + q, cc, 32);
            dot(c, x + q, y + k, cc, 32);
          }
        }
      }
    }
  }

  // Thin scroll mark on the right
  const int trkTop = GTOP + 1, trkH = GBOT - GTOP - 2;
  c.drawFastVLine(237, trkTop, trkH, in[X_K4]);
  int thumbH = trkH * VIS_ROWS / ROWS_;
  int thumbY = trkTop + (int)lroundf(scrollY * (float)(trkH - thumbH) / (float)(ROWS_ - VIS_ROWS));
  c.fillRect(236, thumbY, 3, thumbH, in[X_INK]);

  // Top bar: 8 page tabs + song/kit indicator + BPM
  for (int i = 0; i < PAGES_; i++) {
    int tx = 4 + i * 16;
    bool cur = (i == s.pgCur);
    bool emp = pageEmpty(i);
    tape(c, tx, 2, 14, 15, in[cur ? X_INK : X_WHITE], i);
    snprintf(b, sizeof b, "%d", i + 1);
    type(c, TYPE, tx + 4, 13, b, in[cur ? X_WHITE : emp ? X_K3 : X_INK]);
    if (s.songOn && s.chainLen > 0) {
      for (int j = 0; j < s.chainLen; j++) {
        if (s.chain[j] == i) { c.fillRect(tx + 2, 17, 10, 2, in[X_SPOT]); break; }
      }
    }
  }
  // Kit / play status tag between tabs and BPM
  const char *tag = !on ? "stop" : s.songOn ? "song" : KIT_NAME[s.kit];
  type(c, TYPE, 138, 13, tag, in[!on ? X_SPOT : X_K3]);

  snprintf(b, sizeof b, "%d", s.bpm);
  type(c, HEAD, W - 6 - typeW(HEAD, b), 18, b, in[X_INK]);

  // Footer: live note readout when holding A on bass/keys, toast feedback, or first-seconds hint only
  if (aDown && (cy == ROW_BASS || cy == ROW_KEYS)) {
    lib::Pick ch = barChord(bar);
    char nn[8]; noteLabel(cy, getNote(p, cy, cx), ch, nn, sizeof nn);
    snprintf(b, sizeof b, "%s%s  %s  ^v", ROOT[ch.root], KIND[ch.kind], nn);
    label(c, 5, 120, b, in[X_INK], in[X_PAPER], 4);
  } else if (toastT > 0) {
    label(c, 5, 120, toast, in[X_INK], in[X_PAPER], 6);
  } else if (t < 4.5f && !sheetOpen) {
    label(c, 5, 120, "A stamp  B play  hold B: sheet", in[X_INK], in[X_PAPER], 2);
  }
}

static void drawSheet(GFXcanvas16 &c, Inks in) {
  shade(c, 0, 0, W, H, in[X_INK], .30f);
  // Photocopied paper sheet with offset ink shadow
  tape(c, 10, 6, 222, 123, in[X_INK], 7);
  tape(c, 7, 4, 222, 123, in[X_PAPER], 5);

  type(c, HEAD, 15, 21, "beats", in[X_INK]);
  type(c, TYPE, 174, 18, "B close", in[X_K3]);
  c.drawFastHLine(14, 24, 206, in[X_INK]);

  char val[40];
  for (int v = 0; v < SHEET_VIS; v++) {
    int idx = sheetScroll + v;
    if (idx >= SHEET_ITEMS) break;
    int ry = 27 + v * 15;
    bool sel = (idx == sheetRow);
    if (sel) tape(c, 13, ry, 204, 14, in[X_INK], idx);
    uint16_t fgL = in[sel ? X_SPOT : X_INK];
    uint16_t fgV = in[sel ? X_PAPER : X_K1];

    type(c, TYPE, 18, ry + 10, SHEET_LABEL[idx], fgL);

    val[0] = 0;
    switch (idx) {
      case 0: snprintf(val, sizeof val, "%s", PRESET[s.beatIdx].name); break;
      case 1: snprintf(val, sizeof val, "%d/8", s.pgCur + 1); break;
      case 2: {
        char chs[20]; int n = s.chainLen < 16 ? s.chainLen : 16;
        for (int i = 0; i < n; i++) chs[i] = (char)('1' + s.chain[i]);
        chs[n] = 0;
        if (n == 0) snprintf(val, sizeof val, "%s (empty)", s.songOn ? "on" : "off");
        else snprintf(val, sizeof val, "%s %s", s.songOn ? "on" : "off", chs);
        break;
      }
      case 3: snprintf(val, sizeof val, "%d bpm", s.bpm); break;
      case 4: snprintf(val, sizeof val, "%d", s.swing); break;
      case 5: snprintf(val, sizeof val, "%s", KIT_NAME[s.kit]); break;
      case 6: {
        bool ep = (cy >= ROW_PAD0 && !sampler::padFilled(cy - ROW_PAD0));
        snprintf(val, sizeof val, "%s %s", ROW_NAME[cy], ((s.mute >> cy) & 1u) ? "muted" : ep ? "empty" : "on");
        break;
      }
      case 7: snprintf(val, sizeof val, "A"); break;
      case 8: snprintf(val, sizeof val, "%s", hasUndo ? "A" : "none"); break;
      case 9: snprintf(val, sizeof val, "A"); break;
    }
    int vx = idx == 7 ? 196 : 68;
    type(c, TYPE, vx, ry + 10, val, fgV, 0, 214);
  }

  // Sheet scroll bar
  const int sTop = 28, sH = 88;
  c.drawFastVLine(221, sTop, sH, in[X_K4]);
  int th = sH * SHEET_VIS / SHEET_ITEMS;
  int ty = sTop + sheetScroll * (sH - th) / (SHEET_ITEMS - SHEET_VIS);
  c.fillRect(220, ty, 3, th, in[X_INK]);

  // Compact footer action hint or toast
  const char *foot = "";
  if (toastT > 0) foot = toast;
  else if (sheetRow == 0) foot = "< > pick   A play";
  else if (sheetRow == 1) foot = "< > page   A copy to empty";
  else if (sheetRow == 2) foot = "< > on/off  A add  hold: clr";
  else if (sheetRow == 6) foot = "< > mute   A clear row";
  else if (sheetRow == 3 || sheetRow == 4 || sheetRow == 5) foot = "< > change";
  else foot = "A go";
  type(c, TYPE, 16, 124, foot, in[X_K3], 0, 222);
}

static void drawLive(GFXcanvas16 &c, Inks in) {
  print(c, A_SHEET, 0, 0, in);
  type(c, HEAD, 8, 21, "finger drums", in[X_INK]);
  char b[20];
  snprintf(b, sizeof b, "%s %d", on ? "rec" : "jam", s.bpm);
  label(c, W - typeW(TYPE, b) - 16, 5, b, in[on ? X_SPOT : X_INK], in[on ? X_INK : X_PAPER], 2);

  // 16-step playhead bar
  int h = on ? heardStep() : -1;
  for (int i = 0; i < STEPS_; i++) {
    int x = 10 + i * 14;
    c.fillRect(x, 28, 10, i == h ? 6 : 3, in[i == h ? X_SPOT : (i % 4 == 0 ? X_INK : X_K4)]);
  }

  // Six tactile pads matching the physical buttons (left d-pad cross, right B & A)
  struct PadBox { int k, x, y, w, h; const char *nm; };
  static const PadBox PADS[6] = {
    { K_UP,    50, 42, 46, 26, "hat"   },
    { K_LEFT,   6, 68, 46, 26, "kick"  },
    { K_RIGHT, 94, 68, 46, 26, "clap"  },
    { K_DOWN,  50, 94, 46, 26, "snare" },
    { K_B,    154, 78, 38, 36, "bass"  },
    { K_A,    196, 52, 38, 36, "keys"  },
  };
  for (const PadBox &pb : PADS) {
    bool lit = padGlow[pb.k] > 0;
    tape(c, pb.x, pb.y, pb.w, pb.h, in[lit ? X_SPOT : X_INK], pb.k);
    keyMark(c, pb.k, pb.x + 9, pb.y + 10, in[lit ? X_INK : X_SPOT]);
    type(c, TYPE, pb.x + 6, pb.y + pb.h - 5, pb.nm, in[lit ? X_INK : X_PAPER]);
  }

  type(c, TYPE, 8, 131, "hold A+B: back", in[X_K3]);
}

static void draw(GFXcanvas16 &c) {
  Inks in = INKS_MARIGOLD;
  if (liveMode) { drawLive(c, in); return; }
  drawGrid(c, in);
  if (sheetOpen) drawSheet(c, in);
}

static bool over() { return false; }
static int score() { return 0; }

static Input bot() {
  Input i = {};
  int k = (int)(t * 50);
  // Move across grid, stamp steps, scroll down to bass/keys, open sheet around tick 220, browse beats, close
  if (k == 210) { i.hit[K_B] = true; i.held[K_B] = true; }
  else if (k > 210 && k < 232) { i.held[K_B] = true; }
  else if (k == 260 || k == 290 || k == 320) { i.hit[K_RIGHT] = true; i.held[K_RIGHT] = true; }
  else if (k == 350 || k == 370) { i.hit[K_DOWN] = true; i.held[K_DOWN] = true; }
  else if (k == 400) { i.hit[K_B] = true; i.held[K_B] = true; }
  else if (k % 18 == 9) {
    static const Key SEQ[7] = { K_RIGHT, K_A, K_DOWN, K_DOWN, K_RIGHT, K_A, K_DOWN };
    Key ky = SEQ[(k / 18) % 7];
    i.hit[ky] = true;
    i.held[ky] = true;
  }
  return i;
}

static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_BEATS, x, 0, INKS_MARIGOLD); }

}  // namespace beats

static const Game APP_BEATS = {
  "beats", "sixteen steps", nullptr,
  beats::begin, beats::tick, beats::draw,
  beats::over, beats::score, beats::bot,
  beats::poster, true, 0
};
