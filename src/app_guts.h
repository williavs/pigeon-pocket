// guts: a photocopy of the actual board, made by hand. Press a button and its own wire lights up, from the button to the pin.
#pragma once
#include "zine.h"
#include "synth.h"
namespace guts {
struct P { int16_t x, y; };                                                // measured on the photo (482367d1), in screen pixels
static const P W_LEFT[] = { {33,56},{20,57},{25,68},{31,82},{34,94},{39,99} }, W_UP[] = { {66,41},{50,40},{49,50},{51,62},{47,76},{48,88},{52,98} }, W_DOWN[] = { {66,71},{51,72},{58,86},{67,98} },
  W_RIGHT[] = { {94,54},{108,55},{114,49},{134,19},{142,13},{134,14} }, W_A[] = { {239,41},{200,60},{150,84},{108,97} }, W_B[] = { {233,75},{190,84},{140,92},{94,97} };
struct Wire { const P *p; int n; const char *pin, *say; bool under; };
static const Wire WIRES[6] = { { W_LEFT, 6, "RX", "left goes to pin RX", false }, { W_RIGHT, 6, "8", "right goes to pin 8", false }, { W_UP, 7, "1", "up goes to pin 1", false }, { W_DOWN, 4, "2", "down goes to pin 2", false },
                               { W_A, 4, "5", "A goes to pin 5, underneath", true }, { W_B, 4, "4", "B goes to pin 4, underneath", true } };
static float t, on[6]; static int last, ab; static int idle;
static void begin() { t = 0; last = -1; ab = 0; idle = 0; for (float &v : on) v = 0; LiveKey k[6]; for (int i = 0; i < 6; i++) k[STRING_KEY[i]] = { (int8_t)i, (float)OPEN_STRING[i] + (i == 1 || i == 2 ? 2 : 0), .8f }; setTone(T_WOBBLE); liveKeys(k); }
static void tick(const Input &in) {
  t += DT; idle++; if (in.held[K_A] && in.held[K_B]) { if (++ab == 25) { liveKeys(nullptr); leave(); } } else ab = 0;
  for (int k = 0; k < 6; k++) { if (in.hit[k]) { last = k; idle = 0; rumble(45, .8f); } on[k] = in.held[k] ? 1 : on[k] * .93f; }
  if (idle > 200 && idle % 60 == 0) { int k = idle / 60 % 6; on[k] = 1; last = k; }   // left alone, it shows itself round
}
static void seg(GFXcanvas16 &c, P a, P b, float r, uint16_t col, int al, float s0, float len, bool dash) {   // thick line, optionally dashed (= under the board)
  float dx = b.x - a.x, dy = b.y - a.y, L = sqrtf(dx * dx + dy * dy); int n = (int)(L * 1.6f) + 1;
  for (int i = 0; i <= n; i++) { float u = (float)i / n, d = s0 + u * L; if (d > len || (dash && fmodf(d, 9) > 5)) continue; float x = a.x + dx * u, y = a.y + dy * u; for (int j = (int)-r; j <= (int)r; j++) for (int k = (int)-r; k <= (int)r; k++) if (j * j + k * k <= r * r + .3f) dot(c, (int)(x + j + .5f), (int)(y + k + .5f), col, al); }
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_EMBER; print(c, A_GUTS, 0, 0, in);
  for (int k = 0; k < 6; k++) if (on[k] > .03f) {
    const Wire &w = WIRES[k]; float s = 0, run = 999; int a = (int)(on[k] * 32);
    for (int i = 0; i + 1 < w.n; i++) { seg(c, w.p[i], w.p[i + 1], 2, in[X_SPOT], a, s, run, w.under); s += hypotf(w.p[i + 1].x - w.p[i].x, w.p[i + 1].y - w.p[i].y); }
    P e = w.p[w.n - 1], b = w.p[0]; c.fillCircle(e.x, e.y, 5, blend(in[X_INK], in[X_SPOT], a)); c.drawCircle(b.x, b.y, 9, blend(in[X_INK], in[X_SPOT], a)); c.drawCircle(b.x, b.y, 10, blend(in[X_INK], in[X_SPOT], a));
  }
  char s[48];
  if (last >= 0) label(c, 6, 116, WIRES[last].say, in[X_SPOT], in[X_INK], last);
  else { static const char *L[] = { "every joint soldered by hand", "one chip, no computer behind it", "4 x 6 cm of holes", "sound leaves on 7, 14 and 35", "it hears through pin 6", "the front light is pin 3", "the back one is pin 48", "no. 1 of 1" }; label(c, 6, 116, L[(int)(t / 3.2f) % 8], in[X_WHITE], in[X_INK], (int)(t / 3.2f)); }
  (void)s;
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { Input i = {}; int k = (int)(t * 1.2f) % 6; i.held[k] = fmodf(t * 1.2f, 1) < .4f; i.hit[k] = i.held[k] && on[k] < .9f; return i; }
static void poster(GFXcanvas16 &c, int x, float t) { print(c, A_P_GUTS, x, 0, INKS_EMBER); (void)t; }
}  // namespace guts
static const Game APP_GUTS = { "guts", "how it works, really", nullptr, guts::begin, guts::tick, guts::draw, guts::over, guts::score, guts::bot, guts::poster, true, 0 };
