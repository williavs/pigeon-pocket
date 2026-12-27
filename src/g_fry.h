// fry: two pigeons, one fry. When the fry lands, first beak wins. Bottle caps and leaves are not food.
// Two players on one device: any arrow = left bird, A or B = right bird. Alone, the right bird is a pigeon with a reputation.
#pragma once
#include "zine.h"
#include "synth.h"
namespace fry {
enum { ASKING, WAIT, DROP, EAT, WON }; enum { FRY, CAP, LEAF };
static int st, stT, two, what, winner, won[2], ms, ab, best, foul; static float t, y; static uint32_t landed; static int waitT, birdMs, level; static bool eaten; static const char *line;
static void next() { st = WAIT; stT = 0; waitT = 50 + rnd(130); what = rnd(100) < 68 ? FRY : 1 + rnd(2); y = -30; eaten = false; foul = 0; birdMs = 430 - level * 34 + (int)rnd(90) - 45; if (birdMs < 150) birdMs = 150; }
static void begin() { t = 0; st = ASKING; stT = ab = 0; won[0] = won[1] = 0; best = 0; level = 0; two = 1; setTone(T_WOBBLE); liveKeys(nullptr); }
static void coo(float p) { syn::pushAt(audioNow(), syn::E_SFX, SFX_BACK, p * 1.1f, 1); syn::pushAt(audioNow() + 5200, syn::E_SFX, SFX_JUMP, p * 1.0f, 1); }
static void end(int w, const char *say) { winner = w; line = say; won[w]++; st = EAT; stT = 0; eaten = true; drum(D_SNARE, .8f); coo(w ? .8f : 1.1f); if (won[w] == 5) { rumble(300, 1); for (int s = 0; s < 6; s++) pluck(s, OPEN_STRING[s] + (s == 1 || s == 2 ? 2 : s == 3 ? 1 : 0), .8f, s * 30); } else rumble(60, .8f); }
static void peck(int who) {
  if (st == WAIT || (st == DROP && what != FRY)) { foul = who + 1; end(!who, st == WAIT ? "too early" : what == CAP ? "that's a bottle cap" : "that's a leaf"); return; }
  if (st == DROP) { ms = (int)((int32_t)(audioNow() - landed) / 48); if (ms < 1) ms = 1; static char b[24]; snprintf(b, sizeof b, "%d ms", ms); if ((!who || two) && (!best || ms < best)) best = ms; if (!who && !two) level++; end(who, b); }
}
static void tick(const Input &in) {
  t += DT; stT++; if (in.held[K_A] && in.held[K_B]) { if (++ab == 40) { damp(-1); leave(); return; } } else ab = 0;
  bool l = in.hit[K_LEFT] || in.hit[K_RIGHT] || in.hit[K_UP] || in.hit[K_DOWN], r = in.hit[K_A] || in.hit[K_B];
  if (st == ASKING) { if (in.hit[K_LEFT] || in.hit[K_RIGHT] || in.hit[K_UP] || in.hit[K_DOWN]) { two ^= 1; drum(D_TICK, .7f); rumble(20, .5f); } if (in.hit[K_A] && stT > 10) { drum(D_KICK, .8f); next(); } return; }
  if (st == WAIT) { if (stT == waitT) { st = DROP; stT = 0; landed = audioNow() + LATENCY_FRAMES; if (what == FRY) { drum(D_KICK, 1); drum(D_SNARE, .8f); sfx(SFX_BONUS); } else { drum(D_HAT, .8f); drum(D_TICK, .4f); } } }
  if (st == EAT && !foul) backLight(winner ? INKS_PLUM[X_SPOT] : INKS_BLUE[X_SPOT], stT < 30 ? 1 : .5f);   // the winner's colour
  if (st == WAIT || st == DROP) { if (l) { peck(0); return; } if (two && r) { peck(1); return; } if (!two && r) { peck(0); return; } }
  if (st == DROP) { if (what != FRY && stT > 60) next(); else if (what == FRY && !two && stT * 20 >= birdMs) { ms = birdMs; static char b[24]; snprintf(b, sizeof b, "%d ms. it's a pigeon", ms); end(1, b); } else if (stT > 150) next(); }
  if (st == EAT && stT > 85) { if (won[winner] >= 5) { st = WON; stT = 0; } else next(); }
  if (st == WON && stT > 30 && in.hit[K_A]) { won[0] = won[1] = 0; level = 0; next(); } else if (st == WON && stT > 30 && in.hit[K_B]) { st = ASKING; stT = 0; }
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_ALL; int g = 112; c.fillRect(0, 0, 120, g, in[X_INK]); c.fillRect(120, 0, 120, g, in[X_PAPER]); shade(c, 0, 40, 120, g - 40, in[X_S1], .30f); shade(c, 120, 40, 120, g - 40, in[X_K5], .20f); c.fillRect(0, g, W, H - g, in[X_DUSK]);
  static const Art *L[5] = { &A_DUEL0, &A_DUEL1, &A_DUEL2, &A_DUEL3, &A_DUEL4 }, *R[5] = { &A_DUELB0, &A_DUELB1, &A_DUELB2, &A_DUELB3, &A_DUELB4 };
  int p[2] = { 0, 0 }, dx[2] = { 0, 0 }; int k = step9(t);
  for (int i = 0; i < 2; i++) { if (st == WAIT || st == DROP) p[i] = (hash2(k / 5, i) % 9 == 0) ? 4 : 1; else if (st == ASKING) p[i] = hash2(k / 6, i) % 4 == 0 ? 4 : 0; else if (st == EAT) { p[i] = i == winner ? (stT < 16 && !foul ? 2 : 3) : stT < 14 && foul == i + 1 ? 2 : 4; if (i == winner && stT < 16 && !foul) dx[i] = 16; } else p[i] = i == winner ? 3 : 4; }
  print(c, *L[p[0]], 6 + dx[0], g - 58 + (k + 1 & 7 ? 0 : -1), in); if (two || st != ASKING) printF(c, *R[p[1]], W - 6 - 81 - dx[1], g - 58 + (k & 7 ? 0 : -1), in);
  if (st == DROP) { const Art &a = what == FRY ? A_FRY : what == CAP ? A_CAP : A_LEAF; float u = stT < 5 ? (5 - stT) * 14 : 0; print(c, a, 120 - a.w / 2, g - a.h + 3 - (int)u, in); }
  for (int i = 0; i < 2; i++) for (int j = 0; j < won[i]; j++) print(c, A_FRY, i ? W - 16 - j * 11 : 5 + j * 11, 3, in, 0, W);
  if (st == ASKING) { label(c, 74, 34, two ? "two of you" : "just you", in[X_SPOT], in[X_INK], two); keyMark(c, K_LEFT, 66, 41, in[X_PAPER]); keyMark(c, K_RIGHT, 156, 41, in[X_INK]); label(c, 8, 116, two ? "arrows" : "any button", in[X_WHITE], in[X_INK], 1); if (two) label(c, 176, 116, "A or B", in[X_WHITE], in[X_INK], 4); label(c, 98, 58, "A go", in[X_WHITE], in[X_INK], 2); }
  else if (st == EAT) { int w = typeW(TYPE, line) + 10; label(c, 120 - w / 2, 34, line, in[foul ? X_SPOT : X_WHITE], in[X_INK], stT / 6 % 3); }
  else if (st == WON) { const char *s = winner ? (two ? "right bird eats" : "the pigeon eats") : "left bird eats"; int w = typeW(HEAD, s) + 16; tape(c, 120 - w / 2, 30, w, 25, in[X_SPOT], 4); type(c, HEAD, 128 - w / 2, 50, s, in[X_INK]); char b[32]; if (best) { snprintf(b, sizeof b, "fastest %d ms", best); label(c, 72, 58, b, in[X_WHITE], in[X_INK], 5); } label(c, 78, 116, "A again   B out", in[X_WHITE], in[X_INK], 3); }
  else if (stT < 40 && won[0] + won[1] == 0) label(c, 62, 116, "wait for the fry", in[X_WHITE], in[X_INK], 6);
}
static bool over() { return false; } static int score() { return 0; }
static Input bot() { Input i = {}; if (st == ASKING) i.hit[K_A] = stT == 30; else if (st == DROP && stT == 14 + (int)(landed % 9)) i.hit[landed & 1024 ? K_LEFT : K_B] = what == FRY || landed % 7 == 0; else if (st == WON) i.hit[K_A] = stT == 60; return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_FRY, x, 0, INKS_ALL); }
}  // namespace fry
static const Game APP_FRY = { "fry", "two birds, one fry", nullptr, fry::begin, fry::tick, fry::draw, fry::over, fry::score, fry::bot, fry::poster, true, 0 };
