// Everything you hear, at 48 kHz: strings (guitar.h), a dry drum kit, tone + room, game effects, tunes.
// The game side only drops events in a box; the audio task takes them out. Same code in the PC simulator.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "game.h"
#pragma GCC push_options
#pragma GCC optimize("O3")
#include "guitar.h"
#include "kits.h"
#ifndef SIM_BUILD
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
static portMUX_TYPE synMux = portMUX_INITIALIZER_UNLOCKED;
#define SYNTH_LOCK()   portENTER_CRITICAL(&synMux)
#define SYNTH_UNLOCK() portEXIT_CRITICAL(&synMux)
static constexpr int LATENCY_FRAMES = 8 * 96;    // 7 DMA buffers + the chunk being made = 16 ms (a chunk took up to 1.7 of its 2 ms on: 4 buffers was too tight)
#else
#define SYNTH_LOCK()   do {} while (0)
#define SYNTH_UNLOCK() do {} while (0)
static constexpr int LATENCY_FRAMES = 0;
#endif
static constexpr int SYNTH_RATE = 48000, SYNTH_PEAK = 9000, CHUNK = 96;

struct UserSmp {
  const int16_t *pcm;
  uint32_t len, start, end;
  bool reverse, ring;
};

namespace syn {
enum { E_PLUCK, E_BAND, E_DAMP, E_DRUM, E_SFX, E_BUZZ, E_SMP, E_USMP };
struct Ev { uint32_t at; uint8_t kind, s; float midi, vel; };
struct UBox { UserSmp u; uint8_t tag; };
static Ev evs[96]; static int nev;                                    // the box, unsorted (guarded)
static UBox ubox[64]; static uint8_t uboxW;
static volatile uint8_t stopTagMask;
static volatile uint32_t now;                                         // samples rendered
static volatile float master = .355f; static float masterCur = 0;
static volatile bool recMute = false;
static volatile uint8_t toneSel = T_WOOD;
static LiveKey live[6]; static volatile bool liveOn; static uint8_t shape[4][6]; static volatile int shapeNow;
struct Heard { uint32_t at; uint8_t s; float midi, vel; };            // what the player played and when: for the loop recorder
static Heard heard[64]; static volatile uint32_t heardN;

static void pushAt(uint32_t at, uint8_t kind, int s, float midi, float vel) { SYNTH_LOCK(); if (nev < 96) { evs[nev] = { at, kind, (uint8_t)s, midi, vel }; nev = nev + 1; } SYNTH_UNLOCK(); }
static void push(uint8_t kind, int s, float midi, float vel, float delayMs) { pushAt(now + (uint32_t)(delayMs * 48), kind, s, midi, vel); }

// ---- drums: short, dry, in a garage ----
struct Hit { float t, ph, lp, lp2, v; bool on; };
static Hit hit[4];
static void drumOn(int d, float v) { hit[d] = { 0, 0, hit[d].lp * .3f, hit[d].lp2 * .3f, v, true }; }
static AUDIO_RAM void drums(float *o, int off, int nf) {
  using strings::noise;
  static const float LEN[4] = { .26f, .20f, .05f, .035f };
  for (int d = 0; d < 4; d++) {
    Hit &h = hit[d]; if (!h.on) continue;
    float a0 = 1 - h.t / LEN[d], da = -1 / (LEN[d] * SYNTH_RATE), inc = 0;
    if (d == D_KICK) inc = (92 + 210 * expf(-h.t * 34)) / SYNTH_RATE;            // tuned up: the little speaker has nothing below 190 Hz
    if (d == D_SNARE) inc = (178 + 60 * expf(-h.t * 60)) / SYNTH_RATE;
    if (d == D_TICK) inc = 1650.0f / SYNTH_RATE;
    for (int f = off; f < nf; f++) {
      if (a0 <= 0) { h.on = false; break; }
      float e = a0 * a0, n = noise(), y; a0 += da; h.ph += inc; if (h.ph >= 1) h.ph -= 1;
      float p = h.ph, s = p < .5f ? 16 * p * (.5f - p) : -16 * (p - .5f) * (1 - p);   // parabola: near enough to a sine
      if (d == D_KICK)       { h.lp += .12f * (n - h.lp); y = s * e * 1.15f + h.lp * e * e * e * .5f; }
      else if (d == D_SNARE) { h.lp += .55f * (n - h.lp); h.lp2 += .05f * (h.lp - h.lp2); y = s * e * e * .45f + (h.lp - h.lp2) * e * .60f; }
      else if (d == D_HAT)   { h.lp += .60f * (n - h.lp); y = (n - h.lp) * e * e * .50f; }
      else y = s * e * e * .40f;
      o[f] += y * h.v;
    }
    h.t += (nf - off) / (float)SYNTH_RATE;
  }
}

// ---- baked & user 24 kHz one-shots: 10 voices, linear interpolation, pitch/gain, choke, crop, reverse, ring-mod ----
struct SmpVoice {
  const int16_t *pcm;
  uint32_t len, start, end, born;
  float pos, step, gain, fade, ringPh;
  uint8_t choke, off, chokeAt, tag, ramp;
  bool on, choking, reverse, ring;
};
static SmpVoice sv[10];
static uint32_t smpSeq;
static int allocSmpSlot() {
  int slot = -1;
  for (int i = 0; i < 10; i++) if (!sv[i].on) { slot = i; break; }
  if (slot < 0) {
    for (int i = 0; i < 10; i++) if (sv[i].choking && (slot < 0 || sv[i].fade < sv[slot].fade)) slot = i;
  }
  if (slot < 0) {
    slot = 0;
    for (int i = 1; i < 10; i++) if ((int32_t)(sv[i].born - sv[slot].born) < 0) slot = i;
  }
  return slot;
}
static void smpOn(int id, float gain, float semi, int off) {
  if (id < 0 || id >= SMP_COUNT) return;
  const SmpInfo &info = SMP_INFO[id];
  if (info.len < 2) return;
  if (gain < 0.0f) gain = 0.0f; else if (gain > 1.5f) gain = 1.5f;
  if (semi < -24.0f) semi = -24.0f; else if (semi > 36.0f) semi = 36.0f;
  if (info.choke) {
    for (int i = 0; i < 10; i++) if (sv[i].on && sv[i].choke == info.choke && !sv[i].choking) { sv[i].choking = true; sv[i].fade = 1.0f; sv[i].chokeAt = (uint8_t)off; }
  }
  int slot = allocSmpSlot();
  sv[slot] = { KIT_PCM + info.off, info.len, 0u, info.len, ++smpSeq, 0.0f, ((float)SMP_RATE / SYNTH_RATE) * powf(2.0f, semi / 12.0f), gain, 1.0f, 0.0f, info.choke, (uint8_t)off, 0, 0, 16, true, false, false, false };
}
static void smpUserOn(const UBox &ub, float gain, float semi, int off) {
  if (!ub.u.pcm || ub.u.len < 2) return;
  uint32_t st = ub.u.start < ub.u.len ? ub.u.start : 0;
  uint32_t en = (ub.u.end > st && ub.u.end <= ub.u.len) ? ub.u.end : ub.u.len;
  if (en - st < 2) return;
  if (gain < 0.0f) gain = 0.0f; else if (gain > 1.5f) gain = 1.5f;
  if (semi < -24.0f) semi = -24.0f; else if (semi > 36.0f) semi = 36.0f;
  int slot = allocSmpSlot();
  float step = ((float)SMP_RATE / SYNTH_RATE) * powf(2.0f, semi / 12.0f);
  float pos = ub.u.reverse ? (float)(en - 1) : (float)st;
  bool cropped = (st > 0 || en < ub.u.len);
  sv[slot] = { ub.u.pcm, ub.u.len, st, en, ++smpSeq, pos, step, gain, 1.0f, 0.0f, 0, (uint8_t)off, 0, ub.tag, (uint8_t)(cropped ? 0 : 16), true, false, ub.u.reverse, ub.u.ring };
}
static AUDIO_RAM void samples(float *o, int nf) {
  static constexpr float RING_INC = 190.0f / (float)SYNTH_RATE;
  for (int i = 0; i < 10; i++) {
    SmpVoice &v = sv[i]; if (!v.on) continue;
    int f0 = v.off; v.off = 0;
    float pos = v.pos, step = v.step, g = v.gain * (1.0f / 32768.0f);
    const int16_t *pcm = v.pcm;
    uint32_t first = v.start, last = v.end - 1;
    if (!v.choking && !v.reverse && !v.ring && v.ramp >= 16 && v.end == v.len) {
      for (int f = f0; f < nf; f++) {
        uint32_t idx = (uint32_t)pos;
        if (idx >= last) { if (idx == last) o[f] += pcm[last] * g; v.on = false; break; }
        float frac = pos - (float)idx;
        o[f] += (pcm[idx] + frac * (pcm[idx + 1] - pcm[idx])) * g;
        pos += step;
      }
    } else if (v.choking) {
      float fade = v.fade; int ca = v.chokeAt; v.chokeAt = 0;
      for (int f = f0; f < nf; f++) {
        uint32_t idx = (uint32_t)pos;
        if (idx >= last || fade <= 0.0f) { v.on = false; break; }
        float frac = pos - (float)idx;
        o[f] += (pcm[idx] + frac * (pcm[idx + 1] - pcm[idx])) * g * fade;
        pos += step;
        if (f >= ca) fade -= 1.0f / 64.0f;
      }
      v.fade = fade;
    } else {
      float rph = v.ringPh;
      uint8_t ramp = v.ramp;
      bool rev = v.reverse, ring = v.ring;
      bool cropEnd = rev ? (first > 0) : (v.end < v.len);
      float tailSpan = step * 16.0f;
      for (int f = f0; f < nf; f++) {
        float y;
        if (!rev) {
          uint32_t idx = (uint32_t)pos;
          if (idx >= last) {
            if (idx == last && !cropEnd) o[f] += pcm[last] * g;
            v.on = false; break;
          }
          float frac = pos - (float)idx;
          y = pcm[idx] + frac * (pcm[idx + 1] - pcm[idx]);
          if (cropEnd) {
            float rem = (float)last - pos;
            if (rem < tailSpan) y *= rem / tailSpan;
          }
          pos += step;
        } else {
          if (pos < (float)first) { v.on = false; break; }
          uint32_t idx = (uint32_t)pos;
          if (idx >= last) y = (float)pcm[last];
          else { float frac = pos - (float)idx; y = pcm[idx] + frac * (pcm[idx + 1] - pcm[idx]); }
          if (cropEnd) {
            float rem = pos - (float)first;
            if (rem < tailSpan) y *= rem / tailSpan;
          }
          pos -= step;
        }
        if (ramp < 16) { y *= (float)ramp * (1.0f / 16.0f); ramp++; }
        if (ring) {
          rph += RING_INC; if (rph >= 1.0f) rph -= 1.0f;
          float car = rph < 0.5f ? 16.0f * rph * (0.5f - rph) : -16.0f * (rph - 0.5f) * (1.0f - rph);
          y *= car;
        }
        o[f] += y * g;
      }
      v.ringPh = rph;
      v.ramp = ramp;
    }
    v.pos = pos;
  }
}

// ---- kicks: written for a vibration motor, now they drive the back light. a coin motor needs a shove to get going, so every buzz starts with 14 ms at full power, then holds its strength ----
static int bzLeft, bzKick; static float bzLev; static volatile float motorNow, wheelLev, wheelPitch = 1; static volatile uint32_t buzzCount;
static void buzzOn(int ms, float v) { if (bzLeft > 0 && v < bzLev) return; if (bzLeft <= 0) { bzKick = 14 * 48; buzzCount = buzzCount + 1; } bzLeft = ms * 48; bzLev = v > 1 ? 1 : v; }
static void buzzStep(int nf) { motorNow = bzLeft > 0 ? (bzKick > 0 ? 1 : .30f + .70f * bzLev) : 0; bzLeft -= nf; bzKick -= nf; if (bzLeft < 0) bzLeft = 0; }
// Front = steady dim power light (~5/255, slowly raised to ~19/255 by frontLight). Back pulses share one flash limiter here.
static const float FRONT_BASE = .38f, FRONT_HI = .75f;
static volatile float frontHold, frontLev = FRONT_BASE, tapReq, pulseLev;
static volatile bool backBusy;
// SAFETY, do not loosen: never more than 3 flashes a second (photosensitive epilepsy), soft edges both ways, low light.
static const int FLASH_GAP = 48000 * 40 / 100;                       // samples between two flashes (both lights combined): 0.40 s = 2.5 a second at most
static volatile int flashSince = FLASH_GAP;
static bool flashTry() { SYNTH_LOCK(); bool ok = flashSince >= FLASH_GAP; if (ok) flashSince = 0; SYNTH_UNLOCK(); return ok; }
static void lightStep(int nf) {
  static float target = 0, seen = 0, held = 0;
  SYNTH_LOCK(); if (flashSince < FLASH_GAP) flashSince = flashSince + nf; SYNTH_UNLOCK();
  if (frontHold <= 0) held = 0; else if (frontHold <= held) held = frontHold; else if (flashTry()) held = frontHold;     // a held light that flickers on and off counts as flashes too
  float h = FRONT_BASE + (FRONT_HI - FRONT_BASE) * held, f = frontLev; f += (h - f) * nf * (1 / 19200.0f); frontLev = fabsf(f - h) < .001f ? h : f;   // slow ~0.4 s time constant
  float tap = tapReq; if (tap > 0) tapReq = 0;
  float v = motorNow > .55f ? motorNow : 0, ask = v > 0 && seen <= 0 ? v : 0; seen = v; if (tap > ask) ask = tap;
  if (backBusy) target = 0; else if (ask > 0 && flashTry()) target = ask;
  target -= nf * (1 / 9600.0f); if (target < 0) target = 0;
  float p = pulseLev; p += (target - p) * nf * (target > p ? 1 / 1900.0f : 1 / 6500.0f); pulseLev = p < .004f ? 0 : p;   // rises in 40 ms, fades over a third of a second
}

// ---- game effects: two voices, everything through a soft filter so nothing beeps ----
struct Patch { uint8_t wave; float f0, f1, sec, gain, cut; };         // wave 0 = tone, 1 = noise, 2 = both
static const Patch PATCH[SFX_COUNT] = {
  { 0, 330, 300, .030f, .35f, .30f }, { 0, 392, 587, .090f, .40f, .20f }, { 0, 294, 220, .090f, .40f, .20f },   // move ok back
  { 1, 900, 2400, .110f, .34f, .20f }, { 0, 300, 130, .110f, .50f, .15f },                                       // throw drop
  { 0, 587, 880, .130f, .42f, .25f }, { 0, 440, 1175, .260f, .45f, .25f },                                       // score bonus
  { 2, 170, 60, .130f, .75f, .12f }, { 2, 120, 36, .320f, .85f, .10f },                                          // hit crash
  { 0, 190, 420, .120f, .40f, .15f }, { 2, 260, 210, .060f, .45f, .20f }, { 0, 620, 560, .180f, .36f, .20f },    // jump build warn
  { 0, 392, 784, .420f, .40f, .20f }, { 0, 294, 98, .420f, .45f, .15f } };                                       // win lose
struct Fx { bool on; Patch p; float t, ph, lp; };
static Fx fx[2]; static int fxNext;
static AUDIO_RAM void effects(float *o, int off, int nf) {
  for (Fx &x : fx) {
    if (!x.on) continue;
    float dt = 1 / (x.p.sec * SYNTH_RATE), g = x.p.gain, cut = x.p.cut;
    for (int f = off; f < nf; f++) {
      x.t += dt; if (x.t >= 1) { x.on = false; break; }
      x.ph += (x.p.f0 + (x.p.f1 - x.p.f0) * x.t) * (1.0f / SYNTH_RATE); if (x.ph >= 1) x.ph -= 1;
      float s = x.p.wave != 1 ? (x.ph < .5f ? 4 * x.ph - 1 : 3 - 4 * x.ph) : 0, n = x.p.wave ? strings::noise() : 0;
      x.lp += cut * (s + n - x.lp); float e = 1 - x.t, a = x.t < .04f ? x.t * 25 : 1; o[f] += x.lp * e * e * a * g * 1.6f;
    }
  }
}

static AUDIO_RAM void wheelsStage(float *o, int nf) {
  static float lev, a, b, ph; if (wheelLev < .002f && lev < .002f) return; float p = wheelPitch, k = .035f * p > .8f ? .8f : .035f * p;
  for (int f = 0; f < nf; f++) { lev += (wheelLev - lev) * .0015f; float n = strings::noise(); a += k * (n - a); b += k * .35f * (a - b); ph += (31 * p) / SYNTH_RATE; if (ph >= 1) ph -= 1; float g = .65f + .35f * (ph < .5f ? 1 : -1) * (p < 2 ? 1 : .4f); o[f] += (a - b) * lev * g * 2.6f; }
}

// ---- tone: three resonances of a small guitar body, or a wobbling tape, or an amp that is turned up; then one shared room ----
struct Reso { float b, r2, y1, y2, g; };
static Reso body[3]; static void setReso(Reso &r, float f, float q, float g) { float w = 6.2831853f * f / SYNTH_RATE, rr = expf(-w / (2 * q)); r = { 2 * rr * cosf(w), rr * rr, 0, 0, g * (1 - rr) * 2 }; }
static float *cho; static int choW; static float choPh;               // 1024 samples of tape
static const int RN[4] = { 1433, 1601, 1867, 2053 }; static int16_t *room[4]; static int rw[4]; static float rlp[4];
static float hp, cab1, cab2, cab3;
static AUDIO_RAM void toneStage(float *l, float *r, int nf) {
  if (toneSel == T_WOOD) {
    for (int f = 0; f < nf; f++) {
      float x = (l[f] + r[f]) * .5f, s = 0;
      for (Reso &q : body) { float y = x + q.b * q.y1 - q.r2 * q.y2; q.y2 = q.y1; q.y1 = y; s += (y - q.y2 * .0f) * q.g; }
      l[f] += s; r[f] += s;
    }
  } else if (toneSel == T_WOBBLE) {
    for (int f = 0; f < nf; f += 32) {                                // the wobble moves slowly: work it out every 32 samples
      int m = nf - f < 32 ? nf - f : 32; choPh += m * (.9f / SYNTH_RATE); if (choPh >= 1) choPh -= 1;
      float p = choPh, tri = p < .5f ? 4 * p - 1 : 3 - 4 * p, sm = tri * (1.5f - .5f * tri * tri), dA = 420 + 190 * sm, dB = 420 - 190 * sm;
      static float pA = 420, pB = 420; float sA = (dA - pA) / m, sB = (dB - pB) / m;
      for (int k = f; k < f + m; k++) {
        cho[choW] = (l[k] + r[k]) * .5f; pA += sA; pB += sB;
        int ia = (int)pA, ib = (int)pB; float fa = pA - ia, fb = pB - ib;
        float a = cho[(choW - ia) & 1023] * (1 - fa) + cho[(choW - ia - 1) & 1023] * fa, b = cho[(choW - ib) & 1023] * (1 - fb) + cho[(choW - ib - 1) & 1023] * fb;
        l[k] = l[k] * 1.15f + a * .95f; r[k] = r[k] * 1.15f + b * .95f; choW = (choW + 1) & 1023;
      }
    }
  } else {
    for (int f = 0; f < nf; f++) {
      float x = (l[f] + r[f]) * .5f; hp += .012f * (x - hp); x = (x - hp) * 9.0f;                       // tight low end into the drive
      x = x > 1.5f ? 1.5f : x < -1.2f ? -1.2f : x; x = x - x * x * x * (4 / 27.0f);                      // uneven clipping, like one tube
      cab1 += .38f * (x - cab1); cab2 += .38f * (cab1 - cab2); cab3 += .42f * (cab2 - cab3); l[f] = r[f] = cab3 * .50f;
    }
  }
}
static AUDIO_RAM void roomStage(float *l, float *r, int nf, float send) {
  for (int f = 0; f < nf; f++) {
    float in = (l[f] + r[f]) * send, d[4];
    for (int k = 0; k < 4; k++) { rlp[k] += .42f * (room[k][rw[k]] * (1 / 8192.0f) - rlp[k]); d[k] = rlp[k] * .80f; }
    float a = d[0] + d[1], b = d[0] - d[1], c = d[2] + d[3], e = d[2] - d[3];
    float o[4] = { (a + c) * .5f + in, (b + e) * .5f - in, (a - c) * .5f + in, (b - e) * .5f - in };
    for (int k = 0; k < 4; k++) { float v = o[k] * 8192; room[k][rw[k]] = v > 32000 ? 32000 : v < -32000 ? -32000 : (int16_t)v; if (++rw[k] == RN[k]) rw[k] = 0; }
    l[f] += d[0] + d[2]; r[f] += d[1] + d[3];
  }
}

// ---- tunes: up to three voices of plucked notes on the backing guitar ----
static const Tune *tune; static float tVol; static double fpu; static int64_t tPos, tLen; static int tIdx[3], tAt[3]; static bool tOn, tFin;
static uint8_t cmd; static const Tune *cTune; static float cVol, cSpeed;                       // box
static bool sOn, sFin, sLoop; static int64_t sPos, sLen; static double sFpb;                   // what tuneBeat() reads
static uint32_t used[6]; static uint8_t usedMidi[6];
static int units(const Tune *t) { int best = 0; for (int v = 0; v < 3; v++) { int s = 0; for (int i = 0; t->voice[v] && i < t->count[v]; i++) s += t->voice[v][i].len; if (s > best) best = s; } return best; }
static void bandNote(int midi, float vel, int off) {                 // put it where a hand would: low fret, on a string that is free
  while (midi < 40) midi += 12;
  int best = 5; float cost = 1e9;
  for (int s = 0; s < 6; s++) {
    int fret = midi - OPEN_STRING[s]; if (fret < 0) continue;
    uint32_t age = now + off - used[s]; float c = fret + (age < 1500 ? 60 : age < 24000 ? 7 : 0) - (usedMidi[s] == midi ? 30 : 0);
    if (c < cost) { cost = c; best = s; }
  }
  used[best] = now + off; usedMidi[best] = midi; strings::start(6 + best, midi, vel, off);
}
static void tuneStep(int nf) {
  if (!tOn) return;
  if (tPos >= tLen) {
    if (tune->loop) { tPos -= tLen; for (int v = 0; v < 3; v++) tIdx[v] = tAt[v] = 0; }
    else if (tPos >= tLen + LATENCY_FRAMES) { tOn = false; tFin = true; return; }
  }
  for (int v = 0; v < 3; v++) while (tune->voice[v] && tIdx[v] < tune->count[v]) {
    int64_t due = (int64_t)(tAt[v] * fpu); if (due >= tPos + nf) break;
    Note n = tune->voice[v][tIdx[v]++]; tAt[v] += n.len; if (n.midi) bandNote(n.midi, (v ? .52f : .85f) * tVol, due > tPos ? (int)(due - tPos) : 0);
  }
  tPos += nf;
}
static float limit(float x) {
  float a = x < 0 ? -x : x; if (a > 6800) { float o = a - 6800; a = 6800 + 2200 * o / (2200 + o); return x < 0 ? -a : a; } return x;
}
}  // namespace syn

