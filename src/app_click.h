// click: a metronome. Out loud, or silent with the whole screen as the beat.
#pragma once
#include "app_chords.h"
namespace click {
static int bpm = 96, per = 4, mode, ab, rep, nTap; static bool on; static uint32_t next, tap[5]; static int beat, shown; static float t, since; static bool loaded;
static uint32_t len() { return (uint32_t)(48000 * 60 / bpm); }
static void save() {
#ifndef SIM_BUILD
  scores_detail::prefs.putInt("clk", bpm | per << 8 | mode << 12);
#endif
}
static void go(bool y) { on = y; if (y) { next = audioNow() + 2400; beat = 0; shown = per - 1; since = 9; } else save(); }
static void begin() {
#ifndef SIM_BUILD
  if (!loaded) { scoresInit(); int v = scores_detail::prefs.getInt("clk", 0); if ((v & 255) >= 40 && (v & 255) <= 240 && (v >> 8 & 15) >= 1 && (v >> 8 & 15) <= 7 && v >> 12 < 3) { bpm = v & 255; per = v >> 8 & 15; mode = v >> 12; } }
#endif
  loaded = true; t = 0; ab = rep = nTap = 0; liveKeys(nullptr); go(true);
}
static void tick(const Input &in) {
  t += DT; since += DT; uint32_t now = audioNow();
  if (in.held[K_A] && in.held[K_B]) { if (++ab == 25) { save(); on = false; leave(); } } else ab = 0;
  if (on) {
    while ((int32_t)(next - now) < 2900) { bool one = beat == 0; if (mode != 1) { syn::pushAt(next, syn::E_DRUM, D_TICK, 0, one ? 1 : .55f); if (one) syn::pushAt(next, syn::E_DRUM, D_SNARE, 0, .30f); } next += len(); beat = (beat + 1) % per; }
    int32_t d = (int32_t)(now - LATENCY_FRAMES - (next - len())); int b = (beat + per - 1) % per; while (d < 0) { d += len(); b = (b + per - 1) % per; } if (b != shown || d / 48000.0f < since) { shown = b; since = 0; lightTap(b == 0 ? 1 : .72f); } else since = d / 48000.0f;   // a little fuller on the one
  }
  int d = in.hit[K_RIGHT] - in.hit[K_LEFT]; bool h = in.held[K_LEFT] != in.held[K_RIGHT]; rep = h ? rep + 1 : 0; if (rep > 22 && rep % (rep > 80 ? 1 : 3) == 0) d = in.held[K_RIGHT] ? 1 : -1;
  if (d) bpm = bpm + d < 40 ? 40 : bpm + d > 240 ? 240 : bpm + d;
  if (in.hit[K_UP]) { per = per % 7 + 1; if (beat >= per) beat = 0; } if (in.hit[K_DOWN]) { mode = (mode + 1) % 3; }
  if (in.hit[K_A] && !in.held[K_B]) go(!on);
  if (in.hit[K_B] && !in.held[K_A]) {                                       // tap along: the average of the last four gaps
    if (nTap && now - tap[nTap - 1] > 96000) nTap = 0; if (nTap == 5) { memmove(tap, tap + 1, 4 * sizeof *tap); nTap = 4; } tap[nTap++] = now; if (nTap > 1) { int v = (int)(48000.0f * 60 * (nTap - 1) / (tap[nTap - 1] - tap[0]) + .5f); bpm = v < 40 ? 40 : v > 240 ? 240 : v; } on = true; next = now + len(); beat = 1 % per; shown = 0; since = 0; if (mode != 1) drum(D_TICK, 1); lightTap(1);
  }
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_PLUM; print(c, A_SHEET, 0, 0, in); char b[12]; bool down = on ? since < .11f : false;
  // no full-screen flashing: the foot, the square and a bar that slides are enough, at any speed
  if (on && mode != 2) { float u = since * bpm / 60.0f; if (u > 1) u = 1; int x = (int)((shown & 1 ? 1 - u : u) * (W - 26)); c.fillRect(x, 128, 26, 5, in[shown ? X_K3 : X_SPOT]); }
  if (down) { int r = 10 + (int)(since * 420); for (int k = 0; k < 2; k++) { int q = r + k * 9; for (int a = -34; a < 35; a++) { float u = a * .024f; dot(c, 88 + (int)(q * cosf(u)), 96 + (int)(q * sinf(u)), in[X_SPOT], 26 - (int)(since * 160)); } } }
  print(c, down ? A_FOOT1 : A_FOOT0, 0, 120 - 74, in); c.fillRect(0, 119, 104, 3, in[X_INK]);
  snprintf(b, sizeof b, "%d", bpm); int w = typeW(BIG, b); type(c, BIG, 172 - w / 2 + 2, 52, b, in[X_SPOT]); type(c, BIG, 172 - w / 2, 50, b, in[X_INK]); keyMark(c, K_LEFT, 124, 36, in[X_K3]); keyMark(c, K_RIGHT, 220, 36, in[X_K3]);
  for (int i = 0; i < per; i++) { int x = 172 - per * 8 + i * 16; bool h = on && i == shown; c.fillRect(x + (h ? 0 : 2), h ? 62 : 65, h ? 13 : 9, h ? 15 : 9, in[h ? X_SPOT : i ? X_K4 : X_INK]); }
  static const char *M[3] = { "hear it, see it", "see it", "hear it" }; label(c, 112, 86, M[mode], in[X_INK], in[X_PAPER], mode); type(c, TYPE, 114, 116, on ? "A stop   B tap" : "A go     B tap", in[X_K3]);
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { Input i = {}; int k = (int)(t * 50); if (k % 90 == 40) i.hit[k % 180 < 90 ? K_RIGHT : K_UP] = true; return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_CLICK, x, 0, INKS_PLUM); }
}  // namespace click
static const Game APP_CLICK = { "click", "it does not rush", nullptr, click::begin, click::tick, click::draw, click::over, click::score, click::bot, click::poster, true, 0 };
