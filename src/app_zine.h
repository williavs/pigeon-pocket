// zine: scissors and glue. Four pages, everything on this thing is a sticker, and there is a whole alphabet. What she makes becomes the screen
// it shows when nobody is touching it.
#pragma once
#include "zine.h"
#include "synth.h"
#include "scores.h"
namespace zine {
struct Bit { uint8_t id, ink; int16_t x, y; }; static const int MAXB = 60; struct Sheet { uint8_t n, tint; Bit b[MAXB]; };
static Sheet pg[4]; static int cur, id = 26, ink, set, ab, rep, holdB, stuck, helpT; static float x = 120, y = 60, t; static bool loaded, usedB, dirty;
static const Art *const PIC[] = { &A_BURST, &A_EYE, &A_HAND, &A_STRIP, &A_BIT, &A_TREE, &A_BIRD0, &A_BIRD1, &A_BIRD2, &A_BODY0, &A_BODY3, &A_BODY6, &A_DECK1, &A_CONE, &A_HYDRANT, &A_CART, &A_HOLE1, &A_MOON, &A_FOOT1, &A_LEDGE, &A_RAIL, &A_SNOW };
static const int NP = sizeof PIC / sizeof *PIC; static const Inks INK5[6] = { INKS_EMBER, INKS_MARIGOLD, INKS_MOSS, INKS_BLUE, INKS_PLUM, INKS_EMBER };
static const Art &pic(int i) { return i < 26 ? *A_ABC[i] : *PIC[i - 26]; }
static void load() {
  if (loaded) return; loaded = true;
#ifndef SIM_BUILD
  scoresInit(); if (scores_detail::prefs.getBytesLength("zine") == sizeof pg) scores_detail::prefs.getBytes("zine", pg, sizeof pg); for (Sheet &q : pg) { if (q.n > MAXB) q.n = 0; for (int i = 0; i < q.n; i++) if (q.b[i].id >= 26 + NP || q.b[i].ink > 4) { q.n = 0; break; } }
#endif
}
static void save() {
#ifndef SIM_BUILD
  if (dirty) scores_detail::prefs.putBytes("zine", pg, sizeof pg);
#endif
  dirty = false;
}
static int filled() { load(); int n = 0; for (Sheet &q : pg) n += q.n > 2; return n; }
static void page(GFXcanvas16 &c, int k) { print(c, A_SHEET, 0, 0, INKS_EMBER); for (int i = 0; i < pg[k].n; i++) { const Bit &b = pg[k].b[i]; printC(c, pic(b.id), b.x, b.y, INK5[b.ink]); } }
static void show(GFXcanvas16 &c, float t) { int k = (int)(t / 8) % 4; for (int i = 0; i < 4 && pg[k].n <= 2; i++) k = (k + 1) & 3; page(c, k); }   // the idle screen
static void begin() { load(); t = 0; ab = rep = holdB = stuck = 0; helpT = 0; setTone(T_WOBBLE); liveKeys(nullptr); }
static void tick(const Input &in) {
  t += DT; helpT++; if (stuck) stuck--; if (stuck) backLight(INK5[ink][X_SPOT], 1);   // the ink in her hand if (in.held[K_A] && in.held[K_B]) { usedB = true; if (++ab == 25) { save(); leave(); } return; } ab = 0;
  if (in.hit[K_B]) usedB = false;
  if (in.held[K_B]) {
    holdB++; Sheet &q = pg[cur];
    if (in.hit[K_LEFT]) { if (q.n) { q.n--; dirty = true; drum(D_HAT, .8f); rumble(20, .4f); } usedB = true; }                       // peel it off
    if (in.hit[K_RIGHT]) { id = id < 26 ? 26 : 0; usedB = true; drum(D_TICK, .5f); } if (in.hit[K_UP]) { ink = (ink + 1) % 5; usedB = true; pluck(3, 55 + ink * 2, .5f); } if (in.hit[K_DOWN]) { save(); cur = (cur + 1) & 3; usedB = true; drum(D_SNARE, .5f); } return;
  }
  if (holdB) { if (!usedB && holdB < 20) { id = id < 26 ? (id + 1) % 26 : 26 + (id - 25) % NP; drum(D_TICK, .4f); rumble(10, .2f); } holdB = 0; }
  int dx = in.held[K_RIGHT] - in.held[K_LEFT], dy = in.held[K_DOWN] - in.held[K_UP]; rep = dx || dy ? rep + 1 : 0; float v = rep < 8 ? (rep == 1 ? 1 : 0) : rep < 30 ? 1.4f : 3.2f; x += dx * v; y += dy * v; x = x < 0 ? 0 : x > W ? W : x; y = y < 0 ? 0 : y > H ? H : y;
  if (in.hit[K_A] && pg[cur].n < MAXB) { pg[cur].b[pg[cur].n++] = { (uint8_t)id, (uint8_t)ink, (int16_t)x, (int16_t)y }; dirty = true; stuck = 8; backLight(INK5[ink][X_SPOT], 1); drum(D_KICK, .7f); drum(D_TICK, .5f, 20); rumble(40, .9f); }
}
static void draw(GFXcanvas16 &c) {
  Inks in = INK5[ink]; page(c, cur); const Art &a = pic(id); if (!stuck) { int lift = 3 + (step9(t) / 3 & 1); int X = (int)x - a.w / 2, Y = (int)y - a.h / 2; static const uint16_t G = INKS_EMBER[X_K4], SH[16] = { 0, G, G, G, G, G, G, G, G, G, G, G, G, G, G, G }; print(c, a, X + lift, Y + 3, SH); print(c, a, X - 1, Y - lift, in); }   // held just above the paper
  if (holdB > 6) { static const char *H[4] = { "peel off", "letters / pictures", "ink", "next page" }; static const int KY[4] = { K_LEFT, K_RIGHT, K_UP, K_DOWN }; for (int i = 0; i < 4; i++) { int w = typeW(TYPE, H[i]) + 22; tape(c, 6, 8 + i * 19, w, 16, INKS_EMBER[i == 2 ? X_WHITE : X_INK], i); if (i == 2) for (int k = 0; k < 5; k++) c.fillRect(56 + k * 11, 12 + i * 19, k == ink ? 9 : 6, 8, INK5[k][X_SPOT]); keyMark(c, KY[i], 15, 16 + i * 19, INKS_EMBER[i == 2 ? X_INK : X_PAPER]); type(c, TYPE, 24, 20 + i * 19, H[i], INKS_EMBER[i == 2 ? X_INK : X_PAPER]); } if (1) c.fillRect(50, 47, 62, 14, INKS_EMBER[X_WHITE]); for (int k = 0; k < 5; k++) c.fillRect(52 + k * 12, k == ink ? 47 : 50, 10, k == ink ? 13 : 8, INK5[k][X_SPOT]); }
  else if (helpT < 260 && pg[cur].n < 3) label(c, 24, 118, helpT < 130 ? "A sticks it.  B: next piece" : "hold B: letters, ink, pages", in[X_INK], in[X_PAPER], 1);
  char b[8]; snprintf(b, sizeof b, "%d/4", cur + 1); type(c, TYPE, W - 26, 12, b, in[X_K3]);
}
static bool over() { return false; } static int score() { return 0; }
static Input bot() { Input i = {}; int k = (int)(t * 50); int w = k / 40 % 5; if (w < 2) i.held[(int[]){ K_LEFT, K_UP, K_RIGHT, K_DOWN }[hash2(k / 40, 2) & 3]] = true; else if (k % 40 == 5) i.hit[K_A] = w == 2; if (w == 3 && k % 40 > 5 && k % 40 < 12) { i.held[K_B] = true; i.hit[K_B] = k % 40 == 6; } if (w == 4 && k % 40 > 5 && k % 40 < 20) { i.held[K_B] = true; i.hit[K_B] = k % 40 == 6; i.hit[hash2(k / 40, 1) & 1 ? K_RIGHT : K_UP] = k % 40 == 10; } return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_ZINE, x, 0, INKS_ALL); }
}  // namespace zine
static const Game APP_ZINE = { "zine", "scissors and glue", nullptr, zine::begin, zine::tick, zine::draw, zine::over, zine::score, zine::bot, zine::poster, true, 0 };
