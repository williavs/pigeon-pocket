// chords: the library. Every root, fourteen kinds, a few places on the neck for each. Look it up, hear it, go and play it on a real one.
#pragma once
#include "zine.h"
#include "chordbook.h"
#include "synth.h"
#include "scores.h"
namespace lib {
struct Pick { uint8_t root, kind, n; };
struct Kept { uint8_t count; Pick p[8]; };
static Kept kept = { 8, { {9,1,0},{0,0,0},{2,0,0},{5,0,0},{9,1,0},{4,0,0},{9,1,0},{4,2,0} } };   // to start with: the one everybody learns first
static Pick cur = { 9, 1, 0 }; static bool loaded; static float t, amp[6], ph[6]; static int holdA, holdB, ab, rep, flash;
static const Shape &shape(const Pick &p) { const Entry &e = BOOK[p.root][p.kind]; return SHAPE[e.at + p.n % e.n]; }
static void midi(const Pick &p, uint8_t *m) { const Shape &s = shape(p); for (int i = 0; i < 6; i++) m[i] = s.fret[i] < 0 ? 0 : OPEN_STRING[i] + s.fret[i]; }
static void load() {
  if (loaded) return; loaded = true;
#ifndef SIM_BUILD
  scoresInit(); Kept k; if (scores_detail::prefs.getBytesLength("kept") == sizeof k) { scores_detail::prefs.getBytes("kept", &k, sizeof k); bool ok = k.count <= 8; for (int i = 0; ok && i < k.count; i++) ok = k.p[i].root < 12 && k.p[i].kind < KINDS && k.p[i].n < BOOK[k.p[i].root][k.p[i].kind].n; if (ok) kept = k; }
#endif
}
static void save() {
#ifndef SIM_BUILD
  scores_detail::prefs.putBytes("kept", &kept, sizeof kept);
#endif
}
static void say() { uint8_t m[6]; midi(cur, m); damp(-1); strum(syn::E_PLUCK, m, false, .92f, audioNow() + 480); rumble(70, .55f); }
static void begin() { load(); t = 0; holdA = holdB = ab = rep = flash = 0; for (float &a : amp) a = 0; setTone(T_WOOD); liveKeys(nullptr); say(); }
static void tick(const Input &in) {
  t += DT; if (flash) flash--;
  for (int i = 0; i < 6; i++) { float a = stringLevel(i); amp[i] = a > amp[i] ? a : amp[i] + (a - amp[i]) * .35f; ph[i] += .95f + .23f * i; if (ph[i] > 6.2831853f) ph[i] -= 6.2831853f; }
  if (in.held[K_A] && in.held[K_B]) { holdA = holdB = 99; if (++ab == 25) { damp(-1); leave(); } return; } ab = 0;
  int lr = in.hit[K_RIGHT] - in.hit[K_LEFT], ud = in.hit[K_DOWN] - in.hit[K_UP]; bool any = in.held[K_LEFT] || in.held[K_RIGHT] || in.held[K_UP] || in.held[K_DOWN];
  rep = any ? rep + 1 : 0; if (rep > 20 && rep % 6 == 0) { lr = in.held[K_RIGHT] - in.held[K_LEFT]; ud = in.held[K_DOWN] - in.held[K_UP]; }
  if (lr || ud) { cur.root = (cur.root + 12 + lr) % 12; cur.kind = (cur.kind + KINDS + ud) % KINDS; cur.n = 0; say(); }
  // A: hear it, keep holding to keep it. B: another place on the neck, keep holding to drop the last one kept
  if (in.hit[K_A]) { say(); holdA = 1; } else if (in.held[K_A] && holdA && holdA < 90 && ++holdA == 28) { if (kept.count == 8) memmove(kept.p, kept.p + 1, 7 * sizeof(Pick)), kept.count = 7; kept.p[kept.count++] = cur; save(); flash = 24; rumble(40, 1); drum(D_SNARE, .5f); } if (!in.held[K_A]) holdA = 0;
  if (in.held[K_B] && holdB < 90) { if (++holdB == 28 && kept.count) { kept.count--; save(); rumble(40, 1); drum(D_KICK, .7f); holdB = 99; } } else if (!in.held[K_B]) { if (holdB > 0 && holdB < 28) { cur.n = (cur.n + 1) % BOOK[cur.root][cur.kind].n; say(); } holdB = 0; }
}
static const int FX0 = 84, FRET = 25, STR0 = 18, GAP = 15; static int sy(int s) { return STR0 + (5 - s) * GAP; }
static void spell(int root, int m, char *o) {                               // the note by its place in the chord: the third of E is G#, never Ab
  static const uint8_t DEG[12] = { 0, 1, 1, 2, 2, 3, 4, 4, 4, 5, 6, 6 }, PC[7] = { 0, 2, 4, 5, 7, 9, 11 }; static const char L[] = "CDEFGAB";
  int iv = (m - root + 120) % 12, l = (int)(strchr(L, ROOT[root][0]) - L + DEG[iv]) % 7, d = (m - PC[l] + 126) % 12 - 6; *o++ = L[l]; for (; d > 0; d--) *o++ = '#'; for (; d < 0; d++) *o++ = 'b'; *o = 0;
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_MOSS; print(c, A_SHEET, 0, 0, in); const Shape &s = shape(cur); int hi = 0, lo = 99; for (int i = 0; i < 6; i++) { if (s.fret[i] > hi) hi = s.fret[i]; if (s.fret[i] > 0 && s.fret[i] < lo) lo = s.fret[i]; }
  int base = hi <= 5 ? 0 : lo - 1; char b[16];                              // base = the fret just left of the picture
  int cx = 27; printC(c, *A_CHORD[(ROOT[cur.root][0] - 'A')], cx, 30, in); snprintf(b, sizeof b, "%s%s", ROOT[cur.root] + 1, KIND[cur.kind]); if (*b) { int w = typeW(HEAD, b) + 9, x = w > 34 ? 5 : 34; tape(c, x, 44, w, 21, in[X_WHITE], cur.kind); type(c, HEAD, x + 5, 60, b, in[X_INK]); }
  type(c, TYPE, 5, 80, KIND_SAY[cur.kind], in[X_INK]); int n = BOOK[cur.root][cur.kind].n; for (int i = 0; i < n; i++) c.fillRect(6 + i * 9, 90, 6, 6, in[i == cur.n % n ? X_SPOT : X_K5]);
  for (int f = 0; f <= 5; f++) { int x = FX0 + f * FRET; for (int y = sy(5) - 5; y <= sy(0) + 5; y++) { dot(c, x, y, in[f || base ? X_K4 : X_INK], 32); if (!f && !base) { dot(c, x - 1, y, in[X_INK], 32); dot(c, x + 1, y, in[X_INK], 32); } } }
  for (int f = 1; f <= 5; f++) { int a = (base + f) % 12; if (a == 3 || a == 5 || a == 7 || a == 9) c.fillCircle(FX0 + f * FRET - FRET / 2, (sy(2) + sy(3)) / 2, 3, in[X_K5]); }
  if (base) { snprintf(b, sizeof b, "%d", base + 1); type(c, TYPE, FX0 + FRET / 2 - typeW(TYPE, b) / 2, sy(0) + 17, b, in[X_K3]); }
  int bar0 = -1, bar1 = -1; for (int i = 0; i < 6; i++) if (s.finger[i] == 1) { if (bar0 < 0) bar0 = i; bar1 = i; }
  for (int i = 0; i < 6; i++) {
    bool off = s.fret[i] < 0; float a = off ? 0 : amp[i]; int x0 = s.fret[i] > 0 ? FX0 + (s.fret[i] - base) * FRET - FRET / 2 : FX0; float th = 2.3f - .24f * i; uint16_t col = off ? in[X_K5] : a > .02f ? blend(in[X_INK], in[X_SPOT], (int)(a * 60 + 14) > 32 ? 32 : (int)(a * 60 + 14)) : in[X_INK];
    wire(c, FX0 - 8, x0, sy(i), 0, 0, th, off ? in[X_K5] : in[X_INK]); wire(c, x0, W + 24, sy(i), 8.5f * sqrtf(a), ph[i], th, col, 0, 211);
    if (off) type(c, TYPE, FX0 - 17, sy(i) + 3, "x", in[X_K3]); else { char nn[5]; spell(cur.root, OPEN_STRING[i] + s.fret[i], nn); bool r = (OPEN_STRING[i] + s.fret[i]) % 12 == cur.root; type(c, TYPE, 216, sy(i) + 4, nn, in[r ? X_SPOT : X_INK]); if (!s.fret[i]) c.drawCircle(FX0 - 13, sy(i), 3, in[X_INK]); }
  }
  if (bar1 > bar0) { int x = FX0 + (s.fret[bar0] - base) * FRET - FRET / 2; c.fillRect(x - 4, sy(bar1), 9, (bar1 - bar0) * GAP, in[X_INK]); }
  for (int i = 0; i < 6; i++) if (s.fret[i] > 0) { int x = FX0 + (s.fret[i] - base) * FRET - FRET / 2; c.fillCircle(x, sy(i), 6, in[X_INK]); if (s.finger[i]) { snprintf(b, sizeof b, "%d", s.finger[i]); type(c, TYPE, x - 3, sy(i) + 4, b, in[X_WHITE]); } }
  for (int i = 0; i < 8; i++) {                                             // what she kept
    int x = 5 + i * 29, w = 27; if (i >= kept.count) { c.drawFastHLine(x + 4, 122, w - 8, in[X_K4]); continue; } Pick &p = kept.p[i]; bool on = flash && i == kept.count - 1; tape(c, x, on ? 104 : 110, w, on ? 25 : 20, in[on ? X_SPOT : X_WHITE], i * 3); snprintf(b, sizeof b, "%s", ROOT[p.root]); int e = type(c, TYPE, x + 3, 120, b, in[X_INK]); (void)e; if (*KIND[p.kind]) type(c, TYPE, x + 3, 129, KIND[p.kind], in[X_K3], 0, x + w);
  }
  if (t < 4.5f && t > .6f) label(c, 92, 84, "hold A to keep it", in[X_SPOT], in[X_INK], 4); else if (t < 9 && t > 4.5f) label(c, 92, 84, "B: other shapes", in[X_SPOT], in[X_INK], 5);
}
static bool over() { return false; } static int score() { return 0; }
static Input bot() { Input in = {}; int k = (int)(t * 50); if (k % 70 == 30) in.hit[k % 210 < 70 ? K_RIGHT : k % 210 < 140 ? K_DOWN : K_A] = true; return in; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_CHORDS, x, 0, INKS_MOSS); }
}  // namespace lib
static const Game APP_CHORDS = { "chords", "all of them", nullptr, lib::begin, lib::tick, lib::draw, lib::over, lib::score, lib::bot, lib::poster, true, 0 };
