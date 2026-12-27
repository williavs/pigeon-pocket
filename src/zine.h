// Drawing kit for the photocopied look. The pictures come ready-made from art.h (see art/make.py); this puts them on the sheet.
#pragma once
#include <math.h>
#include <string.h>
#include "game.h"
#include "art.h"
enum { X_CLEAR, X_INK, X_K1, X_K2, X_K3, X_K4, X_K5, X_PAPER, X_WHITE, X_S1, X_S2, X_SPOT, X_S4, X_S5, X_PAPER2, X_DUSK };   // the 16 inks
typedef const uint16_t *Inks;
static inline void strlcpy_(char *d, const char *s, size_t n) { strncpy(d, s, n - 1); d[n - 1] = 0; }

static inline uint16_t blend(uint16_t a, uint16_t b, int t) {          // t = 0..32 towards b
  uint32_t x = (a | (uint32_t)a << 16) & 0x07E0F81F, y = (b | (uint32_t)b << 16) & 0x07E0F81F; x = (x + (((y - x) * t) >> 5)) & 0x07E0F81F; return x | x >> 16;
}
static inline void dot(GFXcanvas16 &c, int x, int y, uint16_t col, int t) { if (x >= 0 && x < W && y >= 0 && y < H && t > 0) { uint16_t &p = c.getBuffer()[y * W + x]; p = t >= 32 ? col : blend(p, col, t); } }
static void print(GFXcanvas16 &c, const Art &a, int x, int y, Inks in, int clipL = 0, int clipR = W) {
  int x0 = x < clipL ? clipL - x : 0, x1 = x + a.w > clipR ? clipR - x : a.w, y0 = y < 0 ? -y : 0, y1 = y + a.h > H ? H - y : a.h, row = (a.w + 1) / 2;
  if (x0 >= x1) return;
  for (int j = y0; j < y1; j++) {
    const uint8_t *s = a.px + j * row; uint16_t *d = c.getBuffer() + (y + j) * W + x;
    for (int i = x0; i < x1; i++) { int v = i & 1 ? s[i >> 1] & 15 : s[i >> 1] >> 4; if (v) d[i] = in[v]; }
  }
}
static void printF(GFXcanvas16 &c, const Art &a, int x, int y, Inks in) {   // the same, seen in a mirror
  int row = (a.w + 1) / 2; for (int j = 0; j < a.h; j++) { int Y = y + j; if (Y < 0 || Y >= H) continue; const uint8_t *s = a.px + j * row; uint16_t *d = c.getBuffer() + Y * W; for (int i = 0; i < a.w; i++) { int X = x + a.w - 1 - i; if (X < 0 || X >= W) continue; int v = i & 1 ? s[i >> 1] & 15 : s[i >> 1] >> 4; if (v) d[X] = in[v]; } }
}
static inline void printC(GFXcanvas16 &c, const Art &a, int cx, int cy, Inks in, int clipL = 0, int clipR = W) { print(c, a, cx - a.w / 2, cy - a.h / 2, in, clipL, clipR); }
static int typeW(const Face &f, const char *s) { int w = 0; for (; *s; s++) if (*s >= 32 && *s < 127) w += f.g[*s - 32].adv; return w; }
static int type(GFXcanvas16 &c, const Face &f, int x, int base, const char *s, uint16_t col, int clipL = 0, int clipR = W) {
  for (; *s; s++) {
    if (*s < 32 || *s > 126) continue;
    const Glyph &g = f.g[*s - 32]; int row = (g.w + 3) / 4;
    for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) { int v = f.px[g.at + j * row + i / 4] >> (6 - 2 * (i & 3)) & 3; if (v) { int X = x + g.x + i; if (X >= clipL && X < clipR) dot(c, X, base + g.y + j, col, v == 3 ? 32 : v * 11); } }
    x += g.adv;
  }
  return x;
}
static inline uint32_t hash2(int x, int y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static void tape(GFXcanvas16 &c, int x, int y, int w, int h, uint16_t col, int seed = 0) {   // a torn strip, a hair out of true
  for (int j = 0; j < h; j++) {
    int l = hash2(j / 2, seed) % 3, r = hash2(j / 2, seed + 9) % 3, y0 = y + j;
    if (y0 >= 0 && y0 < H) { int a = x + l, b = x + w - r; if (a < 0) a = 0; if (b > W) b = W; uint16_t *p = c.getBuffer() + y0 * W; for (int i = a; i < b; i++) p[i] = col; }
  }
}
static int label(GFXcanvas16 &c, int x, int y, const char *s, uint16_t bg, uint16_t fg, int seed = 0) {   // typed on tape; y = top; returns the width
  int w = typeW(TYPE, s) + 10; tape(c, x, y, w, 14, bg, seed); type(c, TYPE, x + 5, y + 10, s, fg); return w;
}
static void shade(GFXcanvas16 &c, int x, int y, int w, int h, uint16_t col, float g) {   // halftone tint, 5 px screen at 45 degrees
  int x1 = x + w > W ? W : x + w, y1 = y + h > H ? H : y + h; if (x < 0) x = 0; if (y < 0) y = 0;
  static const uint8_t T[6][6] = { { 2, 10, 24, 34, 26, 12 }, { 9, 18, 30, 27, 20, 14 }, { 25, 31, 35, 16, 8, 17 }, { 33, 28, 15, 1, 6, 22 }, { 29, 21, 7, 4, 11, 23 }, { 13, 19, 5, 3, 0, 32 } };
  int k = (int)(g * 36); for (int j = y; j < y1; j++) { uint16_t *p = c.getBuffer() + j * W; for (int i = x; i < x1; i++) if (T[j % 6][i % 6] < k) p[i] = col; }
}
// A string that is really moving: a standing wave you can see, its mirror as motion blur, two halves of the swing filled lightly.
static void wire(GFXcanvas16 &c, int x0, int x1, float y, float amp, float ph, float thick, uint16_t col, int from = 0, int to = W) {
  float L = x1 - x0, k = 3.14159265f / L; int a = x0 < from ? from : x0, b = x1 > to ? to : x1;
  float s1 = sinf(k * (a - x0)), c1 = cosf(k * (a - x0)), ds = sinf(k), dc = cosf(k), p1 = cosf(ph), p2 = .35f * cosf(ph * 2.02f + 1), p3 = .18f * cosf(ph * 3.05f + 2);
  for (int x = a; x < b; x++) {
    float s2 = 2 * s1 * c1, s3 = s1 * (3 - 4 * s1 * s1), d = amp > .05f ? amp * (s1 * p1 + s2 * p2 + s3 * p3) : 0, env = amp * s1; float t = s1 * dc + c1 * ds; c1 = c1 * dc - s1 * ds; s1 = t;
    if (env > .8f) { int e = (int)env; for (int j = -e; j <= e; j++) dot(c, x, (int)(y + j + .5f), col, 5); dot(c, x, (int)(y - d + .5f), col, 12); }
    float top = y + d - thick / 2, bot = top + thick; int i0 = (int)floorf(top), i1 = (int)floorf(bot);
    for (int i = i0; i <= i1; i++) { float cov = (bot < i + 1 ? bot : i + 1) - (top > i ? top : i); dot(c, x, i, col, (int)(cov * 32 + .5f)); }
  }
}
static void keyMark(GFXcanvas16 &c, int k, int x, int y, uint16_t col) {   // a button, drawn as it sits on the board
  if (k == K_A) type(c, TYPE, x - 3, y + 4, "A", col); else if (k == K_B) type(c, TYPE, x - 3, y + 4, "B", col);
  else for (int i = 0; i < 4; i++) for (int j = -i; j <= i; j++) { int u = i - 2; dot(c, k == K_LEFT ? x + u : k == K_RIGHT ? x - u : x + j, k == K_UP ? y + u : k == K_DOWN ? y - u : y + j, col, 32); }
}
static inline float atan2f_(float y, float x) {                         // good to 0.01 rad, ten times faster
  float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a = (ax < ay ? ax / (ay + 1e-6f) : ay / (ax + 1e-6f)), r = a * (.9724f - .1919f * a * a); if (ay > ax) r = 1.5708f - r; if (x < 0) r = 3.14159f - r; return y < 0 ? -r : r;
}
static inline int step9(float t) { return (int)(t * 9); }              // stop-motion clock: nine poses a second
static void lamp(GFXcanvas16 &c, float x) {                            // the photocopier's light, passing at x
  for (int j = 0; j < H; j++) { uint16_t *p = c.getBuffer() + j * W; for (int d = -26; d < 14; d++) { int i = (int)x + d; if (i < 0 || i >= W) continue; int t = d < 0 ? (26 + d) * 32 / 26 : 32 - d * 2; p[i] = blend(p[i], rgb(236, 255, 236), t > 32 ? 32 : t); } }
}
// Rotated sprite blit: inverse mapping, nearest sample, clipped, index 0 transparent. rad > 0 = CCW on screen (nose up).
static void printRot(GFXcanvas16 &c, const Art &a, int cx, int cy, float rad, Inks in, float px = -1.0f, float py = -1.0f) {
  if (px < 0.0f) px = a.w * 0.5f;
  if (py < 0.0f) py = a.h * 0.5f;
  if (fabsf(rad) < 0.015f) { print(c, a, cx - (int)(px + 0.5f), cy - (int)(py + 0.5f), in); return; }
  float ca = cosf(rad), sa = sinf(rad);
  float lx[2] = { -px, a.w - px }, ly[2] = { -py, a.h - py };
  float mnx = 1e9f, mxx = -1e9f, mny = 1e9f, mxy = -1e9f;
  for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) {
    float rx = lx[i] * ca + ly[j] * sa, ry = -lx[i] * sa + ly[j] * ca;
    if (rx < mnx) mnx = rx;
    if (rx > mxx) mxx = rx;
    if (ry < mny) mny = ry;
    if (ry > mxy) mxy = ry;
  }
  int x0 = cx + (int)floorf(mnx), x1 = cx + (int)ceilf(mxx);
  int y0 = cy + (int)floorf(mny), y1 = cy + (int)ceilf(mxy);
  if (x0 < 0) x0 = 0;
  if (x1 >= W) x1 = W - 1;
  if (y0 < 0) y0 = 0;
  if (y1 >= H) y1 = H - 1;
  if (x0 > x1 || y0 > y1) return;
  int row = (a.w + 1) / 2;
  int32_t du = (int32_t)(ca * 65536.0f), dv = (int32_t)(sa * 65536.0f);
  uint16_t *buf = c.getBuffer();
  for (int y = y0; y <= y1; y++) {
    float dy = (float)(y - cy), dx = (float)(x0 - cx);
    int32_t u = (int32_t)((dx * ca - dy * sa + px) * 65536.0f);
    int32_t v = (int32_t)((dx * sa + dy * ca + py) * 65536.0f);
    uint16_t *dst = buf + y * W;
    for (int x = x0; x <= x1; x++) {
      if (u >= 0 && v >= 0) {
        int si = u >> 16, sj = v >> 16;
        if (si < a.w && sj < a.h) {
          uint8_t b = a.px[sj * row + (si >> 1)];
          int val = (si & 1) ? (b & 15) : (b >> 4);
          if (val) dst[x] = in[val];
        }
      }
      u += du; v += dv;
    }
  }
}