static inline void synthInit() {
  if (strings::str) return;
  strings::begin(); syn::cho = (float *)calloc(1024, sizeof(float)); for (int k = 0; k < 4; k++) syn::room[k] = (int16_t *)calloc(syn::RN[k], 2);
  syn::setReso(syn::body[0], 104, 7, .22f); syn::setReso(syn::body[1], 207, 9, .26f); syn::setReso(syn::body[2], 415, 7, .22f);
}
static inline void synthSetMasterVol(int v, bool now = false) {
  static const float G[11] = { 0, .045f, .063f, .089f, .126f, .178f, .251f, .355f, .501f, .708f, 1 };
  syn::master = G[v < 0 ? 0 : v > 10 ? 10 : v]; if (now) syn::masterCur = syn::master;
}
static inline int synthTuneFrames(const Tune *t, float speed = 1) { return (int)(syn::units(t) * (SYNTH_RATE * 15.0 / (t->bpm * speed))); }
void pluck(int s, float midi, float vel, float d) { if (s >= 0 && s < 6) syn::push(syn::E_PLUCK, s, midi, vel, d); }
void band(int s, float midi, float vel, float d)  { if (s >= 0 && s < 6) syn::push(syn::E_BAND, s, midi, vel, d); }
void damp(int s) { syn::push(syn::E_DAMP, s < 0 ? 255 : s, 0, 0, 0); }
void drum(Drum d, float vel, float delay) { syn::push(syn::E_DRUM, d, 0, vel, delay); }
void smp(int id, float gain, float semitones, uint32_t atFrame) { if (id >= 0 && id < SMP_COUNT) syn::pushAt(atFrame, syn::E_SMP, id, semitones, gain); }
void smpUser(const UserSmp &u, float gain, float semitones, uint32_t atFrame, uint8_t tag = 0) {
  if (!u.pcm || u.len < 2) return;
  SYNTH_LOCK();
  if (syn::nev < 96) {
    uint8_t idx = syn::uboxW++ & 63;
    syn::ubox[idx] = { u, tag };
    syn::evs[syn::nev] = { atFrame, syn::E_USMP, idx, semitones, gain };
    syn::nev = syn::nev + 1;
  }
  SYNTH_UNLOCK();
}
void smpStopTag(uint8_t tag) {
  uint8_t mask = tag ? (uint8_t)(1u << (tag & 7)) : (uint8_t)0xFEu;
  SYNTH_LOCK();
  for (int i = 0; i < syn::nev;) {
    if (syn::evs[i].kind == syn::E_USMP && (!tag || syn::ubox[syn::evs[i].s & 63].tag == tag)) {
      for (int k = i + 1; k < syn::nev; k++) syn::evs[k - 1] = syn::evs[k];
      syn::nev = syn::nev - 1;
    } else i++;
  }
  syn::stopTagMask = (uint8_t)(syn::stopTagMask | mask);
#ifdef SIM_BUILD
  for (int i = 0; i < 10; i++) if (syn::sv[i].on && ((mask >> (syn::sv[i].tag & 7)) & 1u)) syn::sv[i].on = false;
  syn::stopTagMask = (uint8_t)(syn::stopTagMask & ~mask);
#endif
  SYNTH_UNLOCK();
#ifndef SIM_BUILD
  uint32_t t0 = millis();
  while ((syn::stopTagMask & mask) && (millis() - t0) < 12) delay(1);
#endif
}
float smpPlayhead(uint8_t tag) {
  float out = -1.0f;
  uint32_t best = 0;
  SYNTH_LOCK();
  for (int i = 0; i < 10; i++) {
    const syn::SmpVoice &v = syn::sv[i];
    if (v.on && v.tag == tag && v.len > 1 && (out < 0.0f || (int32_t)(v.born - best) > 0)) {
      best = v.born;
      float p = v.pos / (float)(v.len - 1);
      out = p < 0.0f ? 0.0f : p > 1.0f ? 1.0f : p;
    }
  }
  SYNTH_UNLOCK();
  return out;
}
void audioMute(bool on) { syn::recMute = on; }
bool synthBusy() {
  SYNTH_LOCK();
  bool busy = syn::nev > 0 || syn::tOn || syn::sOn;
  for (int i = 0; !busy && i < 10; i++) if (syn::sv[i].on) busy = true;
  SYNTH_UNLOCK();
  if (busy) return true;
  for (int d = 0; d < 4; d++) if (syn::hit[d].on) return true;
  for (int i = 0; i < 2; i++) if (syn::fx[i].on) return true;
  if (syn::wheelLev > 0.002f) return true;
  for (int s = 0; s < 6; s++) if (stringLevel(s) > 0.015f || bandLevel(s) > 0.015f) return true;
  return false;
}
void sfx(Sfx s, float pitch) { if (s >= 0 && s < SFX_COUNT) syn::push(syn::E_SFX, s, pitch < .25f ? .25f : pitch > 4 ? 4 : pitch, 1, 0); }
void rumble(int ms, float v, float delay) { syn::push(syn::E_BUZZ, 0, ms, v, delay); }
void frontLight(float v) { syn::frontHold = v < 0 ? 0 : v > 1 ? 1 : v; }
float frontNow() { return syn::frontLev; }
void lightTap(float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; if (v > syn::tapReq) syn::tapReq = v; }
float pulseNow() { return syn::pulseLev; }
void wheels(float level, float pitch) { syn::wheelLev = level; syn::wheelPitch = pitch; }
void setTone(Tone t) { syn::toneSel = t; }
uint32_t audioNow() { return syn::now; }
void liveKeys(const LiveKey *m) { SYNTH_LOCK(); if (m) memcpy(syn::live, m, sizeof syn::live); syn::liveOn = m != nullptr; SYNTH_UNLOCK(); }
void liveShape(int i, const uint8_t *m) { SYNTH_LOCK(); memcpy(syn::shape[i & 3], m, 6); SYNTH_UNLOCK(); }
int liveChord() { return syn::shapeNow; }
static void strum(uint8_t kind, const uint8_t *m, bool up, float vel, uint32_t at) {   // up = thinner strings first, lighter, misses the lowest two
  static const uint8_t GAP[5] = { 11, 10, 9, 8, 8 }; uint32_t t = at;
  for (int j = 0; j < (up ? 4 : 6); j++) { int s = up ? 5 - j : j; if (m[s]) syn::pushAt(t, kind, s, m[s], vel * (up ? .72f : .86f + .028f * j)); t += GAP[j < 5 ? j : 4] * (up ? 40 : 48); }
}
static void liveHit(int key) {
  if (!syn::liveOn) return;
  LiveKey k = syn::live[key]; if (k.kind < 0) return;
  if (k.kind < 6) pluck(k.kind, k.midi, k.vel); else if (k.kind < 8) strum(syn::E_PLUCK, syn::shape[syn::shapeNow], k.kind == 7, k.vel, syn::now); else syn::shapeNow = k.kind - 8;
}

