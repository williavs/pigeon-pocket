// potholes v2: downhill flow through a suburb at night.
// One smooth C1 curve of hills, pools, snow banks and roofs. Hold A to pump & dive, release to pop; arrows spin & flip; stay ahead of the lights going out.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "zine.h"
#include "synth.h"

namespace holes {

static constexpr float PI_F = 3.14159265f;
static constexpr float GRAV = 460.0f;
static constexpr float V_MIN = 60.0f;
static constexpr float V_MAX = 420.0f;
static constexpr float MAX_LEAD = 720.0f;     // 6 lamps x 120 px
static constexpr int   BASE_SY = 98;          // screen y when world y == camY

enum State : uint8_t { ST_ROLL, ST_AIR, ST_GRIND, ST_TUMBLE, ST_DARK_END };
enum SegTheme : uint8_t { TH_ROAD, TH_SNOW, TH_POOL, TH_WORK, TH_DOCK };
enum ObKind : uint8_t { OB_HOLE, OB_CONE, OB_CART, OB_BARR, OB_RAIL, OB_ROOF, OB_WIRE };
enum TrickKind : int8_t { TRK_NONE = -1, TRK_KICK = 0, TRK_SHOVE = 1 };

// Distinct trick bitmask for combo multiplier ("Combo multiplies each different trick")
enum TrickBit : uint16_t {
  TB_SPIN  = 1 << 0,
  TB_KICK  = 1 << 1,
  TB_SHOVE = 1 << 2,
  TB_GRAB  = 1 << 3,
  TB_RAIL  = 1 << 4,
  TB_ROOF  = 1 << 5,
  TB_WIRE  = 1 << 6,
  TB_GAP   = 1 << 7,
  TB_BIG   = 1 << 8,
};

struct Seg {
  float x0, x1, y0, y1;
  uint8_t theme;
};

struct Ob {
  uint8_t kind, var;
  bool active, used, flying;
  float x0, x1;
  float y0, y1;      // top height at x0, x1 (grindables) or current world y (flying props)
  float vx, vy, ang, angV;
};

struct Fry {
  float x, y;
  bool active;
};

struct Pigeon {
  float x, y, vx, vy, animT;
  bool active, scared, onWire;
};

struct Part {
  float x, y, vx, vy, t, life;
  uint8_t col;
  bool active;
};

struct TrailPt {
  float x, y;
  bool valid;
};

struct Tag {
  char s[16];
  float t;
  uint8_t seed;
};

struct Box { int x0, y0, x1, y1; };
static inline bool boxHit(const Box &a, const Box &b) {
  return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}

static constexpr int MAX_SEG = 64;
static constexpr int MAX_OB = 24;
static constexpr int MAX_FRY = 40;
static constexpr int MAX_PIG = 14;
static constexpr int MAX_PT = 40;
static constexpr int MAX_TRAIL = 18;
static constexpr int MAX_TAG = 2;             // 0 = current trick (white), 1 = landing word or combo (orange)
static constexpr float TAG_LIFE = 1.05f;

static Seg segs[MAX_SEG];
static int segHead, segCount;

static Ob obs[MAX_OB];
static Fry fries[MAX_FRY];
static Pigeon pigs[MAX_PIG];
static Part pts[MAX_PT];
static TrailPt trail[MAX_TRAIL];
static int trailHead;
static Tag tags[MAX_TAG];
static uint8_t tagSeq;

// Core skater state (world Y increases UPWARD)
static State st;
static float px, py, v, vx, vy;
static float ang, angVel, spinAccum, assistUsed;
static float crouchT, coyoteT, jumpBufT, bufCrouch;
static float airT, airMaxClear, sloMoT, tumbleT, preTumbleV, wobbleT, landT;
static float grabT, trickT;
static int8_t trick;
static bool grabbing, grabCounted, sloMoUsed, crouching, prevA, poppedThisAir;
static int spinsDone, curGrindIdx;
static float grindDistAcc;

// Camera
static float camX, camY, skScreenX, shake;

// Detached board during tumble
static float boardX, boardY, boardVx, boardVy, boardAng, boardAngV;

// Scoring, combos, darkness front
static float t, darkX, avgSpeed, shown;
static int trickScore, bonusMetres, bankPts, combo, fryStreak;
static uint16_t trickMask;
static float bankT, fryStreakT;
static int endT;

// Teaching flags (reset on begin() for determinism)
static bool didPump, didPop, didSpin;
static float tipCool;

// Stats exposed for test_skate.cpp verification
static int tumblesStarted, tumblesRecovered, cleanLands, sketchyLands, tricksBanked, friesGot;

// Audio
static uint32_t riffAt;
static int riffI, lastKerb;
static float lastWheelLev, lastWheelPitch;

// Bot skill level (0..2, chosen by rnd at start)
static int botSkill = 2;

static inline float clampf_(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float wrapPi(float a) {
  while (a > PI_F) a -= 2.0f * PI_F;
  while (a < -PI_F) a += 2.0f * PI_F;
  return a;
}

// ---- Terrain: joined cosine pieces, strictly C1 continuous ----
static void pushSeg(float L, float y1, uint8_t theme) {
  if (L < 16.0f) L = 16.0f;
  float x0 = -200.0f, y0 = 0.0f;
  if (segCount > 0) {
    const Seg &prev = segs[(segHead + segCount - 1) & (MAX_SEG - 1)];
    x0 = prev.x1;
    y0 = prev.y1;
  }
  if (segCount == MAX_SEG) {
    segHead = (segHead + 1) & (MAX_SEG - 1);
    segCount--;
  }
  int idx = (segHead + segCount) & (MAX_SEG - 1);
  segs[idx] = { x0, x0 + L, y0, y1, theme };
  segCount++;
}

static void groundEval(float x, float &y, float &dy, float &d2y, uint8_t *thOut = nullptr) {
  if (segCount <= 0) { y = dy = d2y = 0.0f; if (thOut) *thOut = TH_ROAD; return; }
  // Find segment containing x
  int chosen = segHead;
  for (int i = 0; i < segCount; i++) {
    int idx = (segHead + i) & (MAX_SEG - 1);
    const Seg &s = segs[idx];
    chosen = idx;
    if (x < s.x1 || i == segCount - 1) break;
  }
  const Seg &s = segs[chosen];
  float L = s.x1 - s.x0;
  float u = clampf_((x - s.x0) / L, 0.0f, 1.0f);
  float amp = s.y1 - s.y0;
  float p = PI_F * u;
  y = s.y0 + amp * 0.5f * (1.0f - cosf(p));
  dy = amp * (0.5f * PI_F / L) * sinf(p);
  d2y = amp * (0.5f * PI_F * PI_F / (L * L)) * cosf(p);
  if (thOut) *thOut = s.theme;
}

static float groundY(float x) { float y, dy, d2; groundEval(x, y, dy, d2); return y; }
static float groundSlope(float x) { float y, dy, d2; groundEval(x, y, dy, d2); return dy; }
static float groundAng(float x) { return atan2f(groundSlope(x), 1.0f); }

// Fast O(W) ground height scan for draw(): single advancing segment cursor, cosf only
static void groundYRow(float xStart, int *syOut, uint8_t *thOut, int sh) {
  if (segCount <= 0) {
    for (int x = 0; x < W; x++) { syOut[x] = BASE_SY + sh; thOut[x] = TH_ROAD; }
    return;
  }
  int cur = 0;
  for (int x = 0; x < W; x++) {
    float wx = xStart + (float)x;
    while (cur < segCount - 1 && wx >= segs[(segHead + cur) & (MAX_SEG - 1)].x1) cur++;
    const Seg &s = segs[(segHead + cur) & (MAX_SEG - 1)];
    float L = s.x1 - s.x0;
    float u = clampf_((wx - s.x0) / L, 0.0f, 1.0f);
    float gy = s.y0 + (s.y1 - s.y0) * 0.5f * (1.0f - cosf(PI_F * u));
    int sy = (int)((float)BASE_SY - (gy - camY) + 0.5f) + sh;
    syOut[x] = sy < 0 ? 0 : sy > H ? H : sy;
    thOut[x] = s.theme;
  }
}

// ---- Particles, tags, props helpers ----
static void say(const char *s, bool landOrCombo = false) {
  Tag &g = tags[landOrCombo ? 1 : 0];
  snprintf(g.s, sizeof g.s, "%s", s);
  g.t = 0.0f;
  g.seed = ++tagSeq;
}

static void emitPart(float x, float y, float pvx, float pvy, uint8_t col, float life) {
  for (int i = 0; i < MAX_PT; i++) {
    if (!pts[i].active) {
      pts[i] = { x, y, pvx, pvy, 0.0f, life, col, true };
      return;
    }
  }
}

static void emitDust(float x, float y, int n, uint8_t col = X_WHITE) {
  for (int i = 0; i < n; i++) {
    float a = rndf(0.15f, PI_F - 0.15f);
    float sp = rndf(24.0f, 82.0f);
    emitPart(x + rndf(-6, 6), y + rndf(0, 3), cosf(a) * sp - v * 0.15f, sinf(a) * sp, col, rndf(0.22f, 0.45f));
  }
}

static void emitSpark(float x, float y) {
  emitPart(x, y + 1.0f, -rndf(40.0f, 110.0f), rndf(25.0f, 95.0f), rnd(2) ? X_SPOT : X_WHITE, rndf(0.14f, 0.28f));
}

static void pushDark(float amount) {
  darkX -= amount;
  if (px - darkX > MAX_LEAD) darkX = px - MAX_LEAD;
}

static void addOb(const Ob &o) {
  for (int i = 0; i < MAX_OB; i++) {
    if (!obs[i].active) { obs[i] = o; obs[i].active = true; return; }
  }
}

static void addFry(float x, float y) {
  for (int i = 0; i < MAX_FRY; i++) {
    if (!fries[i].active) { fries[i] = { x, y, true }; return; }
  }
}

static void addFryArc(float xStart, float yStart, float arcVx, float arcVy, int count, float dtStep = 0.11f) {
  for (int i = 0; i < count; i++) {
    float tau = (i + 1) * dtStep;
    float fx = xStart + arcVx * tau;
    float fy = yStart + arcVy * tau - 0.5f * GRAV * tau * tau;
    float gy = groundY(fx);
    if (fy < gy + 36.0f) fy = gy + 36.0f;
    if (fy > gy + 76.0f) fy = gy + 76.0f;
    addFry(fx, fy);
  }
}

static void addPigeon(float x, float y, bool onWire = false) {
  for (int i = 0; i < MAX_PIG; i++) {
    if (!pigs[i].active) {
      pigs[i] = { x, y, 0.0f, 0.0f, rndf(0, 4), true, false, onWire };
      return;
    }
  }
}

static float obTopY(const Ob &o, float x) {
  float span = o.x1 - o.x0;
  if (span < 1.0f) return o.y0;
  float u = clampf_((x - o.x0) / span, 0.0f, 1.0f);
  float base = o.y0 + (o.y1 - o.y0) * u;
  if (o.kind == OB_WIRE) base -= 7.0f * sinf(PI_F * u);   // gentle cable sag
  return base;
}

static float obSlope(const Ob &o, float x) {
  float span = o.x1 - o.x0;
  if (span < 1.0f) return 0.0f;
  float s = (o.y1 - o.y0) / span;
  if (o.kind == OB_WIRE) {
    float u = clampf_((x - o.x0) / span, 0.0f, 1.0f);
    s -= (7.0f * PI_F / span) * cosf(PI_F * u);
  }
  return s;
}

// ---- Procedural Suburb Terrain Generator ----
static void genAhead() {
  // Prune old segments & entities behind camera
  while (segCount > 8 && segs[segHead].x1 < px - 360.0f) {
    segHead = (segHead + 1) & (MAX_SEG - 1);
    segCount--;
  }
  for (int i = 0; i < MAX_OB; i++) {
    if (obs[i].active && obs[i].x1 < px - 220.0f && !obs[i].flying) obs[i].active = false;
    else if (obs[i].active && obs[i].flying && (obs[i].x0 < px - 220.0f || obs[i].x0 > px + 400.0f || obs[i].y0 < camY - 140.0f)) obs[i].active = false;
  }
  for (int i = 0; i < MAX_FRY; i++) if (fries[i].active && fries[i].x < px - 140.0f) fries[i].active = false;
  for (int i = 0; i < MAX_PIG; i++) if (pigs[i].active && (pigs[i].x < px - 140.0f || pigs[i].y > camY + 180.0f)) pigs[i].active = false;

  while (segCount > 0 && segs[(segHead + segCount - 1) & (MAX_SEG - 1)].x1 < px + 880.0f) {
    const Seg &last = segs[(segHead + segCount - 1) & (MAX_SEG - 1)];
    float cx = last.x1;
    float cy = last.y1;

    // Gentle pull back toward y=0 so world stays bounded
    float bias = clampf_(-cy * 0.25f, -18.0f, 18.0f);

    // First 25 s: ONLY gentle rollers, fries, and one-button jumps
    bool early = (t < 25.0f) && (cx < 4400.0f);
    if (early) {
      int pick = rnd(100);
      if (pick < 78) {
        float l1 = rndf(145.0f, 195.0f);
        float drop = rndf(26.0f, 42.0f);
        float yLow = clampf_(cy - drop + bias * 0.3f, -55.0f, 35.0f);
        pushSeg(l1, yLow, TH_ROAD);
        float l2 = rndf(135.0f, 185.0f);
        float rise = rndf(24.0f, 40.0f);
        float yHi = clampf_(yLow + rise + bias * 0.3f, -25.0f, 55.0f);
        pushSeg(l2, yHi, TH_ROAD);
        // Fries along the sweet crest jump line
        if (rnd(100) < 82) {
          float crestX = cx + l1 + l2;
          addFryArc(crestX - 24.0f, yHi + 8.0f, 190.0f, 155.0f, 4, 0.11f);
        }
        if (rnd(100) < 40) addPigeon(cx + l1 * 0.7f, groundY(cx + l1 * 0.7f), false);
      } else {
        // Short flat street breather with low fry hop
        float lf = rndf(110.0f, 160.0f);
        pushSeg(lf, cy, TH_ROAD);
        addFryArc(cx + 22.0f, cy + 8.0f, 165.0f, 130.0f, 3, 0.11f);
      }
      continue;
    }

    // Difficulty ramps smoothly from 25 s -> 115 s (90 s growth)
    float hard = clampf_((t - 25.0f) / 90.0f, 0.0f, 1.0f);
    int roll = rnd(100);

    if (roll < 26) {
      // 1. Long suburb roller chain (fast pumping!)
      float l1 = rndf(135.0f, 190.0f);
      float drop = rndf(34.0f, 46.0f + 22.0f * hard);
      float yLow = clampf_(cy - drop + bias * 0.3f, -75.0f, 35.0f);
      pushSeg(l1, yLow, TH_ROAD);
      float l2 = rndf(125.0f, 175.0f);
      float rise = rndf(32.0f, 44.0f + 20.0f * hard);
      float yHi = clampf_(yLow + rise + bias * 0.3f, -30.0f, 70.0f);
      pushSeg(l2, yHi, TH_ROAD);

      // Occasional cone or pothole on the flat/trough
      if (rnd(100) < (uint32_t)(35 + 35 * hard)) {
        float ox = cx + l1 - 12.0f;
        if (rnd(2) == 0) {
          Ob h = {}; h.kind = OB_HOLE; h.var = (uint8_t)rnd(hard > 0.5f ? 3 : 2);
          float w = h.var == 0 ? 30.0f : h.var == 1 ? 40.0f : 48.0f;
          h.x0 = ox; h.x1 = ox + w; h.y0 = groundY(ox); h.y1 = groundY(ox + w);
          addOb(h);
        } else {
          Ob c = {}; c.kind = rnd(3) == 0 ? OB_CART : OB_CONE;
          c.x0 = ox; c.x1 = ox + (c.kind == OB_CART ? 28.0f : 16.0f);
          c.y0 = groundY(ox); c.y1 = c.y0;
          addOb(c);
        }
      }
      if (rnd(100) < 75) {
        addFryArc(cx + l1 + l2 - 18.0f, yHi + 8.0f, 225.0f, 175.0f, 4, 0.11f);
      }
    } else if (roll < 46) {
      // 2. Snow bank kicker + big gap landing
      float lead = rndf(70.0f, 100.0f);
      pushSeg(lead, cy, TH_ROAD);
      float lk = rndf(68.0f, 90.0f);
      float kh = rndf(28.0f, 38.0f + 12.0f * hard);
      float yTop = clampf_(cy + kh, -10.0f, 82.0f);
      pushSeg(lk, yTop, TH_SNOW);
      float ld = rndf(130.0f, 175.0f);
      float yLand = clampf_(yTop - rndf(38.0f, 56.0f + 14.0f * hard), -75.0f, 40.0f);
      pushSeg(ld, yLand, TH_ROAD);

      // Pothole gap right past the snow bank lip
      float gx = cx + lead + lk + 14.0f;
      Ob h = {}; h.kind = OB_HOLE; h.var = (uint8_t)(hard > 0.45f ? 2 : 1);
      float hw = h.var == 2 ? 50.0f : 38.0f;
      h.x0 = gx; h.x1 = gx + hw; h.y0 = groundY(gx); h.y1 = groundY(gx + hw);
      addOb(h);

      addFryArc(cx + lead + lk - 8.0f, yTop + 10.0f, 235.0f, 195.0f, 5, 0.11f);
      if (rnd(100) < 50) addPigeon(cx + lead + 12.0f, cy, false);
    } else if (roll < 64) {
      // 3. Drained backyard pool (steep drop -> flat tile bottom -> steep launch lip!)
      float lIn = rndf(76.0f, 96.0f);
      float depth = rndf(40.0f, 50.0f + 14.0f * hard);
      float yBot = clampf_(cy - depth, -82.0f, 15.0f);
      pushSeg(lIn, yBot, TH_POOL);
      float lFlat = rndf(68.0f, 96.0f);
      pushSeg(lFlat, yBot, TH_POOL);
      float lOut = rndf(74.0f, 94.0f);
      float yRim = clampf_(yBot + depth + rndf(-4.0f, 10.0f), -25.0f, 75.0f);
      pushSeg(lOut, yRim, TH_POOL);
      float lLand = rndf(140.0f, 185.0f);
      float yAfter = clampf_(yRim - rndf(30.0f, 46.0f), -70.0f, 40.0f);
      pushSeg(lLand, yAfter, TH_ROAD);

      float lipX = cx + lIn + lFlat + lOut;
      addFryArc(lipX - 10.0f, yRim + 12.0f, 240.0f, 205.0f, 5, 0.11f);
      // Optional high wire or rail after the pool lip at higher difficulty
      if (hard > 0.25f && rnd(100) < 48) {
        float rx0 = lipX + 26.0f;
        float rlen = rndf(95.0f, 135.0f);
        Ob w = {}; w.kind = OB_WIRE; w.x0 = rx0; w.x1 = rx0 + rlen;
        w.y0 = yRim + 20.0f; w.y1 = groundY(rx0 + rlen) + 34.0f;
        addOb(w);
        addPigeon(rx0 + rlen * 0.45f, obTopY(w, rx0 + rlen * 0.45f), true);
      }
    } else if (roll < 84) {
      // 4. Grind line: loading dock / garage roof / street rail + downslope exit
      float lPre = rndf(90.0f, 120.0f);
      float yPre = clampf_(cy + rndf(-14.0f, 12.0f) + bias * 0.2f, -55.0f, 55.0f);
      pushSeg(lPre, yPre, TH_DOCK);
      float lMid = rndf(140.0f, 200.0f);
      pushSeg(lMid, yPre, TH_DOCK);
      float lDrop = rndf(130.0f, 170.0f);
      float yEnd = clampf_(yPre - rndf(30.0f, 48.0f), -75.0f, 35.0f);
      pushSeg(lDrop, yEnd, TH_ROAD);

      int kindPick = rnd(3);
      Ob g = {};
      g.x0 = cx + lPre + 18.0f;
      if (kindPick == 0) {
        g.kind = OB_RAIL;
        g.x1 = g.x0 + rndf(88.0f, 124.0f);
        g.y0 = yPre + 18.0f;
        g.y1 = yPre + 18.0f;
      } else if (kindPick == 1) {
        g.kind = OB_ROOF;
        g.x1 = g.x0 + rndf(105.0f, 148.0f);
        g.y0 = yPre + 26.0f;
        g.y1 = yPre + 26.0f;
      } else {
        g.kind = OB_WIRE;
        g.x1 = g.x0 + rndf(115.0f, 155.0f);
        g.y0 = yPre + 34.0f;
        g.y1 = yPre + 32.0f;
      }
      addOb(g);
      // Fries along the grind line
      int nf = 3 + rnd(2);
      for (int i = 0; i < nf; i++) {
        float fx = g.x0 + 18.0f + i * ((g.x1 - g.x0 - 32.0f) / (float)(nf > 1 ? nf - 1 : 1));
        addFry(fx, obTopY(g, fx) + 14.0f);
      }
      if (rnd(100) < 60) addPigeon(g.x0 + (g.x1 - g.x0) * 0.6f, obTopY(g, g.x0 + (g.x1 - g.x0) * 0.6f), g.kind == OB_WIRE);
    } else {
      // 5. Unfinished road work: quick dip + cones / barricade / pothole
      float l1 = rndf(85.0f, 115.0f);
      float dip = rndf(22.0f, 34.0f + 12.0f * hard);
      float yLow = clampf_(cy - dip, -75.0f, 35.0f);
      pushSeg(l1, yLow, TH_WORK);
      float l2 = rndf(90.0f, 125.0f);
      float yUp = clampf_(yLow + dip + rndf(-8.0f, 12.0f), -45.0f, 60.0f);
      pushSeg(l2, yUp, TH_WORK);

      float ox = cx + l1 * 0.45f;
      Ob b = {}; b.kind = rnd(2) ? OB_BARR : OB_CONE;
      b.x0 = ox; b.x1 = ox + (b.kind == OB_BARR ? 22.0f : 16.0f);
      b.y0 = groundY(ox); b.y1 = b.y0;
      addOb(b);

      float hx = cx + l1 + 10.0f;
      Ob h = {}; h.kind = OB_HOLE; h.var = (uint8_t)rnd(2);
      h.x0 = hx; h.x1 = hx + (h.var ? 40.0f : 30.0f);
      h.y0 = groundY(hx); h.y1 = groundY(h.x1);
      addOb(h);

      addFryArc(hx - 16.0f, groundY(hx) + 12.0f, 200.0f, 160.0f, 3, 0.11f);
    }
  }
}

// ---- Scoring & Combo ----
static int metres() { return (int)(px / 20.0f) + bonusMetres; }
static int score() { return metres() + trickScore; }

static void awardTrick(int basePts, const char *name, uint16_t bit, float darkPush = 28.0f) {
  bool fresh = (trickMask & bit) == 0;
  trickMask |= bit;
  if (combo == 0) combo = 1;
  else if (fresh) combo++;
  bankPts += fresh ? basePts : (basePts * 2) / 3;
  bankT = 0.0f;
  pushDark(darkPush + (fresh ? 8.0f : 0.0f));
  say(name, false);
}

static void cashCombo() {
  if (combo <= 0 || bankPts <= 0) { combo = bankPts = 0; trickMask = 0; bankT = 0.0f; return; }
  int gain = bankPts * combo;
  trickScore += gain;
  tricksBanked++;
  if (combo > 1) {
    pushDark(26.0f * (float)(combo > 5 ? 5 : combo));
    char b[28];
    snprintf(b, sizeof b, "%d x%d", bankPts, combo);
    say(b, true);
    for (int s = 0; s < 6 && s < combo + 1; s++) {
      band(s, OPEN_STRING[s] + (s == 1 || s == 2 ? 2 : s == 3 ? 1 : 0), 0.36f, s * 24.0f);
    }
  }
  bankPts = combo = 0;
  trickMask = 0;
  bankT = 0.0f;
}

static void clearCombo() {
  bankPts = combo = 0;
  trickMask = 0;
  bankT = 0.0f;
}

// ---- Audio ----
static void updateWheels() {
  float lev = 0.0f, pit = 1.0f;
  if (st == ST_ROLL) {
    float u = clampf_((v - V_MIN) / (V_MAX - V_MIN), 0.0f, 1.0f);
    lev = 0.05f + 0.14f * u;
    pit = 0.72f + 1.18f * u;
  } else if (st == ST_GRIND) {
    lev = 0.22f;
    pit = (curGrindIdx >= 0 && obs[curGrindIdx].kind == OB_ROOF) ? 1.95f : 2.85f;
  } else if (st == ST_DARK_END) {
    float fade = clampf_(1.0f - endT / 70.0f, 0.0f, 1.0f);
    lev = 0.08f * fade;
    pit = 0.85f;
  }
  if (fabsf(lev - lastWheelLev) > 0.008f || fabsf(pit - lastWheelPitch) > 0.04f) {
    wheels(lev, pit);
    lastWheelLev = lev;
    lastWheelPitch = pit;
  }
}

static void riff() {
  // Grieg's Mountain King riff from v1, tempo tracks speed, quieter so wheels & tricks shine
  static const uint8_t A[32] = {
    47,49,50,52,54,50,54,0,  53,49,53,0,  52,48,52,0,
    47,49,50,52,54,50,54,59, 57,54,50,54, 57,0,0,0
  };
  uint32_t now = audioNow();
  if (st == ST_TUMBLE || st == ST_DARK_END) { riffAt = now + 9600; return; }
  float bpm = 152.0f + clampf_(v - 90.0f, 0.0f, 330.0f) * 0.58f;
  while ((int32_t)(riffAt - now) < 2900) {
    int m = A[riffI & 31], up = (riffI / 32) % 3 == 2 ? 12 : 0, e = riffI & 7;
    if (m) {
      int s = 5;
      while (s && OPEN_STRING[s] > m + up) s--;
      syn::pushAt(riffAt, syn::E_PLUCK, s, (float)(m + up), 0.22f);
    }
    if (riffI >= 32) {
      if (e == 0 || e == 3 || e == 5) syn::pushAt(riffAt, syn::E_DRUM, D_KICK, 0, 0.22f);
      if (e == 2 || e == 6)           syn::pushAt(riffAt, syn::E_DRUM, D_SNARE, 0, 0.14f);
      if (!(e & 1))                   syn::pushAt(riffAt, syn::E_DRUM, D_HAT, 0, 0.10f);
    }
    riffAt += (uint32_t)(48000.0f * 60.0f / bpm);
    riffI++;
  }
}

// ---- Actions: Pop, Land, Tumble ----
static void doPop(float chargeT) {
  float gy, dy, d2;
  groundEval(px, gy, dy, d2);
  float m = (st == ST_GRIND && curGrindIdx >= 0) ? obSlope(obs[curGrindIdx], px) : dy;
  float inv = 1.0f / sqrtf(1.0f + m * m);
  float cosT = inv, sinT = m * inv;
  float frac = clampf_(chargeT / 0.50f, 0.0f, 1.0f);
  float lip = sinT > 0.0f ? (1.0f + 0.42f * sinT) : 1.0f;
  float popV = (158.0f + 98.0f * frac) * lip;

  float baseV = (st == ST_AIR) ? hypotf(vx, vy) : v;
  baseV = clampf_(baseV, V_MIN, V_MAX);
  // Ollie along the ground's normal (-sinT, cosT), keeping forward momentum crisp
  float nx = -sinT * (sinT > 0.0f ? 0.35f : 0.75f);
  vx = clampf_(baseV * cosT + nx * popV, V_MIN + 15.0f, V_MAX);
  vy = baseV * sinT + cosT * popV;
  float mag = hypotf(vx, vy);
  if (mag > V_MAX) { float s = V_MAX / mag; vx *= s; vy *= s; if (vx < V_MIN) vx = V_MIN; }

  st = ST_AIR;
  curGrindIdx = -1;
  airT = 0.0f;
  airMaxClear = 0.0f;
  sloMoT = 0.0f;
  sloMoUsed = false;
  coyoteT = 0.0f;
  jumpBufT = 0.0f;
  crouchT = 0.0f;
  crouching = false;
  poppedThisAir = true;
  trick = TRK_NONE;
  trickT = 0.0f;
  grabbing = false;
  grabCounted = false;
  grabT = 0.0f;
  spinAccum = 0.0f;
  spinsDone = 0;
  assistUsed = 0.0f;
  ang = atan2f(m, 1.0f);
  angVel = 0.0f;
  didPop = true;

  emitDust(px, py, 5, X_PAPER);
  drum(D_TICK, 0.85f);
  drum(D_SNARE, 0.30f);
  rumble(24, 0.7f);
}

static void enterTumble(float impactV) {
  st = ST_TUMBLE;
  tumbleT = 0.0f;
  preTumbleV = clampf_(impactV, V_MIN, V_MAX);
  v = preTumbleV * 0.75f;
  if (v < V_MIN) v = V_MIN;
  clearCombo();
  trick = TRK_NONE;
  grabbing = false;
  sloMoT = 0.0f;
  shake = 0.9f;
  tumblesStarted++;

  // Detach board and send it tumbling forward
  boardX = px + 6.0f;
  boardY = py + 5.0f;
  boardVx = v * 0.95f + 70.0f;
  boardVy = 155.0f;
  boardAng = ang;
  boardAngV = 13.0f;

  say("tumble", true);
  sfx(SFX_CRASH);
  drum(D_KICK, 0.85f);
  rumble(260, 0.9f);
}

static void landOnGround(float gy, float dy, uint8_t theme) {
  py = gy;
  float slopeAng = atan2f(dy, 1.0f);
  float cosT = cosf(slopeAng), sinT = sinf(slopeAng);
  float err = fabsf(wrapPi(ang - slopeAng));

  // Project incoming velocity onto the slope tangent (diving onto a downslope converts fall into speed!)
  float vLand = vx * cosT + vy * sinT * 0.85f;
  vLand = clampf_(vLand, V_MIN, V_MAX);

  // Big air bonus before evaluating landing
  if (airMaxClear > 56.0f && err <= 1.1345f) {
    awardTrick(80, "big air", TB_BIG, 22.0f);
  }

  bool trickActive = (trick != TRK_NONE) || grabbing;
  constexpr float CLEAN_RAD = 28.0f * PI_F / 180.0f;   // 0.4887
  constexpr float SKETCH_RAD = 65.0f * PI_F / 180.0f;  // 1.1345

  if (err > SKETCH_RAD) {
    enterTumble(vLand);
    return;
  }

  st = ST_ROLL;
  sloMoT = 0.0f;
  ang = slopeAng;
  angVel = 0.0f;
  trick = TRK_NONE;
  grabbing = false;
  grabCounted = false;
  poppedThisAir = false;
  coyoteT = 0.10f;
  landT = 0.16f;

  if (err <= CLEAN_RAD && !trickActive) {
    if (airT >= 0.22f) {
      v = clampf_(vLand * 1.12f, V_MIN, V_MAX);
      cleanLands++;
      pushDark(airT > 0.55f ? 46.0f : 32.0f);
      if (airT > 0.42f || spinsDone > 0) say("clean", true);
      emitDust(px, py, theme == TH_SNOW ? 10 : 6, theme == TH_SNOW ? X_WHITE : X_PAPER);
      drum(D_KICK, 0.72f);
      // Warm cheer triad
      band(3, 64, 0.32f, 0.0f);
      band(4, 68, 0.32f, 18.0f);
      band(5, 71, 0.36f, 36.0f);
    } else {
      v = vLand;
      drum(D_KICK, 0.40f);
    }
  } else {
    // Sketchy landing (or trick still running at touchdown)
    v = clampf_(vLand * 0.85f, V_MIN, V_MAX);
    wobbleT = 0.48f;
    sketchyLands++;
    if (combo > 0) {
      bankPts = (bankPts + 1) / 2;
      if (combo > 1) combo = (combo + 1) / 2;
    }
    say("sketchy", true);
    emitDust(px, py, 6, X_K4);
    drum(D_KICK, 0.62f);
    drum(D_SNARE, 0.36f, 16.0f);
  }

  bankT = 0.0f;
  if (jumpBufT > 0.0f) {
    doPop(bufCrouch);
  }
}

// ---- Lifecycle: begin() ----
static void begin() {
  segHead = segCount = 0;
  for (int i = 0; i < MAX_OB; i++) obs[i].active = false;
  for (int i = 0; i < MAX_FRY; i++) fries[i].active = false;
  for (int i = 0; i < MAX_PIG; i++) pigs[i].active = false;
  for (int i = 0; i < MAX_PT; i++) pts[i].active = false;
  for (int i = 0; i < MAX_TRAIL; i++) trail[i].valid = false;
  trailHead = 0;
  for (int i = 0; i < MAX_TAG; i++) { tags[i].s[0] = 0; tags[i].t = 9.0f; tags[i].seed = 0; }
  tagSeq = 0;

  botSkill = (int)rnd(3);

  // Welcoming opening sequence: flat roll -> gentle downhill ("hold A downhill") -> upslope ("let go at the top") -> fry arc
  pushSeg(360.0f, 0.0f, TH_ROAD);      // -200 .. +160 flat start
  pushSeg(175.0f, -36.0f, TH_ROAD);    // +160 .. +335 first downhill pump
  pushSeg(165.0f, 6.0f, TH_ROAD);      // +335 .. +500 first kicker crest
  pushSeg(180.0f, -34.0f, TH_ROAD);    // +500 .. +680 smooth landing slope

  st = ST_ROLL;
  px = 0.0f;
  py = groundY(px);
  v = 148.0f;
  vx = v;
  vy = 0.0f;
  ang = 0.0f;
  angVel = 0.0f;
  spinAccum = 0.0f;
  assistUsed = 0.0f;
  crouchT = coyoteT = jumpBufT = bufCrouch = 0.0f;
  airT = airMaxClear = sloMoT = tumbleT = preTumbleV = wobbleT = landT = 0.0f;
  grabT = trickT = 0.0f;
  trick = TRK_NONE;
  grabbing = grabCounted = sloMoUsed = crouching = prevA = poppedThisAir = false;
  spinsDone = 0;
  curGrindIdx = -1;
  grindDistAcc = 0.0f;

  skScreenX = 82.0f;
  camX = px - skScreenX;
  camY = py;
  shake = 0.0f;

  t = 0.0f;
  darkX = -320.0f;
  avgSpeed = 135.0f;
  shown = 0.0f;
  trickScore = bonusMetres = bankPts = combo = fryStreak = 0;
  trickMask = 0;
  bankT = fryStreakT = 0.0f;
  endT = 0;

  didPump = didPop = didSpin = false;
  tipCool = 0.0f;
  tumblesStarted = tumblesRecovered = cleanLands = sketchyLands = tricksBanked = friesGot = 0;

  // Opening fries over first crest & second roller
  addFryArc(480.0f, 14.0f, 195.0f, 155.0f, 4, 0.11f);
  addPigeon(125.0f, 0.0f, false);
  genAhead();

  riffAt = audioNow() + 24000;
  riffI = 0;
  lastKerb = 0;
  lastWheelLev = -1.0f;
  lastWheelPitch = -1.0f;
  setTone(T_AMP);
  liveKeys(nullptr);
  updateWheels();
}

// ---- Camera update (smooth with dead zone, never loses skater) ----
static void updateCamera() {
  float curV = (st == ST_AIR) ? hypotf(vx, vy) : v;
  float u = clampf_((curV - 80.0f) / 300.0f, 0.0f, 1.0f);
  float targetSX = 90.0f - u * 40.0f;     // 90 px at low speed -> 50 px at high speed (more lookahead!)
  skScreenX += (targetSX - skScreenX) * 0.10f;
  skScreenX = clampf_(skScreenX, 50.0f, 90.0f);
  camX = px - skScreenX;

  // Height follow with dead zone: look gently ahead at upcoming hill + track skater in air
  float aheadY = groundY(px + 55.0f);
  float desiredY = (st == ST_AIR) ? (py * 0.72f + aheadY * 0.28f) : (py * 0.65f + aheadY * 0.35f);
  float diff = desiredY - camY;
  if (fabsf(diff) > 8.0f) {
    float pull = (diff > 0 ? diff - 8.0f : diff + 8.0f);
    camY += pull * 0.16f;
  }
  // Hard invariant: keep skater screen Y = BASE_SY - (py - camY) strictly in [42, 114]
  // => camY - py in [42 - BASE_SY, 114 - BASE_SY] = [-56, +16]
  float minCamY = py + (42.0f - (float)BASE_SY);
  float maxCamY = py + (114.0f - (float)BASE_SY);
  camY = clampf_(camY, minCamY, maxCamY);
}

// ---- Fixed 50 Hz Simulation Tick ----
static void tick(const Input &in) {
  t += DT;
  if (shake > 0.0f) { shake -= DT * 2.4f; if (shake < 0.0f) shake = 0.0f; }
  if (wobbleT > 0.0f) { wobbleT -= DT; if (wobbleT < 0.0f) wobbleT = 0.0f; }
  if (landT > 0.0f) { landT -= DT; if (landT < 0.0f) landT = 0.0f; }
  if (jumpBufT > 0.0f) { jumpBufT -= DT; if (jumpBufT < 0.0f) jumpBufT = 0.0f; }
  if (fryStreakT > 0.0f) { fryStreakT -= DT; if (fryStreakT <= 0.0f) fryStreak = 0; }
  if (tipCool > 0.0f) tipCool -= DT;

  shown += (score() - shown) * 0.22f;
  for (int i = 0; i < MAX_TAG; i++) if (tags[i].t < 2.0f) tags[i].t += DT;

  // Update particles
  for (int i = 0; i < MAX_PT; i++) {
    if (!pts[i].active) continue;
    pts[i].t += DT;
    if (pts[i].t >= pts[i].life) { pts[i].active = false; continue; }
    pts[i].vy -= GRAV * 0.55f * DT;
    pts[i].x += pts[i].vx * DT;
    pts[i].y += pts[i].vy * DT;
  }

  // Update flying props (cones, carts, barricades)
  for (int i = 0; i < MAX_OB; i++) {
    Ob &o = obs[i];
    if (!o.active || !o.flying) continue;
    o.vy -= GRAV * 0.9f * DT;
    o.x0 += o.vx * DT;
    o.x1 += o.vx * DT;
    o.y0 += o.vy * DT;
    o.ang += o.angV * DT;
    float gy = groundY(o.x0);
    if (o.y0 < gy) {
      o.y0 = gy;
      o.vy = fabsf(o.vy) * 0.42f;
      o.vx *= 0.78f;
      o.angV *= 0.72f;
      if (o.vy < 20.0f) { o.vy = 0.0f; o.vx *= 0.85f; }
    }
  }

  // Update pigeons
  for (int i = 0; i < MAX_PIG; i++) {
    Pigeon &p = pigs[i];
    if (!p.active) continue;
    p.animT += DT;
    if (!p.scared) {
      float dx = p.x - px, dy = p.y - py;
      if (dx * dx + dy * dy < 58.0f * 58.0f) {
        p.scared = true;
        p.vx = rndf(45.0f, 115.0f) * (rnd(3) ? 1.0f : -0.6f);
        p.vy = rndf(85.0f, 135.0f);
      }
    } else {
      p.x += p.vx * DT;
      p.y += p.vy * DT;
      p.vy += 28.0f * DT;
    }
  }

  riff();

  // ---- Lights-out ending coast ----
  if (st == ST_DARK_END) {
    endT++;
    float gy, dy, d2;
    groundEval(px, gy, dy, d2);
    float cosT = 1.0f / sqrtf(1.0f + dy * dy);
    v = clampf_(v * 0.985f, V_MIN, V_MAX);
    px += v * cosT * DT;
    py = groundY(px);
    ang = groundAng(px);
    darkX = px + 60.0f;
    genAhead();
    updateCamera();
    updateWheels();
    return;
  }

  bool aHeld = in.held[K_A];
  bool aRel = (prevA && !aHeld) || (in.hit[K_A] && !aHeld);
  prevA = aHeld;

  // Time scale for brief slow-mo at apex of huge airs
  float dt = DT;
  if (st == ST_AIR && sloMoT > 0.0f) {
    if (aHeld) {
      sloMoT = 0.0f;    // diving cancels slow-mo immediately
    } else {
      sloMoT -= DT;
      if (sloMoT < 0.0f) sloMoT = 0.0f;
      dt = DT * 0.45f;
    }
  }

  float prevPx = px;
  float prevPy = py;

  // ---- State Machine ----
  if (st == ST_TUMBLE) {
    tumbleT += DT;
    float gy, dy, d2;
    groundEval(px, gy, dy, d2);
    float cosT = 1.0f / sqrtf(1.0f + dy * dy);
    float targetV = clampf_(preTumbleV * 0.45f, V_MIN, V_MAX);
    v += (targetV - v) * 0.08f;
    v = clampf_(v, V_MIN, V_MAX);
    px += v * cosT * DT;
    py = groundY(px);
    ang -= 9.5f * DT;

    // Detached board arc
    boardVy -= GRAV * 0.95f * DT;
    boardX += boardVx * DT;
    boardY += boardVy * DT;
    boardAng += boardAngV * DT;
    float bgy = groundY(boardX);
    if (boardY < bgy) {
      boardY = bgy;
      boardVy = fabsf(boardVy) * 0.35f;
      boardVx *= 0.80f;
      boardAngV *= 0.65f;
    }

    if (tumbleT >= 0.90f) {
      st = ST_ROLL;
      v = clampf_(preTumbleV * 0.45f, V_MIN, V_MAX);
      py = groundY(px);
      ang = groundAng(px);
      angVel = 0.0f;
      wobbleT = 0.35f;
      coyoteT = 0.10f;
      tumblesRecovered++;
    }
  } else if (st == ST_ROLL) {
    float gy, dy, d2;
    uint8_t theme = TH_ROAD;
    groundEval(px, gy, dy, d2, &theme);
    float inv = 1.0f / sqrtf(1.0f + dy * dy);
    float cosT = inv, sinT = dy * inv;
    ang = atan2f(dy, 1.0f);
    angVel = 0.0f;
    coyoteT = 0.10f;

    if (aHeld) {
      crouching = true;
      crouchT = clampf_(crouchT + DT, 0.0f, 0.50f);
      if (sinT < -0.08f) didPump = true;
    } else {
      crouching = false;
    }

    if (aRel) {
      doPop(crouchT > 0.0f ? crouchT : DT);
    } else {
      // Gravity along slope + pump downhill (gravity x1.9 going down) + light rolling friction
      bool pumping = crouching && sinT < -0.02f;
      float gravEff = pumping ? (GRAV * 1.9f) : GRAV;
      float fric = pumping ? 0.035f : 0.14f;
      float push = (!crouching && v < 104.0f) ? 30.0f : 0.0f;
      float aTang = -gravEff * sinT - fric * v + push;
      v = clampf_(v + aTang * DT, V_MIN, V_MAX);

      // Natural launch when ground falls away faster than gravity can follow: v^2 * kappa > g * cos
      float kappa = -d2 * inv * inv * inv;
      if (kappa > 0.0022f && v * v * kappa > gravEff * cosT) {
        st = ST_AIR;
        vx = clampf_(v * cosT, V_MIN, V_MAX);
        vy = v * sinT;
        float mag = hypotf(vx, vy);
        if (mag > V_MAX) { float s = V_MAX / mag; vx *= s; vy *= s; }
        airT = 0.0f;
        airMaxClear = 0.0f;
        sloMoT = 0.0f;
        sloMoUsed = false;
        poppedThisAir = false;
        trick = TRK_NONE;
        grabbing = false;
        grabCounted = false;
        spinAccum = 0.0f;
        spinsDone = 0;
        assistUsed = 0.0f;
        px += vx * DT;
        py = py + vy * DT;
        float ngy = groundY(px);
        if (py < ngy + 0.5f) py = ngy + 0.5f;
      } else {
        px += v * cosT * DT;
        py = groundY(px);
        ang = groundAng(px);
        vx = v * cosT;
        vy = v * sinT;
        if (theme == TH_SNOW && v > 150.0f && rnd(3) == 0) emitDust(px - 6.0f, py, 1, X_WHITE);
      }

      // Concrete expansion joint ticks
      int k = (int)(px / 48.0f);
      if (k != lastKerb && st == ST_ROLL) {
        lastKerb = k;
        if (theme == TH_ROAD) drum(D_TICK, 0.12f);
      }

      // Bank combo after 0.7 s on ground
      if (combo > 0 && st == ST_ROLL) {
        bankT += DT;
        if (bankT >= 0.70f) cashCombo();
      }
    }
  } else if (st == ST_GRIND) {
    if (curGrindIdx < 0 || !obs[curGrindIdx].active) {
      st = ST_AIR;
      vx = clampf_(v, V_MIN, V_MAX);
      vy = 25.0f;
    } else {
      Ob &o = obs[curGrindIdx];
      coyoteT = 0.10f;
      if (aHeld) {
        crouching = true;
        crouchT = clampf_(crouchT + DT, 0.0f, 0.50f);
      } else {
        crouching = false;
      }

      if (aRel) {
        doPop(crouchT > 0.0f ? crouchT : 0.14f);
      } else {
        float m = obSlope(o, px);
        float cosR = 1.0f / sqrtf(1.0f + m * m);
        float sinR = m * cosR;
        v = clampf_(v, 95.0f, V_MAX);       // keep speed cleanly on rails/roofs/wires
        float dx = v * cosR * DT;
        px += dx;
        py = obTopY(o, px);
        ang = atan2f(m, 1.0f);
        angVel = 0.0f;
        vx = v * cosR;
        vy = v * sinR;

        // Score per metre while grinding + hold darkness back
        grindDistAcc += dx;
        if (grindDistAcc >= 20.0f) {
          int dm = (int)(grindDistAcc / 20.0f);
          grindDistAcc -= dm * 20.0f;
          bankPts += dm * 18;
          bankT = 0.0f;
        }
        darkX -= dx * 0.25f;
        if (px - darkX > MAX_LEAD) darkX = px - MAX_LEAD;

        if (o.kind != OB_ROOF && rnd(2) == 0) emitSpark(px - 4.0f, py);

        // Slide off end of rail/roof/wire smoothly into AIR
        if (px >= o.x1) {
          st = ST_AIR;
          curGrindIdx = -1;
          vx = clampf_(v * cosR, V_MIN, V_MAX);
          vy = v * sinR + 35.0f;
          airT = 0.0f;
          airMaxClear = 0.0f;
          sloMoT = 0.0f;
          sloMoUsed = false;
          poppedThisAir = false;
          coyoteT = 0.10f;
          spinAccum = 0.0f;
          spinsDone = 0;
          assistUsed = 0.0f;
        }
      }
    }
  } else if (st == ST_AIR) {
    airT += dt;
    if (coyoteT > 0.0f) coyoteT -= DT;

    // Coyote pop if we rolled off a crest/rail naturally and released A within 0.10 s
    if (aRel && coyoteT > 0.0f && !poppedThisAir) {
      doPop(crouchT > 0.0f ? crouchT : 0.08f);
    } else {
      if (aRel) {
        jumpBufT = 0.12f;
        bufCrouch = crouchT > 0.05f ? crouchT : 0.05f;
      }
      if (aHeld) crouchT = clampf_(crouchT + DT * 0.8f, 0.0f, 0.50f);

      // Gravity: floaty near apex (x0.75 when |vy| small), x1.6 when tucked (A held)
      float gAir = GRAV;
      if (aHeld) gAir = GRAV * 1.6f;
      else if (fabsf(vy) < 82.0f) gAir = GRAV * 0.75f;

      vy -= gAir * dt;
      // Keep speed energy-sane within [V_MIN, V_MAX]
      vx = clampf_(vx, V_MIN, V_MAX);
      float mag = hypotf(vx, vy);
      if (mag > V_MAX) {
        float s = V_MAX / mag;
        vx *= s;
        vy *= s;
        if (vx < V_MIN) vx = V_MIN;
      }

      px += vx * dt;
      py += vy * dt;

      // Track peak height above ground for big-air slow-mo
      float gy, dy, d2;
      uint8_t theme = TH_ROAD;
      groundEval(px, gy, dy, d2, &theme);
      float clear = py - gy;
      if (clear > airMaxClear) airMaxClear = clear;
      if (!sloMoUsed && !aHeld && clear > 52.0f && fabsf(vy) < 62.0f && airT > 0.22f) {
        sloMoUsed = true;
        sloMoT = 0.46f;
      }

      // Spin with LEFT / RIGHT (real angular velocity, faster when tucking A)
      float sMul = aHeld ? 1.40f : 1.0f;
      float maxSpin = 12.6f * sMul;
      float spinAcc = 52.0f * sMul;
      if (in.held[K_LEFT]) {
        angVel += spinAcc * dt;
        didSpin = true;
      } else if (in.held[K_RIGHT]) {
        angVel -= spinAcc * dt;
        didSpin = true;
      } else {
        // Damp angular velocity smoothly when released
        angVel *= powf(0.012f, dt);
        if (fabsf(angVel) < 0.05f) angVel = 0.0f;
      }
      angVel = clampf_(angVel, -maxSpin, maxSpin);
      float dAng = angVel * dt;
      ang += dAng;
      spinAccum += dAng;

      // Count full 360s
      float absSpin = fabsf(spinAccum);
      int targetSpins = (int)((absSpin + 0.62f) / (2.0f * PI_F));
      if (absSpin >= 5.55f && targetSpins > spinsDone) {
        spinsDone = targetSpins;
        const char *sn = spinsDone == 1 ? (spinAccum > 0 ? "backflip" : "frontflip")
                       : spinsDone == 2 ? "720" : "1080";
        awardTrick(125 * spinsDone, sn, TB_SPIN, 56.0f);
        drum(D_TICK, 0.7f);
      }

      // Air tricks: UP = kickflip, DOWN = shove-it, B = grab (held)
      if (trick == TRK_NONE && !grabbing) {
        if (in.hit[K_UP]) {
          trick = TRK_KICK;
          trickT = 0.0f;
          drum(D_HAT, 0.6f);
        } else if (in.hit[K_DOWN]) {
          trick = TRK_SHOVE;
          trickT = 0.0f;
          drum(D_HAT, 0.6f);
        }
      }
      if (trick != TRK_NONE) {
        trickT += dt / 0.30f;
        if (trickT >= 1.0f) {
          if (trick == TRK_KICK) awardTrick(95, "kickflip", TB_KICK, 44.0f);
          else                   awardTrick(90, "shove-it", TB_SHOVE, 42.0f);
          trick = TRK_NONE;
          trickT = 0.0f;
          drum(D_TICK, 0.65f);
        }
      }
      if (in.held[K_B] && trick == TRK_NONE) {
        if (!grabbing) { grabbing = true; grabT = 0.0f; grabCounted = false; }
        grabT += dt;
        if (grabT >= 0.24f && !grabCounted) {
          grabCounted = true;
          awardTrick(80, "grab", TB_GRAB, 40.0f);
        }
      } else if (grabbing) {
        if (grabT >= 0.45f) { bankPts += 40; say("melon", false); }
        grabbing = false;
        grabT = 0.0f;
      }

      // Auto-level landing assist: in last 0.25 s before touchdown, turn board up to 40 deg toward slope
      if (vy < 0.0f && clear > 0.0f && !in.held[K_LEFT] && !in.held[K_RIGHT]) {
        float vd = -vy;
        float tLand = (-vd + sqrtf(vd * vd + 2.0f * gAir * clear)) / gAir;
        if (tLand <= 0.25f) {
          float landSlopeAng = groundAng(px + vx * tLand);
          float diff = wrapPi(landSlopeAng - ang);
          constexpr float MAX_ASSIST = 40.0f * PI_F / 180.0f;
          float rem = MAX_ASSIST - assistUsed;
          if (rem > 0.0f) {
            float maxStep = (MAX_ASSIST / 0.16f) * dt;
            float lim = rem < maxStep ? rem : maxStep;
            float step = clampf_(diff, -lim, lim);
            ang += step;
            assistUsed += fabsf(step);
            angVel *= 0.65f;
          }
        }
      }

      // Check automatic grind catch on rails, roofs, wires (land from above)
      bool caughtGrind = false;
      if (vy <= 30.0f && airT > 0.06f) {
        for (int i = 0; i < MAX_OB; i++) {
          Ob &o = obs[i];
          if (!o.active || (o.kind != OB_RAIL && o.kind != OB_ROOF && o.kind != OB_WIRE)) continue;
          if (px >= o.x0 - 4.0f && px <= o.x1 - 4.0f) {
            float ry = obTopY(o, px);
            float prevRy = obTopY(o, prevPx);
            if (prevPy >= prevRy - 6.0f && py <= ry + 5.0f && py >= ry - 11.0f) {
              st = ST_GRIND;
              curGrindIdx = i;
              py = ry;
              v = clampf_(vx, 100.0f, V_MAX);
              ang = atan2f(obSlope(o, px), 1.0f);
              angVel = 0.0f;
              trick = TRK_NONE;
              grabbing = false;
              sloMoT = 0.0f;
              grindDistAcc = 0.0f;
              if (!o.used) {
                o.used = true;
                if (o.kind == OB_RAIL)      awardTrick(95, "50-50", TB_RAIL, 34.0f);
                else if (o.kind == OB_ROOF) awardTrick(105, "roof", TB_ROOF, 36.0f);
                else                        awardTrick(115, "wire", TB_WIRE, 38.0f);
              }
              drum(D_SNARE, 0.45f);
              rumble(35, 0.8f);
              caughtGrind = true;
              break;
            }
          }
        }
      }

      // Check ground touchdown
      if (!caughtGrind) {
        groundEval(px, gy, dy, d2, &theme);
        if (py <= gy) {
          landOnGround(gy, dy, theme);
        }
      }
    }
  }

  // ---- World Prop Collisions (potholes, cones, carts, barricades) ----
  if (st != ST_TUMBLE && st != ST_DARK_END) {
    for (int i = 0; i < MAX_OB; i++) {
      Ob &o = obs[i];
      if (!o.active || o.flying) continue;
      if (o.kind == OB_HOLE) {
        if (!o.used) {
          if (st == ST_ROLL && px >= o.x0 + 4.0f && px <= o.x1 - 4.0f) {
            // Rolling through a pothole: -20% speed and small upward bump (never a crash!)
            o.used = true;
            v = clampf_(v * 0.80f, V_MIN, V_MAX);
            st = ST_AIR;
            vx = clampf_(v * cosf(ang), V_MIN, V_MAX);
            vy = 92.0f;
            airT = 0.0f;
            airMaxClear = 0.0f;
            poppedThisAir = true;
            assistUsed = 0.0f;
            shake = 0.35f;
            say("pothole", true);
            drum(D_KICK, 0.65f);
            drum(D_TICK, 0.55f, 16.0f);
          } else if (px > o.x1 + 2.0f && prevPx <= o.x1 + 2.0f) {
            // Cleared the pothole in air or on a grind!
            o.used = true;
            if (st == ST_AIR || st == ST_GRIND) {
              awardTrick(75, "gap", TB_GAP, 26.0f);
            }
          }
        }
      } else if (o.kind == OB_CONE || o.kind == OB_CART || o.kind == OB_BARR) {
        if (!o.used) {
          float oxMid = 0.5f * (o.x0 + o.x1);
          float hProp = o.kind == OB_CART ? 21.0f : 15.0f;
          if (fabsf(px - oxMid) < (o.x1 - o.x0) * 0.5f + 7.0f && py < o.y0 + hProp) {
            // Send cone / cart / barricade flying with a clatter (-10% speed)
            o.used = true;
            o.flying = true;
            float curV = (st == ST_AIR) ? vx : v;
            o.vx = curV * 1.45f + 95.0f;
            o.vy = rndf(135.0f, 195.0f);
            o.angV = rndf(-14.0f, -8.0f);
            if (st == ST_ROLL || st == ST_GRIND) v = clampf_(v * 0.90f, V_MIN, V_MAX);
            else vx = clampf_(vx * 0.90f, V_MIN, V_MAX);
            shake = 0.25f;
            drum(D_TICK, 0.72f);
            drum(D_SNARE, 0.42f, 24.0f);
            drum(D_TICK, 0.52f, 52.0f);
          }
        }
      }
    }
  }

  // ---- French Fry Collection ----
  static const uint8_t PENTA[10] = { 64, 67, 69, 71, 74, 76, 79, 81, 83, 86 };
  for (int i = 0; i < MAX_FRY; i++) {
    Fry &f = fries[i];
    if (!f.active) continue;
    float dx = f.x - px, dy = f.y - (py + 16.0f);
    if (dx * dx + dy * dy <= 17.0f * 17.0f) {
      f.active = false;
      friesGot++;
      bonusMetres += 12;
      pushDark(24.0f);
      int note = PENTA[fryStreak < 10 ? fryStreak : 9];
      fryStreak++;
      fryStreakT = 2.6f;
      pluck(5, (float)note, 0.48f);
      emitDust(f.x, f.y, 4, X_SPOT);
    }
  }

  // ---- Advance the Darkness Front ("the lights") ----
  float instVx = (st == ST_AIR) ? vx : v * cosf(ang);
  avgSpeed += (instVx - avgSpeed) * 0.30f * DT;
  avgSpeed = clampf_(avgSpeed, 85.0f, 360.0f);

  // Starts at 62% of the player's average speed and rises slowly over time; going fast always outruns it
  float ramp = 0.0f;
  if (t <= 68.0f)       ramp = 2.05f * t;
  else if (t <= 190.0f) ramp = 139.4f + 0.58f * (t - 68.0f);
  else                  ramp = 210.16f + 3.20f * (t - 190.0f);
  float darkV = 0.62f * avgSpeed + ramp;
  darkX += darkV * dt;
  if (px - darkX > MAX_LEAD) darkX = px - MAX_LEAD;

  if (darkX >= px) {
    // Caught by the dark: bank any earned tricks, coast a moment in the dark, then lights out
    if (st != ST_TUMBLE) cashCombo();
    st = ST_DARK_END;
    endT = 0;
    v = clampf_((st == ST_AIR) ? vx : v, V_MIN, V_MAX);
    py = groundY(px);
    damp(-1);
    for (int s = 0; s < 4; s++) band(s, OPEN_STRING[s] - 2 + (s == 1 ? 2 : 0), 0.35f, s * 55.0f);
  }

  // Record wheel trail
  trail[trailHead] = { px - 6.0f * cosf(ang), py + 2.0f, st != ST_TUMBLE };
  trailHead = (trailHead + 1) % MAX_TRAIL;

  genAhead();
  updateCamera();
  updateWheels();
}

// ---- Drawing (photocopied night, rotated skater & board, < 6 ms on ESP32-S3) ----
static inline int toSX(float wx) { return (int)(wx - camX + 0.5f); }
static inline int toSY(float wy) { return (int)((float)BASE_SY - (wy - camY) + 0.5f); }
static inline int shakeY() { return shake > 0.0f ? (int)(sinf(t * 92.0f) * 3.0f * shake) : 0; }

static inline Box lampsBox() { return { 8, 7, 79, 17 }; }

static Box scoreBox() {
  char buf[24];
  snprintf(buf, sizeof buf, "%d", (int)(shown + 0.5f));
  int sw = typeW(HEAD, buf);
  Box b = { W - 6 - sw, 0, W - 6, 22 };
  if (combo > 0 && bankPts > 0) {
    if (combo > 1) snprintf(buf, sizeof buf, "%d x%d", bankPts, combo);
    else           snprintf(buf, sizeof buf, "%d", bankPts);
    int cw = typeW(TYPE, buf);
    int cx0 = W - 6 - cw;
    if (cx0 < b.x0) b.x0 = cx0;
    b.y1 = 36;
  }
  return b;
}

static Box skaterBox() {
  int skX = toSX(px), skY = toSY(py) + shakeY();
  if (st == ST_AIR || st == ST_TUMBLE) return { skX - 24, skY - 44, skX + 24, skY + 11 };
  return { skX - 20, skY - 43, skX + 20, skY + 5 };
}

static void tagLayout(Box out[MAX_TAG], bool vis[MAX_TAG]) {
  vis[0] = vis[1] = false;
  if (st == ST_DARK_END && endT > 26) return;
  Box sk = skaterBox(), sc = scoreBox(), lp = lampsBox();
  int w[MAX_TAG] = {};
  bool act[MAX_TAG] = {};
  for (int i = 0; i < MAX_TAG; i++) {
    act[i] = tags[i].t < TAG_LIFE && tags[i].s[0] != 0;
    if (act[i]) w[i] = typeW(TYPE, tags[i].s) + 10;
  }
  // Fixed top-left under the six lamps (x=6, first line y=26, second line y=41).
  // If the skater flies up into that corner, move the stack under the score on the right (or hide if blocked).
  bool leftBlocked = false;
  Box leftB[MAX_TAG];
  int row = 0;
  for (int i = 0; i < MAX_TAG; i++) {
    if (!act[i]) continue;
    int y = 26 + row * 15;
    row++;
    leftB[i] = { 6, y, 6 + w[i], y + 14 };
    if (boxHit(leftB[i], sk) || boxHit(leftB[i], sc) || boxHit(leftB[i], lp)) leftBlocked = true;
  }
  if (!leftBlocked) {
    for (int i = 0; i < MAX_TAG; i++) if (act[i]) { out[i] = leftB[i]; vis[i] = true; }
    return;
  }
  row = 0;
  for (int i = 0; i < MAX_TAG; i++) {
    if (!act[i]) continue;
    int y = 38 + row * 15;
    row++;
    int x = W - 6 - w[i];
    if (x < 4) x = 4;
    Box rb = { x, y, x + w[i], y + 14 };
    if (!boxHit(rb, sk) && !boxHit(rb, sc) && !boxHit(rb, lp)) {
      out[i] = rb;
      vis[i] = true;
    }
  }
}

static void draw(GFXcanvas16 &c) {
  Inks in = INKS_EMBER;
  char buf[24];
  int sh = shakeY();

  // 1. Night sky + halftone horizon + moon + parallax stars
  c.fillRect(0, 0, W, H, in[X_INK]);
  int horiz = clampf_((float)(BASE_SY - (int)((0.0f - camY) * 0.25f) - 18), 34.0f, 92.0f);
  for (int i = 0; i < 24; i++) {
    uint32_t q = hash2(i, 5);
    int sx = (int)((q % 251) - ((int)(camX * 0.03f) % 251) + 251) % 251;
    int sy = (int)((q >> 9) % 58);
    if (sx < W && sy < horiz) dot(c, sx, sy, in[X_K4], 12 + (int)((q >> 20) % 16));
  }
  if (horiz > 20) {
    shade(c, 0, horiz - 22, W, 16, in[X_S1], 0.20f);
    shade(c, 0, horiz - 6, W, 18, in[X_S1], 0.42f);
  }
  int moonX = 152 - ((int)(camX * 0.0035f) % 85);
  print(c, A_MOON, moonX, 8, in);

  // 2. Parallax suburb strip (houses, water tower, strip mall, and the one tree with "the woods")
  int streetY = horiz - 28;
  int stOff = ((int)(camX * 0.28f) % A_STREET.w + A_STREET.w) % A_STREET.w;
  print(c, A_STREET, -stOff, streetY, in);
  if (stOff > A_STREET.w - W) print(c, A_STREET, A_STREET.w - stOff, streetY, in);

  // Background power lines + poles (0.55x parallax)
  {
    float s = camX * 0.55f;
    int wireY = streetY + 12;
    if (wireY > 14 && wireY < H - 20) {
      c.fillRect(0, wireY, W, 1, in[X_K2]);
      c.fillRect(0, wireY + 5, W, 1, in[X_K2]);
      int pole = 220 - (((int)s % 220) + 220) % 220;
      if (pole >= -8 && pole < W + 8) {
        c.fillRect(pole - 1, wireY - 4, 2, 48, in[X_K2]);
        c.fillRect(pole - 6, wireY - 1, 13, 2, in[X_K2]);
      }
    }
  }

  // 3. Precompute ground height column-by-column (fast O(W) single-cursor scan)
  int gSy[W];
  uint8_t gTh[W];
  groundYRow(camX, gSy, gTh, sh);

  // World street lamps behind the kerb (go dark as darkness front passes!)
  int lampStep = 175;
  int firstLamp = ((int)floorf((camX - 40.0f) / lampStep)) * lampStep;
  for (int lx = firstLamp; lx < (int)(camX + W + 40); lx += lampStep) {
    int sx = toSX((float)lx);
    if (sx < -16 || sx > W + 16) continue;
    int sy = toSY(groundY((float)lx)) + sh;
    bool lit = (float)lx > darkX && st != ST_DARK_END;
    int topY = sy - 34;
    if (topY < H) {
      c.fillRect(sx, topY < 0 ? 0 : topY, 2, (sy > H ? H : sy) - (topY < 0 ? 0 : topY), in[X_K2]);
      c.fillRect(sx - 1, topY, 6, 2, in[X_K3]);
      if (lit && topY >= 0) {
        c.fillRect(sx + 2, topY + 2, 3, 2, in[X_WHITE]);
        // Soft halftone cone of lamp light
        shade(c, sx - 10, topY + 4, 24, 28, in[X_S1], 0.16f);
      }
    }
  }

  // 4. Elevated garage roofs / loading docks / rails / wires (drawn behind/onto ground)
  for (int i = 0; i < MAX_OB; i++) {
    const Ob &o = obs[i];
    if (!o.active) continue;
    if (o.kind == OB_ROOF) {
      int x0 = toSX(o.x0), x1 = toSX(o.x1);
      if (x1 < 0 || x0 >= W) continue;
      int cx0 = x0 < 0 ? 0 : x0, cx1 = x1 >= W ? W - 1 : x1;
      int ry = toSY(o.y0) + sh;
      for (int x = cx0; x <= cx1; x++) {
        int bot = gSy[x];
        if (ry < bot) {
          int yTop = ry < 0 ? 0 : ry;
          c.fillRect(x, yTop, 1, bot - yTop, in[X_K1]);
          if (yTop < H - 2) { c.drawPixel(x, yTop, in[X_PAPER]); c.drawPixel(x, yTop + 1, in[X_SPOT]); }
        }
      }
      // Garage door slats for suburb character
      if (x0 + 16 < W && x1 - 16 > 0 && ry + 8 < H) {
        int dx0 = (x0 + 14) < 0 ? 0 : x0 + 14;
        int dx1 = (x1 - 14) >= W ? W - 1 : x1 - 14;
        if (dx1 > dx0 + 8) {
          for (int dy = 7; dy < 20; dy += 4) {
            if (ry + dy >= 0 && ry + dy < H) c.fillRect(dx0, ry + dy, dx1 - dx0, 1, in[X_K2]);
          }
        }
      }
    } else if (o.kind == OB_RAIL) {
      int x0 = toSX(o.x0), x1 = toSX(o.x1);
      if (x1 < 0 || x0 >= W) continue;
      int ry0 = toSY(o.y0) + sh, ry1 = toSY(o.y1) + sh;
      // Vertical posts down to ground
      for (int k = 0; k < 3; k++) {
        int px_ = x0 + (x1 - x0) * (k == 0 ? 1 : k == 1 ? 5 : 9) / 10;
        if (px_ >= 0 && px_ < W) {
          int top = ry0 + (ry1 - ry0) * (px_ - x0) / (x1 > x0 ? x1 - x0 : 1);
          int bot = gSy[px_];
          if (top < bot) c.fillRect(px_, top < 0 ? 0 : top, 2, bot - (top < 0 ? 0 : top), in[X_K3]);
        }
      }
      c.drawLine(x0, ry0, x1, ry1, in[X_WHITE]);
      c.drawLine(x0, ry0 + 1, x1, ry1 + 1, in[X_K4]);
    } else if (o.kind == OB_WIRE) {
      int x0 = toSX(o.x0), x1 = toSX(o.x1);
      if (x1 < -4 || x0 >= W + 4) continue;
      // Two poles at ends
      for (int end = 0; end < 2; end++) {
        int ex = end ? x1 : x0;
        int ey = toSY(end ? o.y1 : o.y0) + sh;
        if (ex >= 0 && ex < W && ey < gSy[ex]) {
          c.fillRect(ex - 1, ey < 0 ? 0 : ey, 2, gSy[ex] - (ey < 0 ? 0 : ey), in[X_K2]);
        }
      }
      // Sagging wire curve
      int prevX = x0, prevY = toSY(obTopY(o, o.x0)) + sh;
      for (int s = 1; s <= 12; s++) {
        float wx = o.x0 + (o.x1 - o.x0) * (s / 12.0f);
        int nx = toSX(wx), ny = toSY(obTopY(o, wx)) + sh;
        c.drawLine(prevX, prevY, nx, ny, in[X_PAPER]);
        prevX = nx; prevY = ny;
      }
    }
  }

  // 5. Fill curved ground (fast buffer scan: paper edge + kerb ticks + theme textures)
  uint16_t *fb = c.getBuffer();
  uint16_t cDusk = in[X_DUSK], cInk = in[X_INK], cPaper = in[X_PAPER], cWhite = in[X_WHITE];
  uint16_t cK1 = in[X_K1], cK2 = in[X_K2], cK3 = in[X_K3], cK4 = in[X_K4], cK5 = in[X_K5], cSpot = in[X_SPOT];

  for (int x = 0; x < W; x++) {
    int sy = gSy[x];
    if (sy >= H) continue;
    uint8_t th = gTh[x];
    int wx = (int)(camX + (float)x);
    int mod36 = ((wx % 36) + 36) % 36;
    bool darkHere = (camX + (float)x) < darkX || st == ST_DARK_END;

    // Top paper edge line (2 px)
    uint16_t edgeCol = darkHere ? cK2 : (th == TH_SNOW ? cWhite : th == TH_POOL ? cK5 : cPaper);
    uint16_t subCol  = darkHere ? cInk : (th == TH_SNOW ? cPaper : th == TH_WORK && (mod36 < 10) ? cSpot : cK2);
    uint16_t bodyCol = darkHere ? cInk : (th == TH_SNOW ? cK4 : th == TH_POOL ? cK1 : cDusk);

    if (sy < H) fb[sy * W + x] = edgeCol;
    if (sy + 1 < H) fb[(sy + 1) * W + x] = edgeCol;
    if (sy + 2 < H) fb[(sy + 2) * W + x] = subCol;
    if (sy + 3 < H) fb[(sy + 3) * W + x] = subCol;

    bool roadPatch = (!darkHere && th == TH_ROAD && (hash2(wx >> 4, 7) & 7) == 0);
    for (int y = sy + 4; y < H; y++) {
      int dy = y - sy;
      uint16_t col = bodyCol;
      if (!darkHere) {
        if (dy > 22) col = ((x + y) & 1) ? cInk : cK1;
        else if (th == TH_ROAD && mod36 == (dy >> 1) && dy < 16) col = cInk;   // kerb ticks
        else if (th == TH_POOL && (wx & 15) == 0 && dy < 18) col = cK3;        // pool tiles
        else if (th == TH_SNOW && ((x + y) & 3) == 0 && dy < 14) col = cPaper; // snow halftone
        else if (roadPatch && dy > 7 && dy < 13) col = cK1;                    // road patches
      }
      fb[y * W + x] = col;
    }
  }

  // 6. Road obstacles (potholes, cones, carts, barricades)
  for (int i = 0; i < MAX_OB; i++) {
    const Ob &o = obs[i];
    if (!o.active) continue;
    if (o.kind == OB_HOLE) {
      int x0 = toSX(o.x0), x1 = toSX(o.x1);
      if (x1 < 0 || x0 >= W) continue;
      int cx0 = x0 < 0 ? 0 : x0, cx1 = x1 >= W ? W - 1 : x1;
      for (int x = cx0; x <= cx1; x++) {
        int sy = gSy[x];
        float u = (float)(x - x0) / (float)(x1 > x0 ? x1 - x0 : 1);
        int dip = (int)(sinf(PI_F * clampf_(u, 0.0f, 1.0f)) * 5.5f) + 2;
        for (int j = 0; j < dip && sy + j < H; j++) {
          if (sy + j >= 0) fb[(sy + j) * W + x] = (j == dip - 1) ? cK3 : cInk;
        }
      }
    } else if (o.kind == OB_CONE || o.kind == OB_CART || o.kind == OB_BARR) {
      float cx = 0.5f * (o.x0 + o.x1);
      int sx = toSX(cx);
      if (sx < -24 || sx > W + 24) continue;
      int sy = toSY(o.flying ? o.y0 : groundY(cx)) + sh;
      float ra = o.flying ? o.ang : groundAng(cx);
      if (o.kind == OB_CONE)      printRot(c, A_CONE, sx, sy - 8, ra, in);
      else if (o.kind == OB_CART) printRot(c, A_CART, sx, sy - 11, ra, in);
      else                        printRot(c, A_BARR, sx, sy - 7, ra, in);
    }
  }

  // 7. French fries in jump arcs
  for (int i = 0; i < MAX_FRY; i++) {
    const Fry &f = fries[i];
    if (!f.active) continue;
    int sx = toSX(f.x);
    if (sx < -10 || sx > W + 10) continue;
    int bob = (int)(sinf(t * 5.5f + f.x * 0.07f) * 2.0f);
    int sy = toSY(f.y) + sh + bob;
    printRot(c, A_SFRY, sx, sy, 0.25f * sinf(t * 3.5f + f.x * 0.05f), INKS_ALL);
  }

  // 8. Pigeons (perched or scattering)
  for (int i = 0; i < MAX_PIG; i++) {
    const Pigeon &p = pigs[i];
    if (!p.active) continue;
    int sx = toSX(p.x), sy = toSY(p.y) + sh;
    if (sx < -20 || sx > W + 20 || sy < -20 || sy > H + 20) continue;
    if (!p.scared) {
      print(c, ((int)(p.animT * 2.5f) & 3) == 0 ? A_BIRD1 : A_BIRD0, sx - 9, sy - 15, in);
    } else {
      static const Art *FL[4] = { &A_BIRD2, &A_BIRD3, &A_BIRD4, &A_BIRD3 };
      print(c, *FL[(int)(p.animT * 16.0f) & 3], sx - 12, sy - 14, in);
    }
  }

  // 9. Thin fading wheel trail + particles + speed lines above 300 px/s
  for (int i = 1; i < MAX_TRAIL; i++) {
    int i0 = (trailHead + i - 1) % MAX_TRAIL;
    int i1 = (trailHead + i) % MAX_TRAIL;
    if (!trail[i0].valid || !trail[i1].valid) continue;
    int x0 = toSX(trail[i0].x), y0 = toSY(trail[i0].y) + sh;
    int x1 = toSX(trail[i1].x), y1 = toSY(trail[i1].y) + sh;
    if (abs(x1 - x0) > 40) continue;
    uint16_t tc = (i > MAX_TRAIL - 6) ? in[X_PAPER] : (i > MAX_TRAIL - 12) ? in[X_S2] : in[X_K2];
    c.drawLine(x0, y0, x1, y1, tc);
  }
  for (int i = 0; i < MAX_PT; i++) {
    if (!pts[i].active) continue;
    int sx = toSX(pts[i].x), sy = toSY(pts[i].y) + sh;
    float fade = 1.0f - pts[i].t / pts[i].life;
    int alpha = (int)(fade * 32.0f);
    dot(c, sx, sy, in[pts[i].col], alpha);
    if (fade > 0.45f) dot(c, sx + 1, sy, in[pts[i].col], alpha >> 1);
  }
  float curSpd = (st == ST_AIR) ? hypotf(vx, vy) : v;
  if (curSpd > 300.0f && st != ST_DARK_END) {
    int nLines = 3 + (int)((curSpd - 300.0f) / 28.0f);
    for (int i = 0; i < nLines; i++) {
      uint32_t q = hash2(i, (int)(t * 18.0f));
      int ly = 18 + (int)(q % 76);
      int lx = (int)((q >> 8) % (W - 30));
      int len = 14 + (int)((q >> 16) % 24);
      c.fillRect(lx, ly, len, 1, in[X_K3]);
    }
  }

  // 10. Skater & Board (ROTATED to slope / spin angle!)
  static const Art *BODY_A[7] = { &A_BODY0, &A_BODY1, &A_BODY2, &A_BODY3, &A_BODY4, &A_BODY5, &A_BODY6 };
  static const Art *DECK_A[6] = { &A_DECK0, &A_DECK1, &A_DECK2, &A_DECK3, &A_DECK4, &A_DECK5 };

  int skX = toSX(px);
  int skY = toSY(py) + sh;
  float gyHere = groundY(px);
  int gSkY = toSY(gyHere) + sh;

  // Ground shadow under skater
  float clear = py - gyHere;
  int shadHalf = 13 - (int)(clear * 0.12f);
  if (shadHalf > 3 && gSkY >= 0 && gSkY < H - 1) {
    for (int i = -shadHalf; i <= shadHalf; i++) {
      dot(c, skX + i, gSkY + 1, in[X_INK], 22);
      dot(c, skX + i, gSkY + 2, in[X_INK], 16);
    }
  }

  if (st == ST_TUMBLE) {
    // Detached spinning board + ragdoll skater rolling along curve
    int bx = toSX(boardX), by = toSY(boardY) + sh;
    int dk = ((int)(tumbleT * 18.0f)) & 3;
    printRot(c, *DECK_A[dk], bx, by - 4, boardAng, in);
    printRot(c, A_BODY6, skX, skY - 14, ang, in);
  } else {
    float drawAng = ang;
    if (wobbleT > 0.0f && st == ST_ROLL) drawAng += sinf(wobbleT * 38.0f) * 0.24f * (wobbleT / 0.48f);

    int pose = 0;
    if (st == ST_GRIND) pose = 5;
    else if (st == ST_ROLL || st == ST_DARK_END) {
      if (crouching || landT > 0.0f) pose = 2;
      else if (fmodf(t, 1.8f) < 0.30f && v < 210.0f) pose = 1;
      else pose = 0;
    } else {
      if (grabbing) pose = 4;
      else if (crouching || fabsf(angVel) > 4.0f) pose = 2;
      else pose = 3;
    }

    int dk = 0;
    float deckSep = 0.0f;
    float bodyLift = 0.0f;
    if (st == ST_AIR) {
      if (trick == TRK_KICK) {
        int f = (int)(trickT * 8.0f);
        dk = f & 3;
        deckSep = sinf(trickT * PI_F) * 4.5f;
        bodyLift = sinf(trickT * PI_F) * 5.0f;
      } else if (trick == TRK_SHOVE) {
        int f = (int)(trickT * 6.0f);
        dk = (f & 1) ? 4 : 0;
        deckSep = sinf(trickT * PI_F) * 3.5f;
        bodyLift = sinf(trickT * PI_F) * 5.0f;
      } else if (airT < 0.16f && vy > 40.0f) {
        dk = 5;
      }
    }

    // Exact pixel-aligned feet-on-deck pivot:
    // Grounded/grinding rotates around wheel contact (skX, skY); spinning in air rotates around CoM (skX, skY - 14)
    static const float FEET_Y[6] = { 40.0f, 40.0f, 40.0f, 35.0f, 35.0f, 39.0f };
    float ca = cosf(drawAng), sa = sinf(drawAng);
    if (st == ST_AIR && (fabsf(angVel) > 1.5f || fabsf(drawAng) > 0.7f)) {
      int comX = skX, comY = skY - 14;
      float dOff = 14.0f - (5.0f + deckSep); // deck sits below CoM along rotated down-vector (+sa, +ca)
      int deckCx = comX + (int)(sa * dOff);
      int deckCy = comY + (int)(ca * dOff);
      printRot(c, *DECK_A[dk], deckCx, deckCy, drawAng, in, 17.0f, 7.0f);

      float bOff = 14.0f - (5.0f + bodyLift);
      int bodyFx = comX + (int)(sa * bOff);
      int bodyFy = comY + (int)(ca * bOff);
      printRot(c, *BODY_A[pose], bodyFx, bodyFy, drawAng, in, 19.5f, FEET_Y[pose]);
    } else {
      int deckCx = skX - (int)(sa * deckSep);
      int deckCy = skY - (int)(ca * deckSep);
      printRot(c, *DECK_A[dk], deckCx, deckCy, drawAng, in, 17.0f, 11.5f);

      float footDist = 5.0f + bodyLift;
      int bodyFx = skX - (int)(sa * footDist);
      int bodyFy = skY - (int)(ca * footDist);
      printRot(c, *BODY_A[pose], bodyFx, bodyFy, drawAng, in, 19.5f, FEET_Y[pose]);
    }
  }

  // 11. Creeping darkness front overlay from left
  int dSx = toSX(darkX);
  if (st == ST_DARK_END) {
    int sweep = (endT * W) / 55;
    if (sweep > W) sweep = W;
    shade(c, 0, 0, sweep, H, in[X_INK], 0.72f);
    if (endT > 35) shade(c, 0, 0, W, H, in[X_INK], clampf_((endT - 35) / 40.0f, 0.0f, 0.85f));
  } else if (dSx > -24) {
    int solid = dSx - 18;
    if (solid > 0) c.fillRect(0, 0, solid > W ? W : solid, H, in[X_INK]);
    int bandX = solid > 0 ? solid : 0;
    int bandW = (dSx + 22) - bandX;
    if (bandW > 0 && bandX < W) shade(c, bandX, 0, bandW, H, in[X_INK], 0.55f);
  }

  // 12. Fixed trick & landing/combo tags (slot 0 = white trick, slot 1 = orange landing/combo)
  Box tBox[MAX_TAG];
  bool tVis[MAX_TAG];
  tagLayout(tBox, tVis);
  for (int i = 0; i < MAX_TAG; i++) {
    if (!tVis[i]) continue;
    label(c, tBox[i].x0, tBox[i].y0, tags[i].s, in[i ? X_SPOT : X_WHITE], in[X_INK], tags[i].seed + tags[i].s[0]);
  }

  // 13. HUD: row of 6 little street lamps (lead) at top-left, score + combo at top-right
  float lead = clampf_(px - darkX, 0.0f, MAX_LEAD);
  int litLamps = (st == ST_DARK_END) ? (endT < 28 && (endT / 4 & 1) ? 1 : 0)
                                     : (int)ceilf(lead / (MAX_LEAD / 6.0f));
  if (litLamps > 6) litLamps = 6;
  for (int i = 0; i < 6; i++) {
    int lx = 8 + i * 13;
    bool on = i < litLamps;
    // Blink last lamp when lead is critically low
    if (on && i == litLamps - 1 && lead < 120.0f && st != ST_DARK_END && (((int)(t * 10.0f)) & 1)) on = false;
    c.fillRect(lx + 2, 10, 2, 7, in[on ? X_K4 : X_K1]);          // lamp post
    c.fillRect(lx, 7, 6, 3, in[on ? X_SPOT : X_K1]);             // lamp head
    if (on) c.fillRect(lx + 1, 8, 4, 2, in[X_WHITE]);            // filament glow
  }

  snprintf(buf, sizeof buf, "%d", (int)(shown + 0.5f));
  type(c, HEAD, W - 6 - typeW(HEAD, buf), 20, buf, in[X_PAPER]);
  if (combo > 0 && bankPts > 0) {
    if (combo > 1) snprintf(buf, sizeof buf, "%d x%d", bankPts, combo);
    else           snprintf(buf, sizeof buf, "%d", bankPts);
    int cw = typeW(TYPE, buf);
    type(c, TYPE, W - 6 - cw, 33, buf, in[X_SPOT]);
    if (st == ST_ROLL && bankT > 0.0f) {
      int bw = (int)((1.0f - clampf_(bankT / 0.70f, 0.0f, 1.0f)) * cw);
      if (bw > 0) c.fillRect(W - 6 - cw, 35, bw, 1, in[X_PAPER]);
    }
  }

  // 14. First-run teaching labels (3 short lower-case labels at the right moment)
  if (st != ST_DARK_END && t < 24.0f) {
    float sl = groundSlope(px);
    const char *tip = nullptr; int tx = 92, ts = 1; bool tSpot = false;
    if (!didPump && st == ST_ROLL && sl < -0.06f) { tip = "hold A downhill"; tx = 92; ts = 1; }
    else if (!didPop && px > 300.0f && st == ST_ROLL && sl > 0.04f) { tip = "let go at the top"; tx = 92; ts = 2; tSpot = true; }
    else if (!didSpin && st == ST_AIR && airT > 0.14f && clear > 16.0f) { tip = "arrows spin"; tx = 100; ts = 3; }
    if (tip) {
      Box tb = { tx, 18, tx + typeW(TYPE, tip) + 10, 32 };
      bool hit = boxHit(tb, skaterBox()) || boxHit(tb, scoreBox()) || boxHit(tb, lampsBox());
      for (int i = 0; i < MAX_TAG; i++) if (tVis[i] && boxHit(tb, tBox[i])) hit = true;
      if (!hit) label(c, tx, 18, tip, in[tSpot ? X_SPOT : X_WHITE], in[X_INK], ts);
    }
  }

  // 15. Lights out banner at the end
  if (st == ST_DARK_END && endT > 26) {
    label(c, 74, 48, "lights out", in[X_WHITE], in[X_INK], 9);
    snprintf(buf, sizeof buf, "%d", score());
    int sw = typeW(HEAD, buf);
    type(c, HEAD, 120 - sw / 2, 86, buf, in[X_SPOT]);
  }
}

static bool over() { return st == ST_DARK_END && endT >= 95; }

// ---- Bot with skill levels 0..2 ----
// Skill 0: casual / sloppy one-button
// Skill 1: simple one-button player (hold A downhill, release at crests)
// Skill 2: good player (pumps, pops crests/rails/gaps, spins 360s, air tricks, dives onto downslopes)
static Input bot() {
  Input in = {};
  if (st == ST_DARK_END || st == ST_TUMBLE) return in;

  float gy, dy, d2;
  groundEval(px, gy, dy, d2);
  float slNow = dy;
  float slAhead = groundSlope(px + 28.0f);
  float slFar = groundSlope(px + 65.0f);

  // Check for nearby pothole or rail/roof ahead
  bool holeAhead = false;
  bool grindAhead = false;
  for (int i = 0; i < MAX_OB; i++) {
    const Ob &o = obs[i];
    if (!o.active || o.used) continue;
    float d = o.x0 - px;
    if (o.kind == OB_HOLE && d > 0.0f && d < v * 0.24f + 16.0f) holeAhead = true;
    if ((o.kind == OB_RAIL || o.kind == OB_ROOF || o.kind == OB_WIRE) && d > 6.0f && d < v * 0.30f + 22.0f) grindAhead = true;
  }

  if (botSkill == 0) {
    // Casual beginner: holds A on steeper downhills, occasional late pops
    if (st == ST_ROLL) {
      if (slNow < -0.10f) in.held[K_A] = true;
      else if (prevA && slNow > 0.06f && slAhead < slNow) in.held[K_A] = false; // release near crest
      else if (holeAhead && !prevA) { in.hit[K_A] = true; in.held[K_A] = false; }
    } else if (st == ST_AIR) {
      if (vy < -60.0f && slFar < -0.14f) in.held[K_A] = true;
    } else if (st == ST_GRIND) {
      if (curGrindIdx >= 0 && obs[curGrindIdx].x1 - px < 20.0f) { in.hit[K_A] = true; }
    }
    return in;
  }

  if (botSkill == 1) {
    // Simple one-button player: ONLY K_A — hold downhill, release at crests (and jump potholes)
    if (st == ST_ROLL) {
      bool atCrest = (slNow > 0.05f && slAhead < slNow * 0.85f) || (slNow > 0.16f && slAhead <= 0.02f);
      if (holeAhead) {
        if (!prevA) { in.hit[K_A] = true; in.held[K_A] = true; }
        else in.held[K_A] = false; // release to pop over pothole
      } else if (atCrest && prevA) {
        in.held[K_A] = false;      // release at crest!
      } else if (slNow < -0.02f || (slNow > 0.02f && !atCrest && slFar < 0.0f)) {
        in.held[K_A] = true;       // pump downhill & charge into lip
        if (!prevA) in.hit[K_A] = true;
      }
    } else if (st == ST_GRIND) {
      if (curGrindIdx >= 0 && obs[curGrindIdx].x1 - px < 26.0f) {
        if (!prevA) { in.hit[K_A] = true; in.held[K_A] = true; }
        else in.held[K_A] = false;
      } else {
        in.held[K_A] = true;
      }
    } else if (st == ST_AIR) {
      // Dive onto downslopes with A
      if (vy < -25.0f && slFar < -0.10f) in.held[K_A] = true;
    }
    return in;
  }

  // botSkill == 2: good player — pumps hard, pops crests/rails/gaps, chains 360s + flips + grabs, lands clean
  if (st == ST_ROLL) {
    bool atCrest = (slNow > 0.05f && slAhead < slNow * 0.85f) || (slNow > 0.16f && slAhead <= 0.02f);
    if ((holeAhead || grindAhead) && prevA) {
      in.held[K_A] = false; // release charged pop for gap / rail
    } else if ((holeAhead || grindAhead) && !prevA) {
      in.hit[K_A] = true; in.held[K_A] = true;
    } else if (atCrest && prevA) {
      in.held[K_A] = false; // launch off crest!
    } else if (slNow < -0.02f || (slNow > 0.02f && !atCrest && slFar < 0.0f)) {
      in.held[K_A] = true;  // pump downhill & charge into lip
      if (!prevA) in.hit[K_A] = true;
    }
  } else if (st == ST_GRIND) {
    if (curGrindIdx >= 0 && obs[curGrindIdx].x1 - px < 24.0f) {
      if (!prevA) { in.hit[K_A] = true; in.held[K_A] = true; }
      else in.held[K_A] = false;
    } else {
      in.held[K_A] = true;
    }
  } else if (st == ST_AIR) {
    // Predict real time to ground impact along untucked ballistic arc against curved terrain
    float tAir = 0.0f;
    float sx = px, sy = py, svy = vy;
    for (int step = 1; step <= 32; step++) {
      float sdt = 0.05f;
      float gStep = fabsf(svy) < 82.0f ? GRAV * 0.75f : GRAV;
      svy -= gStep * sdt;
      sx += vx * sdt;
      sy += svy * sdt;
      tAir = step * sdt;
      if (sy <= groundY(sx)) break;
    }
    float landSl = groundAng(sx);
    // Predict angle after natural damping coast (~0.20s) so we NEVER over-rotate!
    float coastAng = ang + angVel * 0.17f;
    float err = wrapPi(landSl - coastAng);
    float clear = py - gy;

    float remTo360 = (spinsDone + 1) * 2.0f * PI_F - spinAccum;
    bool midSpin = (spinAccum > 0.35f && remTo360 > 0.95f && remTo360 < 5.95f);
    if (midSpin) {
      float tNeeded = remTo360 / 12.0f;
      if (tAir > tNeeded + 0.12f) {
        in.held[K_LEFT] = true;
      } else {
        if (err > 0.12f) in.held[K_LEFT] = true;
        else if (err < -0.12f) in.held[K_RIGHT] = true;
      }
    } else if (spinsDone == 0 && tAir >= 0.76f && vy > 25.0f && clear > 10.0f) {
      in.held[K_LEFT] = true;
    } else if (spinsDone == 1 && tAir >= 0.76f && clear > 36.0f && fabsf(err) < 0.6f) {
      in.held[K_LEFT] = true;
    } else {
      // Align cleanly with upcoming landing slope
      if (err > 0.14f) in.held[K_LEFT] = true;
      else if (err < -0.14f) in.held[K_RIGHT] = true;
      // Dive onto downslope once aligned and descending
      if (fabsf(err) < 0.25f && fabsf(angVel) < 2.0f && vy < -30.0f && groundSlope(px + vx * 0.18f) < -0.08f && tAir < 0.38f) {
        in.held[K_A] = true;
      }
    }

    // Mix in kickflip / shove-it / grab for combo variety when there is safe time
    if (trick == TRK_NONE && !grabbing && tAir > 0.42f && clear > 12.0f) {
      if ((trickMask & TB_KICK) == 0)       { in.hit[K_UP] = true; in.held[K_UP] = true; }
      else if ((trickMask & TB_SHOVE) == 0) { in.hit[K_DOWN] = true; in.held[K_DOWN] = true; }
      else if ((trickMask & TB_GRAB) == 0 && tAir > 0.46f) { in.hit[K_B] = true; in.held[K_B] = true; }
      else if (tAir > 0.44f)                { in.hit[K_UP] = true; in.held[K_UP] = true; }
    } else if (grabbing && tAir > 0.22f && grabT < 0.28f) {
      in.held[K_B] = true;
    }
  }
  return in;
}

static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_HOLES, x, 0, INKS_EMBER); }

}  // namespace holes

static const Game GAME_HOLES = {
  "potholes", "skate home. good luck", nullptr,
  holes::begin, holes::tick, holes::draw, holes::over, holes::score, holes::bot, holes::poster,
  false, 6500
};
