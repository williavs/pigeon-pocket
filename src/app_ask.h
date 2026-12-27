// ask: say a question out loud, press A. The pigeon knows. It does not care.
#pragma once
#include "zine.h"
#include "synth.h"
namespace ask {
static const char *SAID[] = { "no.", "yes. unfortunately.", "ask again with a fry.", "that's a you problem.", "obviously.", "i saw what you did.", "yes. bring a jacket.", "yes, but wear black.", "absolutely not.", "who told you.",
  "it was never about that.", "do it. write a song about it.", "text them back first.", "sleep on it.", "the wire says yes.", "the wire says no.", "you already know.", "i'm a pigeon.", "after midterms.", "louder.",
  "only on a tuesday.", "drop D. then yes.", "let it ring.", "that's not a question.", "yes. tell no one.", "in this weather? no.", "make it weirder.", "keep the first version.", "ask the bass player.", "start over. but worse.",
  "your uncle says yes.", "your uncle is wrong.", "turn it up.", "it's done. stop fixing it.", "sure.", "coo.", "they can tell.", "nobody can tell.", "cut your own hair.", "do not cut your hair." };
static const int N = sizeof SAID / sizeof *SAID; enum { IDLE, THINK, SPEAK }; static int st, stT, ab, now = -1, seen[12], ns, waitT; static float t;
static void begin() { st = IDLE; stT = ab = 0; t = 0; setTone(T_WOBBLE); liveKeys(nullptr); }
static void coo(float p, float ms) { uint32_t a = audioNow() + (uint32_t)(ms * 48); syn::pushAt(a, syn::E_SFX, SFX_JUMP, p * .95f, 1); syn::pushAt(a + 6200, syn::E_SFX, SFX_BACK, p * 1.25f, 1); syn::pushAt(a + 11500, syn::E_SFX, SFX_BACK, p, 1); syn::pushAt(a + 6200, syn::E_BUZZ, 0, 90, .5f); }
static void tick(const Input &in) {
  t += DT; stT++; if (in.held[K_A] && in.held[K_B]) { if (++ab == 25) { leave(); return; } } else ab = 0;
  bool any = false; for (bool h : in.hit) any |= h;
  if (any && st != THINK) { st = THINK; stT = 0; waitT = 55 + rnd(50); bool again; do { now = rnd(N); again = false; for (int i = 0; i < ns; i++) again |= seen[i] == now; } while (again); if (ns == 12) memmove(seen, seen + 1, 11 * sizeof *seen), ns = 11; seen[ns++] = now; coo(.9f + rndf(0, .2f), 0); }
  if (st == THINK) backLight(INKS_BLUE[X_SPOT], .55f + .25f * sinf(stT * .09f)); else if (st == SPEAK && stT < 40) backLight(INKS_EMBER[X_SPOT], 1);
  if (st == THINK) { if (stT % 14 == 0) { rumble(16, .2f); drum(D_TICK, .25f); } if (stT >= waitT) { st = SPEAK; stT = 0; rumble(160, 1); drum(D_KICK, .9f); static const uint8_t CH[6] = { 0, 45, 52, 57, 60, 64 }; for (int s = 1; s < 6; s++) pluck(s, CH[s], .6f, s * 22); } }
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_ALL; c.fillScreen(in[X_INK]); float cx = 176, cy = 58, turn = st == THINK ? t * 1.4f : t * .08f;
  for (int y = 0; y < H; y += 1) for (int x = 0; x < W; x += 1) { if ((x + y * 2) % 4 || y % 2) continue; float dx = x - cx, dy = y - cy, a = atan2f_(dy, dx) * 2.2282f + turn * 2; int k = (int)floorf(a); if (k & 1) { uint16_t *p = c.getBuffer() + y * W + x; *p = in[X_S5]; if (x + 1 < W) p[1] = in[X_S5]; if (y + 1 < H) p[W] = in[X_S5]; } }
  static const Art *P[5] = { &A_ASK0, &A_ASK1, &A_ASK2, &A_ASK3, &A_ASK4 }; int k = step9(t), p = 0; if (st == THINK) p = 1 + (stT / 13 & 1); else if (st == SPEAK && stT < 30) p = stT / 5 & 1 ? 4 : 0; else if (hash2(k / 2, 3) % 11 == 0) p = 3; else if (hash2(k / 14, 8) % 3 == 0) p = 1 + (k / 14 & 1);
  print(c, *P[p], 126, H - A_ASK0.h + 2 + (st == THINK && stT / 13 & 1), in);
  if (st == IDLE) { label(c, 8, 26, "ask it something", in[X_WHITE], in[X_INK], 1); label(c, 8, 44, "out loud", in[X_WHITE], in[X_INK], 2); label(c, 8, 70, "then press", in[X_SPOT], in[X_INK], 3); }
  else if (st == THINK) { for (int i = 0; i <= stT / 14 % 4 && i < 3; i++) c.fillRect(14 + i * 16, 60, 8, 8, in[X_WHITE]); }
  else {                                                                     // the answer, one word at a time, on strips of paper
    char w[40]; strlcpy_(w, SAID[now], sizeof w); int x = 8, y = 14, n = 0; int show = stT / 5 + 1; for (char *q = strtok(w, " "); q && n < show; q = strtok(nullptr, " "), n++) { int ww = typeW(HEAD, q) + 14; if (x > 8 && x + ww > 128) { x = 8; y += 27; } bool hot = hash2(n, now) % 4 == 0; tape(c, x, y + (int)(hash2(n, now + 5) % 3), ww, 24, in[hot ? X_SPOT : X_WHITE], n + now); type(c, HEAD, x + 7, y + 19 + (int)(hash2(n, now + 5) % 3), q, in[X_INK]); x += ww + 2; }
  }
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { Input i = {}; i.hit[K_A] = st != THINK && stT == 90; return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_ASK, x, 0, INKS_ALL); }
}  // namespace ask
static const Game APP_ASK = { "ask", "the pigeon knows", nullptr, ask::begin, ask::tick, ask::draw, ask::over, ask::score, ask::bot, ask::poster, true, 0 };
