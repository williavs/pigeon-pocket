// tuner: listens through the mic. Says the note, how far off, and which way to turn the peg. The six buttons play the six open strings.
#pragma once
#include "zine.h"
#include "synth.h"
#include "pitch.h"
namespace tuner {
static float t, cents, seen, level, hist[5], held; static int note, nh, okT, ab, wait, deaf, lastStr; static bool done[6], heard; static int16_t buf[pitch::WIN + pitch::LAG1];
static void begin() { t = cents = seen = level = held = 0; note = 45; nh = okT = ab = wait = deaf = 0; lastStr = -1; heard = false; for (bool &d : done) d = false; setTone(T_WOOD); liveKeys(nullptr); micOn(true); }
static void tick(const Input &in) {
  t += DT; if (seen > 0) seen -= DT; if (deaf) deaf--;
  if (in.held[K_A] && in.held[K_B]) { if (++ab == 25) { damp(-1); micOn(false); leave(); } return; } ab = 0;
  for (int s = 0; s < 6; s++) if (in.hit[STRING_KEY[s]]) { damp(-1); pluck(s, OPEN_STRING[s], .8f, 5); deaf = 70; lastStr = s; seen = 0; }   // do not tune to ourselves
  { bool good = seen > 0 && fabsf(cents) < 4; frontLight(good ? 1 : 0); if (good) backLight(INKS_MOSS[X_SPOT], 1); else if (seen > 0) { float c = fabsf(cents) / 50; backLight(cents < 0 ? INKS_BLUE[X_SPOT] : INKS_EMBER[X_SPOT], .35f + .5f * (1 - c)); } }   // blue = tighter, orange = looser, green and both lights = there
  if (deaf || ++wait < 4) return; wait = 0;                                 // 12 answers a second
  if (!micLatest(buf, pitch::WIN + pitch::LAG1)) return; pitch::Found f = pitch::find(buf); level += (f.level - level) * .4f; if (!f.hz || f.clear < .8f) return;
  float m = 69 + 12 * log2f(f.hz / 440); int n = (int)floorf(m + .5f);
  if (n != note || seen <= 0) nh = 0; note = n; if (nh == 5) { for (int i = 1; i < 5; i++) hist[i - 1] = hist[i]; nh = 4; } hist[nh++] = (m - n) * 100; float q[5]; for (int i = 0; i < nh; i++) q[i] = hist[i];
  for (int i = 1; i < nh; i++) for (int j = i; j && q[j] < q[j - 1]; j--) { float x = q[j]; q[j] = q[j - 1]; q[j - 1] = x; }   // middle of the last five: one odd answer changes nothing
  float c = q[nh / 2]; cents += (c - cents) * (seen > 0 && nh > 1 ? .45f : 1); seen = 1.4f; heard = true; lastStr = -1;
  if (fabsf(cents) < 4 && nh > 2) { if (++okT == 4) for (int s = 0; s < 6; s++) if (OPEN_STRING[s] == note) done[s] = true; } else okT = 0;
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_BLUE; print(c, A_SHEET, 0, 0, in); bool on = seen > 0, good = on && fabsf(cents) < 4; const int CX = 120, Y = 84;
  for (int k = -10; k <= 10; k++) { int x = CX + k * 10, h = k % 5 ? 5 : 11; c.fillRect(x, Y - h, k ? 1 : 3, h, in[k ? X_K3 : X_INK]); } c.fillRect(CX - 101, Y, 204, 2, in[X_INK]);
  if (on || lastStr >= 0) {
    int n = lastStr >= 0 && !on ? OPEN_STRING[lastStr] : note; const char *r = ROOT[n % 12]; int bob = good ? 0 : step9(t) % 2; printC(c, *A_CHORD[r[0] - 'A'], CX, 34 + bob, good ? INKS_MOSS : in); if (r[1]) { tape(c, CX + 16, 8, 18, 22, in[X_WHITE], 3); type(c, HEAD, CX + 20, 25, r + 1, in[X_INK]); }
    char b[4]; snprintf(b, sizeof b, "%d", n / 12 - 1); type(c, TYPE, CX + 26, 58, b, in[X_K3]);
  } else label(c, CX - 52, 28, heard ? "again" : "play a string", in[X_WHITE], in[X_INK], 2);
  if (on) {
    float cc = cents < -50 ? -50 : cents > 50 ? 50 : cents; int x = CX + (int)(cc * 2); uint16_t col = good ? INKS_MOSS[X_SPOT] : in[X_SPOT]; for (int i = 0; i < 9; i++) c.fillRect(x - i / 2, Y + 4 + i, i | 1, 1, col); c.fillRect(x, Y - 14, 2, 18, col);
    const char *w = good ? "that's it" : cents < 0 ? "tighter" : "looser"; int tw = typeW(TYPE, w) + 10; label(c, cents < 0 && !good ? 14 : W - 14 - tw, 30, w, good ? INKS_MOSS[X_SPOT] : in[X_SPOT], in[X_INK], 5);
  }
  for (int s = 0; s < 6; s++) { static const char *const L[6] = { "E", "A", "D", "G", "B", "E" }; int x = 12 + s * 37; bool now = on && note == OPEN_STRING[s]; tape(c, x, now ? 104 : 107, 30, now ? 26 : 21, done[s] ? INKS_MOSS[X_SPOT] : in[X_WHITE], s); type(c, HEAD, x + 4, 125, L[s], in[X_INK]); keyMark(c, STRING_KEY[s], x + 23, 118, in[X_K3]); }
  int lv = (int)(level * 260); if (lv > 34) lv = 34; c.fillRect(5, 98 - lv, 3, lv, in[X_K4]); if (!micSeen()) label(c, 66, 58, "no mic", in[X_INK], in[X_PAPER], 1);
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { Input i = {}; return i; }
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_TUNER, x, 0, INKS_BLUE); }
}  // namespace tuner
static const Game APP_TUNER = { "tuner", "listens. does not judge", nullptr, tuner::begin, tuner::tick, tuner::draw, tuner::over, tuner::score, tuner::bot, tuner::poster, true, 0 };
