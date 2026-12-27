// Which note is that? McLeod pitch method on 12 kHz mono, made for a guitar: 70..700 Hz. About 100 ms of sound per answer.
#pragma once
#include <math.h>
#include <stdint.h>
namespace pitch {
static const int RATE_ = 12000, WIN = 1024, LAG0 = 16, LAG1 = 180;    // 750 Hz .. 67 Hz
struct Found { float hz, clear, level; };                              // clear 0..1 = how sure; level = rms, 1 = full scale
static Found find(const int16_t *x) {                                  // x = WIN + LAG1 samples
  static float d[WIN + LAG1], n[LAG1 + 2]; const int N = WIN + LAG1; float mean = 0; for (int i = 0; i < N; i++) mean += x[i]; mean /= N;
  // keep 90 Hz .. 1.2 kHz: mains hum (60 Hz) and hiss both pull the answer away. Low E loses a little and is still loudest in its overtones.
  float e = 0, h1 = 0, h2 = 0, lo = 0; const float H = .046f, L = .47f;
  for (int i = 0; i < N; i++) { float v = (x[i] - mean) * (1 / 32768.0f); h1 += H * (v - h1); v -= h1; h2 += H * (v - h2); v -= h2; lo += L * (v - lo); d[i] = lo; e += lo * lo; }
  Found f = { 0, 0, sqrtf(e / N) }; if (f.level < .0008f) return f;
  float a = 0, b = 0; for (int i = 0; i < WIN; i++) a += d[i] * d[i]; b = a; float top = 0; bool dipped = false;
  for (int l = 1; l <= LAG1; l++) {
    b += d[l + WIN - 1] * d[l + WIN - 1] - d[l - 1] * d[l - 1]; if (l < LAG0 - 1) continue;
    float s = 0; for (int i = 0; i < WIN; i++) s += d[i] * d[i + l]; n[l] = 2 * s / (a + b + 1e-9f);
    if (n[l] < 0) dipped = true; if (dipped && n[l] > top) top = n[l];
  }
  if (top < .6f) return f; int at = 0; dipped = false;                 // the first peak that is nearly the best one: not an octave below
  for (int l = LAG0; l < LAG1; l++) { if (n[l] < 0) dipped = true; if (dipped && n[l] > .86f * top && n[l] >= n[l - 1] && n[l] > n[l + 1]) { at = l; break; } }
  if (!at) return f; float p = n[at - 1], q = n[at], r = n[at + 1], den = p - 2 * q + r, off = den < 0 ? .5f * (p - r) / den : 0; f.hz = RATE_ / (at + off); f.clear = q; return f;
}
}  // namespace pitch
