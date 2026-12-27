// read me: how to hold it, and three places on the web. Point a phone at the squares.
#pragma once
#include "zine.h"
#include "synth.h"
#include "qr.h"
namespace readme {
struct Card { const Qr *qr; const char *head, *a, *b, *c; Inks in; };
static const Card CARD[] = {
  { nullptr, "", "", "", "", INKS_MARIGOLD },
{ &QR_HOW, "how to", "every app", "and button,", "in pictures", INKS_BLUE },
  { &QR_CODE, "change it", "all the code.", "it's yours", "to mess with", INKS_MOSS },
  { &QR_FIX, "broke it?", "one button", "on a computer", "fixes it", INKS_EMBER } };
static const int N = sizeof CARD / sizeof *CARD; static int at, ab; static float t;
static void begin() { at = ab = 0; t = 0; setTone(T_WOOD); liveKeys(nullptr); }
static void tick(const Input &in) {
  t += DT; if (in.held[K_A] && in.held[K_B]) { if (++ab == 25) leave(); return; } ab = 0;
  int d = in.hit[K_RIGHT] + in.hit[K_DOWN] + in.hit[K_A] - in.hit[K_LEFT] - in.hit[K_UP] - in.hit[K_B]; if (d) { at = (at + N + (d > 0 ? 1 : -1)) % N; pluck(3, 55 + at * 4, .6f); }
}
static void draw(GFXcanvas16 &c) {
  const Card &k = CARD[at]; Inks in = k.in; print(c, A_SHEET, 0, 0, in); char b[8];
  if (!k.qr) {
    type(c, HEAD, 10, 25, "how to hold it", in[X_INK]); static const char *const W[4] = { "flip and move", "open, play, yes", "the other thing", "get out of anything" };
    for (int i = 0; i < 4; i++) { int y = 36 + i * 20; if (!i) { tape(c, 10, y, 62, 17, in[X_INK], i); static const uint8_t K[4] = { K_LEFT, K_UP, K_DOWN, K_RIGHT }; for (int j = 0; j < 4; j++) keyMark(c, K[j], 20 + j * 14, y + 8, in[X_PAPER]); } else { static const char *const L[4] = { "", "A", "B", "hold A+B" }; tape(c, 10, y, 62, 17, in[i == 3 ? X_SPOT : X_INK], i); type(c, TYPE, 41 - typeW(TYPE, L[i]) / 2, y + 12, L[i], in[i == 3 ? X_INK : X_PAPER]); } type(c, TYPE, 82, y + 12, W[i], in[X_INK]); }
    label(c, 10, 118, "B in the menu: loud and light", in[X_WHITE], in[X_INK], 3);
  } else {
    int n = k.qr->n, px = 4, w = n * px + 16, x0 = W - w - 5, y0 = (H - w) / 2; if (y0 < 0) y0 = 0; c.fillRect(x0, y0, w, w, 0xFFFF);   // pure black on white: phones want contrast, not style
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (k.qr->row[y] >> (n - 1 - x) & 1) c.fillRect(x0 + 8 + x * px, y0 + 8 + y * px, px, px, 0x0000);
    tape(c, 5, 8, typeW(HEAD, k.head) + 12, 25, in[X_SPOT], at); type(c, HEAD, 11, 28, k.head, in[X_INK]); type(c, TYPE, 8, 54, k.a, in[X_INK]); type(c, TYPE, 8, 69, k.b, in[X_INK]); type(c, TYPE, 8, 84, k.c, in[X_INK]);
  }
  snprintf(b, sizeof b, "%d/%d", at + 1, N); if (k.qr) { keyMark(c, K_LEFT, 12, 122, in[X_K3]); type(c, TYPE, 20, 126, b, in[X_K3]); keyMark(c, K_RIGHT, 52, 122, in[X_K3]); } else type(c, TYPE, W - 26, 14, b, in[X_K3]);
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { Input i = {}; i.hit[K_RIGHT] = (int)(t * 50) % 150 == 149; return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_README, x, 0, INKS_MARIGOLD); }
}  // namespace readme
static const Game APP_README = { "read me", "it's short", nullptr, readme::begin, readme::tick, readme::draw, readme::over, readme::score, readme::bot, readme::poster, true, 0 };