void playTune(const Tune *t, float volume, float speed) {
  if (!t || t->bpm <= 0 || speed <= 0) { stopTune(); return; }
  double fpb = SYNTH_RATE * 60.0 / (t->bpm * speed); int64_t len = (int64_t)(syn::units(t) * fpb / 4);
  SYNTH_LOCK(); syn::cmd = 1; syn::cTune = t; syn::cVol = volume; syn::cSpeed = speed; syn::sOn = true; syn::sFin = false; syn::sLoop = t->loop; syn::sPos = 0; syn::sLen = len; syn::sFpb = fpb; SYNTH_UNLOCK();
}
void stopTune() { SYNTH_LOCK(); syn::cmd = 2; syn::sOn = syn::sFin = false; SYNTH_UNLOCK(); }
bool tuneDone() { return syn::sFin; }
float tuneBeat() {
  SYNTH_LOCK(); bool on = syn::sOn; int64_t p = syn::sPos; double fpb = syn::sFpb; SYNTH_UNLOCK();
  if (!on || fpb <= 0) return -1;
  p -= LATENCY_FRAMES; if (p < 0) p = 0;
  return (float)(p / fpb);
}

// 2 W 8 ohm speaker on a 9 dB amp. Test notes at 1000..6000 of 32767 were all clean. LOUD is the one knob: at volume 6 a
// hard strum peaks near 9000. Bass the cone cannot move is cut (two poles at 300 Hz); nothing is added.
static const float LOUD = 5.0f;
static volatile float toneHz = 0, toneAmp = 0;                          // test tone, bypasses everything: serial "tone <hz> <amp>"
static AUDIO_RAM void speakerStage(int16_t *io, int frames) {
  static float h1, h2, ph; const float A = .0385f;
  for (int f = 0; f < frames; f++) {
    float x = (io[f * 2] + io[f * 2 + 1]) * .5f; h1 += A * (x - h1); float y = x - h1; h2 += A * (y - h2); y = (y - h2) * LOUD;
    float a = y < 0 ? -y : y; if (a > 20000) { float o = a - 20000; a = 20000 + 8000 * o / (8000 + o); y = y < 0 ? -a : a; }   // never above 28000, about 1.2 W into 8 ohm
    if (toneHz > 0) { ph += toneHz / SYNTH_RATE; if (ph >= 1) ph -= 1; y = sinf(6.2831853f * ph) * toneAmp; }
    io[f * 2] = io[f * 2 + 1] = (int16_t)y;
  }
}
AUDIO_RAM void synthRender(int16_t *out, int frames) {
  using namespace syn;
  static float l[CHUNK], r[CHUNK], bl[CHUNK], br[CHUNK], raw[CHUNK]; synthInit();
  for (int done = 0; done < frames;) {
    int nf = frames - done < CHUNK ? frames - done : CHUNK; uint32_t end = now + nf;
    // take what is due, oldest first
    Ev due[32]; int nd = 0;
    SYNTH_LOCK();
    uint8_t sm = stopTagMask;
    if (sm) {
      for (int i = 0; i < 10; i++) if (sv[i].on && ((sm >> (sv[i].tag & 7)) & 1u)) sv[i].on = false;
      stopTagMask = 0;
    }
    for (int i = 0; i < nev && nd < 32;) if ((int32_t)(evs[i].at - end) < 0) { due[nd++] = evs[i]; for (int k = i + 1; k < nev; k++) evs[k - 1] = evs[k]; nev = nev - 1; } else i++;
    uint8_t c = cmd; cmd = 0; const Tune *ct = cTune; float cv = cVol, cs = cSpeed;
    SYNTH_UNLOCK();
    int dOff = 0, fOff = 0;
    for (int i = 0; i < nd; i++) {
      Ev &e = due[i]; int off = (int32_t)(e.at - now) > 0 ? (int)(e.at - now) : 0;
      if (e.kind == E_PLUCK) { strings::start(e.s, e.midi, e.vel, off); heard[heardN & 63] = { now + off, e.s, e.midi, e.vel }; heardN = heardN + 1; }
      else if (e.kind == E_BAND) strings::start(6 + e.s, e.midi, e.vel, off);
      else if (e.kind == E_DAMP) { for (int s = 0; s < 6; s++) if (e.s == 255 || e.s == s) strings::str[s].mute = true; }
      else if (e.kind == E_DRUM) { drumOn(e.s, e.vel); dOff = off; if (e.s == D_KICK) buzzOn(30, e.vel); }        // ponytail: drums landing in one 2 ms chunk share an offset
      else if (e.kind == E_BUZZ) buzzOn((int)e.midi, e.vel);
      else if (e.kind == E_SMP) { smpOn(e.s, e.vel, e.midi, off); if (e.s < 30 && e.s % 10 == 0) buzzOn(30, .9f); else if (e.s < 30 && e.s % 10 == 1) buzzOn(12, .25f); }   // kicks and snares of the three kits
      else if (e.kind == E_USMP) smpUserOn(ubox[e.s & 63], e.vel, e.midi, off);
      else { Patch p = PATCH[e.s]; p.f0 *= e.midi; p.f1 *= e.midi; fx[fxNext] = { true, p, 0, 0, 0 }; fxNext ^= 1; fOff = off; }
    }
    if (c == 2) { tOn = tFin = false; for (int s = 6; s < 12; s++) strings::str[s].mute = true; }
    if (c == 1) { tune = ct; tVol = cv > 1.2f ? 1.2f : cv; fpu = SYNTH_RATE * 15.0 / (ct->bpm * cs); tLen = (int64_t)(units(ct) * fpu); tPos = 0; tOn = true; tFin = false; for (int v = 0; v < 3; v++) tIdx[v] = tAt[v] = 0; }
    tuneStep(nf);

    strings::render(0, l, r, raw, nf); toneStage(l, r, nf);
    strings::render(1, bl, br, raw, nf);
    for (int f = 0; f < nf; f++) { l[f] += bl[f]; r[f] += br[f]; }
    roomStage(l, r, nf, toneSel == T_WOBBLE ? .16f : .07f);
    for (int f = 0; f < nf; f++) raw[f] = 0;
    drums(raw, dOff, nf); samples(raw, nf); effects(raw, fOff, nf); wheelsStage(raw, nf); buzzStep(nf); lightStep(nf);
    float m = recMute ? 0.0f : master;
    for (int f = 0; f < nf; f++) {
      if (recMute) { masterCur -= 1.0f / 64.0f; if (masterCur < 0.0f) masterCur = 0.0f; }
      else masterCur += (m - masterCur) * .002f;
      float g = 7400 * masterCur;
      out[(done + f) * 2] = (int16_t)limit((l[f] + raw[f]) * g); out[(done + f) * 2 + 1] = (int16_t)limit((r[f] + raw[f]) * g);
    }
    done += nf; now = end;
    SYNTH_LOCK(); if (!cmd) { sOn = tOn; sFin = tFin; sPos = tPos; sLen = tLen; sFpb = fpu * 4; sLoop = tune && tune->loop; } SYNTH_UNLOCK();
  }
}
#pragma GCC pop_options
