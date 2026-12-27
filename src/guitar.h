// A real guitar in ~100 lines: digital waveguide strings (Karplus-Strong family), two banks.
// Bank 0 = the player's six strings, each with two slightly detuned polarisations, so it beats and decays in two stages like steel.
// Bank 1 = the band (tunes), one polarisation. Any thread may call pluck()/damp(); everything else runs on the audio thread.
#pragma once
#include <math.h>
#include <string.h>
#include "game.h"
#ifdef SIM_BUILD
#define AUDIO_RAM
#else
#define AUDIO_RAM IRAM_ATTR
#endif
namespace strings {
static float RATE = 48000;                       // hw.h sets the rate the converter really runs at (48076.9 on the headphone output)
static const int MAXN = 616;                     // one period of E2 is 584 samples
struct Loop { float buf[MAXN]; int n, w; float ap, x1, y1, a, lp, rho; };
struct Str { Loop p[2]; int pols; float exc[MAXN]; int excPos, excN, off; float env, grip, last, fix; bool live, mute; };
static Str *str;                                 // 12: bank 0 = 0..5, bank 1 = 6..11
static uint32_t seed = 22222;
static inline float noise() { seed = seed * 1664525u + 1013904223u; return (int32_t)seed * (1.0f / 2147483648.0f); }

// Loop filter y += (1-a)(x-y): choose a so that 2 kHz dies in t2k seconds while the fundamental lasts t60.
static float lpGain(float a, float w) { return (1 - a) / sqrtf(1 - 2 * a * cosf(w) + a * a); }
static void tuneLoop(Loop &l, float f, float t60, float t2k) {
  float w = 6.2831853f * f / RATE, w2 = 6.2831853f * (2000 > 3 * f ? 2000 : 3 * f) / RATE, want = powf(0.001f, 1 / (f * t2k)), lo = 0, hi = 0.93f;
  for (int i = 0; i < 14; i++) { float m = (lo + hi) / 2; (lpGain(m, w2) / lpGain(m, w) > want ? lo : hi) = m; }
  l.a = lo; l.rho = powf(0.001f, 1 / (f * t60)) / lpGain(lo, w); if (l.rho > 0.99995f) l.rho = 0.99995f;
  float per = RATE / f - atan2f(lo * sinf(w), 1 - lo * cosf(w)) / w;        // the filter itself delays the loop
  int n = (int)(per - 0.5f); if (n > MAXN - 1) n = MAXN - 1; float d = per - n;   // d in 0.5..1.5 for the allpass
  float c = (1 - d) / (1 + d);
  for (int i = 0; i < 3; i++) { float ph = atan2f(sinf(w), c + cosf(w)) - atan2f(c * sinf(w), 1 + c * cosf(w)), e = d - ph / w; c -= e * 2 / ((1 + d) * (1 + d)); }
  l.ap = c;
  if (n != l.n) { memset(l.buf, 0, sizeof l.buf); l.w = 0; l.x1 = l.y1 = l.lp = 0; l.n = n; }
}
static void start(int i, float midi, float vel, int off) {   // off = samples into the block being rendered
  Str &q = str[i]; int s = i % 6; float v = vel < .05f ? .05f : vel > 1 ? 1 : vel;
  float f = 440 * powf(2, (midi - 69) / 12), up = sqrtf(440 * powf(2, (OPEN_STRING[s] - 69) / 12.0f) / f);   // fretted higher = dies sooner
  static const float T60[6] = { 11, 10, 9.5f, 9, 8, 7.5f }, T2K[6] = { 1.7f, 1.8f, 2.1f, 2.6f, 3.0f, 3.4f };
  q.pols = i < 6 ? 2 : 1; int n0 = q.p[0].n;
  tuneLoop(q.p[0], f, T60[s] * up * (q.pols == 2 ? .72f : .85f), T2K[s] * up);
  if (q.pols == 2) tuneLoop(q.p[1], f * 1.0009f, T60[s] * up * 1.35f, T2K[s] * up * 1.2f);
  // the pick: a push and its reflection from the bridge, rounded by the flesh/pick width, plus a bit of scrape
  int n = q.p[0].n; float pos = 0.13f + 0.03f * noise(), k = 0.07f + 0.42f * v * v, wid = 22 - 16 * v, lp = 0, lp2 = 0, mean = 0, pk = 1e-6f, tilt = 6.2831853f * (f * .9f + 90 + 260 * v) / RATE, bite = .4f + 1.1f * v;
  for (int j = 0; j < n; j++) {
    auto hump = [&](float c) { float u = (j - c) / wid; return u < -1 || u > 1 ? 0.0f : 0.5f + 0.5f * cosf(3.1415927f * u); };
    float x = hump(wid) - hump(wid + pos * n) + noise() * (0.05f + 0.10f * v) * (j < 200 ? 1 - j / 200.0f : 0);
    lp += k * (x - lp); lp2 += tilt * (lp - lp2); q.exc[j] = lp2 + bite * lp * tilt; mean += q.exc[j];   // tilt = 6 dB per octave, like a real string; bite = what is left of the pick
  }
  mean /= n; for (int j = 0; j < n; j++) { q.exc[j] -= mean * (j < 32 ? j / 32.0f : 1); if (fabsf(q.exc[j]) > pk) pk = fabsf(q.exc[j]); }
  float g = v / pk; for (int j = 0; j < n; j++) q.exc[j] *= g;
  q.excN = n; q.excPos = 0; q.off = off; q.live = true; q.mute = false; if (v > q.env) q.env = v;
  if (n != n0) q.fix = q.last;                                             // moved to another fret: glide the cut note to zero, no click
}
static AUDIO_RAM void run(Loop &l, float *out, int nf, float amp, const float *in, int nin, float grip0, float grip1) {
  float x1 = l.x1, y1 = l.y1, lp = l.lp, ap = l.ap, k = 1 - l.a, rho = l.rho, *b = l.buf, g = grip0, dg = (grip1 - grip0) / nf; int w = l.w, n = l.n;
  for (int f = 0; f < nf; f++) {
    float x = b[w], y = ap * (x - y1) + x1; x1 = x; y1 = y;                // fraction of a sample
    lp += k * (y - lp); float o = lp * rho * g; g += dg;
    if (f < nin) o += in[f];
    b[w] = o; if (++w == n) w = 0;
    out[f] += o * amp;
  }
  l.x1 = x1; l.y1 = y1; l.lp = lp; l.w = w;
}
static AUDIO_RAM void render(int bank, float *l, float *r, float *raw, int nf) {
  static const float PL[6] = { .58f, .55f, .52f, .48f, .45f, .42f };
  for (int f = 0; f < nf; f++) l[f] = r[f] = 0;
  for (int i = bank * 6; i < bank * 6 + 6; i++) {
    Str &q = str[i]; if (!q.live) continue;
    for (int f = 0; f < nf; f++) raw[f] = 0;
    int off = 0, nin = 0; const float *in = nullptr;
    if (q.excPos < q.excN) {
      off = q.off; q.off = 0; in = q.exc + q.excPos; nin = q.excN - q.excPos; if (nin > nf - off) nin = nf - off; q.excPos += nin;
    }
    // the pick touches the ringing string before it leaves it: old motion is squeezed out over one period, ramped at both ends
    float want = q.mute ? .55f : nin ? .35f : 1;
    for (int p = 0; p < q.pols; p++) {
      float amp = p ? .30f : q.pols == 2 ? .70f : .62f;
      if (off) run(q.p[p], raw, off, amp, nullptr, 0, q.grip, q.grip);
      run(q.p[p], raw + off, nf - off, amp, in, nin, q.grip, want);
    }
    q.grip = want; q.last = raw[nf - 1];
    if (q.fix != 0) { float d = q.fix; for (int f = off; f < nf; f++) { raw[f] += d; d *= .985f; } q.fix = fabsf(d) < 1e-4f ? 0 : d; q.last = raw[nf - 1]; }
    float pk = 0, a = PL[i % 6], b = 1 - a; for (int f = 0; f < nf; f++) { float y = raw[f]; l[f] += y * a; r[f] += y * b; if (y < 0) y = -y; if (y > pk) pk = y; }
    q.env = pk > q.env ? pk : q.env + (pk - q.env) * (nf * (1 / 2400.0f));
    if (q.env < 2e-4f && q.excPos >= q.excN) { q.live = false; q.env = q.last = 0; q.grip = 1; for (auto &lo : q.p) lo.n = 0; }
  }
}
static void begin() { if (!str) { str = (Str *)calloc(12, sizeof(Str)); for (int i = 0; i < 12; i++) str[i].grip = 1; } }
}  // namespace strings
float stringLevel(int s) { float e = s < 0 || s > 5 || !strings::str ? 0 : strings::str[s].env; return e > 1 ? 1 : e; }
float bandLevel(int s) { float e = s < 0 || s > 5 || !strings::str ? 0 : strings::str[6 + s].env; return e > 1 ? 1 : e; }
