// potholes: skate home on a bad road. Tricks score, tricks in one breath multiply, the road is out to get you. The motor is the road.
#pragma once
#include "zine.h"
#include "synth.h"
namespace holes {
enum { HOLE, CONE, HYDRANT, CART, SNOW, RAIL, LEDGE }; enum { ROLL, AIR, GRIND, SLAM, DONE };
struct Ob { uint8_t kind, var; float x; bool used; }; static Ob ob[8]; static int no;
struct Tag { char s[14]; float x, y, t; }; static Tag tags[5]; static int tagN;
static const int PX_ = 58, GY = 129; static const float GRAV = 640;
static int st, boards, trick, combo, bank, pts, safe, stT, ab, lastJoint, spins; static float h, v, speed, dist, trickT, t, comboT, airT, nextAt, grabT, shake; static bool cut, grab; static int landT; static uint32_t riffAt; static int riffI; static float shown;
static const int WIDE[7] = { 30, 14, 12, 28, 50, 96, 80 }, TALL[7] = { 0, 15, 17, 21, 0, 15, 15 };
static int wide(const Ob &o) { return o.kind == HOLE ? (o.var == 0 ? 30 : o.var == 1 ? 42 : 56) : WIDE[o.kind]; }
static int score() { return pts + (int)(dist / 40); }
static void say(const char *s) { Tag &g = tags[tagN++ % 5]; strlcpy_(g.s, s, sizeof g.s); g.x = PX_ + 24; g.y = GY - 46 - h; g.t = 0; }
static void add(int p, const char *name) { bank += p; combo++; comboT = 0; say(name); }
static void cash() { if (!combo) return; pts += bank * combo; if (combo > 1) { char b[14]; snprintf(b, sizeof b, "%d x%d", bank, combo); say(b); for (int s = 0; s < 6 && s < combo + 1; s++) band(s, OPEN_STRING[s] + (s == 1 || s == 2 ? 2 : s == 3 ? 1 : 0), .55f, s * 26); } bank = combo = 0; }
static void begin() {
  st = ROLL; boards = 3; trick = -1; combo = bank = pts = spins = 0; h = v = dist = t = airT = grabT = shake = shown = 0; speed = 104; safe = 60; no = 0; nextAt = 300; lastJoint = 0; stT = ab = 0; cut = grab = false; for (Tag &g : tags) g.t = 9; riffAt = audioNow() + 24000; riffI = 0; setTone(T_AMP); liveKeys(nullptr); wheels(.12f);
}
static void spawn() {
  float d = dist / 5000; int r = rnd(100); Ob o = { HOLE, 0, W + 40.0f, false }; float hard = d > 1 ? 1 : d;
  if (dist < 500) o.var = 0; else if (r < 40) o.var = rnd(hard > .5f ? 3 : 2); else if (r < 52) o.kind = CONE; else if (r < 62) o.kind = HYDRANT; else if (r < 70) o.kind = CART; else if (r < 82) o.kind = SNOW; else if (r < 92) o.kind = RAIL; else o.kind = LEDGE;
  if (no < 8) ob[no++] = o; bool pair = o.kind == SNOW && no < 8; if (pair) { Ob q = { HOLE, 2, o.x + 74, false }; ob[no++] = q; }   // the snow bank throws you over the big one
  nextAt = dist + wide(o) + (pair ? 90 : 0) + speed * (1.55f - .55f * hard - (speed > 200 ? (speed - 200) * .0022f : 0)) + rnd(70);
}
static void pop(float vy) { st = AIR; v = vy; airT = 0; cut = false; trick = -1; grab = false; wheels(0); drum(D_TICK, .9f); drum(D_SNARE, .35f); rumble(26, .8f); }
static void slam(const char *why) {
  st = SLAM; stT = 0; boards--; combo = bank = 0; trick = -1; grab = false; h = 0; shake = 1; say(why); wheels(0); sfx(SFX_CRASH); drum(D_KICK, 1); drum(D_SNARE, .8f, 40); damp(-1); rumble(420, 1); for (int s = 0; s < 3; s++) pluck(s, OPEN_STRING[s] - s, .7f, s * 9);
}
static void land() {
  if (trick >= 0 && trickT < .86f) { slam("not yet"); return; } if (grab) { grab = false; }
  st = ROLL; landT = 8; h = v = 0; trick = -1; float hard = airT > .6f ? 1 : .6f; wheels(.12f); drum(D_KICK, .8f * hard); drum(D_TICK, .6f, 12); rumble(50, hard); comboT = 0;
}
static void riff() {                                                        // Grieg's mountain king, chasing; as fast as she is
  static const uint8_t A[32] = { 47,49,50,52,54,50,54,0, 53,49,53,0,52,48,52,0, 47,49,50,52,54,50,54,59, 57,54,50,54,57,0,0,0 }; uint32_t now = audioNow(); if (st == SLAM || st == DONE) { riffAt = now + 9600; riffI = 0; return; }
  float bpm = 196 + (speed - 104) * 1.7f; while ((int32_t)(riffAt - now) < 2900) { int m = A[riffI & 31], up = riffI / 32 % 3 == 2 ? 12 : 0, e = riffI & 7; if (m) { int s = 5; while (s && OPEN_STRING[s] > m + up) s--; syn::pushAt(riffAt, syn::E_PLUCK, s, m + up, .42f); } if (riffI >= 32) { if (e == 0 || e == 3 || e == 5) syn::pushAt(riffAt, syn::E_DRUM, D_KICK, 0, .5f); if (e == 2 || e == 6) syn::pushAt(riffAt, syn::E_DRUM, D_SNARE, 0, .30f); if (!(e & 1)) syn::pushAt(riffAt, syn::E_DRUM, D_HAT, 0, .22f); } riffAt += (uint32_t)(48000 * 60 / bpm); riffI++; }
}
static void tick(const Input &in) {
  t += DT; stT++; if (safe) safe--; if (landT) landT--; if (shake > 0) shake -= DT * 2.2f; shown += (score() - shown) * .2f; for (Tag &g : tags) if (g.t < 2) { g.t += DT; g.y -= 16 * DT; } riff();
  if (st == DONE) return;
  if (st == SLAM) { float k = 1 - stT / 24.0f; if (k > 0) { float dx = speed * .7f * k * DT; dist += dx; for (int i = 0; i < no; i++) ob[i].x -= dx; }
    if (stT == 62) { if (!boards) { st = DONE; return; } no = 0; nextAt = dist + 190; st = ROLL; safe = 70; speed = speed * .8f < 104 ? 104 : speed * .8f; wheels(.12f); rumble(30, .6f); } return; }
  speed += (speed < 200 ? 1.5f : .55f) * DT; float dx = speed * DT; dist += dx; for (int i = 0; i < no; i++) ob[i].x -= dx; while (no && ob[0].x < -110) { memmove(ob, ob + 1, (no - 1) * sizeof(Ob)); no--; } if (dist > nextAt) spawn();
  static const char *N[4] = { "heelflip", "kickflip", "melon", "shove-it" }; static const int V[4] = { 120, 100, 60, 90 }; static const Key TK[4] = { K_LEFT, K_RIGHT, K_UP, K_DOWN };
  if (st == ROLL) {
    int j = (int)(dist / 48); if (j != lastJoint) { lastJoint = j; rumble(9, .1f); drum(D_TICK, .16f); }                       // every joint in the concrete, twice: front wheels, back wheels
    if (combo && (comboT += DT) > .55f) cash();
    if (in.hit[K_A]) pop(228);
  } else if (st == GRIND) {
    bank += (int)(dx * .8f + .5f); if (in.hit[K_A]) pop(214);
  } else {
    airT += DT; if (!cut && !in.held[K_A] && v > 90 && airT > .05f && airT < .2f) { v *= .62f; cut = true; } if (in.hit[K_B] && v < 120) v = -330;   // B: stomp it
    v -= GRAV * DT; h += v * DT;
    if (trick < 0) { for (int k = 0; k < 4; k++) if (in.hit[TK[k]]) { trick = k; trickT = 0; grab = k == 2; spins++; drum(D_HAT, .7f); rumble(14, .3f); break; } }
    else if (trick == 2) { trickT = 1; if (in.held[K_UP]) { grabT += DT; bank += 2; } else { grab = false; add(V[2], N[2]); trick = -1; grabT = 0; } }
    else if ((trickT += DT / .34f) >= 1) { add(V[trick], N[trick]); trick = -1; drum(D_TICK, .7f); rumble(22, .5f); }
    if (h <= 0) land();
  }
  if (st == SLAM) return;
  for (int i = 0; i < no; i++) {
    Ob &o = ob[i]; float a = o.x - PX_, b = a + wide(o);                    // obstacle runs from a to b, seen from the middle of the board
    if (o.kind == HOLE) { if (st == ROLL && a < -5 && b > 6 && !safe) { slam("pothole"); return; } if (!o.used && b < -6) { o.used = true; if (st != ROLL) { bank += 20; } } }
    else if (o.kind == SNOW) { if (st == ROLL && a < -26 && b > 10) { h = 0; pop(292); say("up"); o.used = true; } }
    else if (o.kind == RAIL || o.kind == LEDGE) {
      int top = TALL[o.kind]; if (st == GRIND && o.used) { h = top; if (b < 2) { st = AIR; v = 40; airT = .3f; cut = true; o.used = true; wheels(0); o.kind = o.kind; b = -999; } }
      else if (st == AIR && !o.used && v <= 0 && a < 9 && b > 6 && h <= top + 1 && h > top - 9) { if (trick >= 0 && trick != 2 && trickT < .86f) { slam("not yet"); return; } st = GRIND; h = top; o.used = true; trick = -1; grab = false; add(80, o.kind == RAIL ? "50-50" : "on the ledge"); wheels(o.kind == RAIL ? .30f : .22f, o.kind == RAIL ? 3.4f : 1.9f); drum(D_SNARE, .5f); rumble(40, 1); }
      else if (st == ROLL && !o.used && a < 10 && a > -10 && !safe) { slam("clipped it"); return; }
    } else if (a < 9 && b > -9 && h < TALL[o.kind] - 2 && !o.used) { if (safe) continue; o.used = true; slam(o.kind == CART ? "cart" : o.kind == CONE ? "cone" : "hydrant"); return; }
  }
  if (st == GRIND) rumble(50, ob[0].kind == RAIL ? .42f : .25f);
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_EMBER; char b[16]; int sh = shake > 0 ? (int)(sinf(t * 95) * 4 * shake) : 0;
  c.fillRect(0, 0, W, 118, in[X_INK]); for (int i = 0; i < 26; i++) { uint32_t q = hash2(i, 5); int x = (int)(q % 251 - (int)(dist * .04f) % 251 + 251) % 251; dot(c, x, (q >> 9) % 66, in[X_K4], 10 + (q >> 20) % 18); }
  shade(c, 0, 74, W, 20, in[X_S1], .22f); shade(c, 0, 94, W, 24, in[X_S1], .5f);
  print(c, A_MOON, 112 - (int)(dist * .004f) % 60, 12, in);
  { float s = dist * .62f; int k0 = (int)(s / 40); for (int y = 58; y < 65; y += 6) c.fillRect(0, y, W, 1, in[X_K3]); int px = 270 - (int)s % 270; for (int i = -1; i < 2; i++) for (int j = 50; j < 118; j++) dot(c, px + i, j, in[X_K2], 32); c.fillRect(px - 8, 56, 17, 2, in[X_K2]);
    for (int k = k0; k < k0 + 8; k++) { uint32_t q = hash2(k, 91); if (q % 3) continue; int x = k * 40 - (int)s + (int)(q >> 8) % 20; bool look = st == SLAM || st == DONE || combo > 1; print(c, look ? A_BIRD1 : A_BIRD0, x, 58 - 15 - (look && (step9(t) + k) & 1 ? 1 : 0), in); } }   // they have nothing better to do
  int o = (int)(dist * .35f) % A_STREET.w; print(c, A_STREET, -o, 72, in); if (o > A_STREET.w - W) print(c, A_STREET, A_STREET.w - o, 72, in);
  c.fillRect(0, 118, W, H - 118, in[X_DUSK]); c.fillRect(0, 118, W, 2, in[X_K3]); int d = (int)dist % 48; for (int x = -d; x < W; x += 48) if (x >= 0) for (int j = 0; j < 15; j++) dot(c, x - j / 2, 120 + j, in[X_INK], 22);
  static const Art *H3[3] = { &A_HOLE0, &A_HOLE1, &A_HOLE2 };
  for (int i = 0; i < no; i++) { const Ob &q = ob[i]; int x = (int)q.x + sh; switch (q.kind) { case HOLE: print(c, *H3[q.var], x, 122, in); break; case CONE: print(c, A_CONE, x - 2, GY + 2 - 19, in); break; case HYDRANT: print(c, A_HYDRANT, x - 2, GY + 2 - 21, in); break; case CART: print(c, A_CART, x - 2, GY + 2 - 25, in); break; case SNOW: print(c, A_SNOW, x - 4, GY + 2 - 19, in); break; case RAIL: print(c, A_RAIL, x - 2, GY + 3 - 19, in); break; default: print(c, A_LEDGE, x - 2, GY + 3 - 18, in); } }
  static const Art *B[7] = { &A_BODY0, &A_BODY1, &A_BODY2, &A_BODY3, &A_BODY4, &A_BODY5, &A_BODY6 }, *D[6] = { &A_DECK0, &A_DECK1, &A_DECK2, &A_DECK3, &A_DECK4, &A_DECK5 };
  int x = PX_ + sh, y = GY - (int)(h + .5f); int half = 13 - (int)(h * .12f); for (int i = -half; i < half; i++) { dot(c, x + i, GY + 1, in[X_INK], 22); dot(c, x + i, GY + 2, in[X_INK], 22); }
  if (st == SLAM || st == DONE) { int s = stT < 20 ? stT : 20; print(c, *D[stT < 14 ? stT / 3 % 4 : 0], x + 10 + s * 4, GY - 10 - (stT < 20 ? (int)(s * (20 - s) * .28f) : 0), in); print(c, A_BODY6, x - 20, GY - 42 + (stT < 4 ? -6 : 0), in); }
  else if (!(safe && (safe / 4 & 1) && safe < 66)) {
    int pose = st == GRIND ? 5 : st == ROLL ? (landT ? 2 : fmodf(t, 1.7f) < .32f ? 1 : 0) : grab ? 4 : airT < .08f ? 2 : 3, up = 0, dk = st == AIR && airT < .16f ? 5 : 0, dy = 0;
    if (st == AIR && trick >= 0 && trick != 2) { up = 5; dy = (int)(sinf(trickT * 3.14f) * 3); int f = (int)(trickT * 8); dk = trick == 3 ? (f & 1 ? 4 : 0) : trick == 1 ? f & 3 : (4 - (f & 3)) & 3; }
    print(c, *D[dk], x - 17, y - 10 + dy + 1, in); static const int FEET[6] = { 41, 41, 41, 37, 37, 40 }; print(c, *B[pose], x - 19, y - 7 - FEET[pose] - up + (st == ROLL ? (int)(dist / 24) & 1 : 0), in);
  }
  for (Tag &g : tags) if (g.t < 1.1f) label(c, (int)g.x, (int)g.y, g.s, in[g.s[0] >= '1' && g.s[0] <= '9' && g.s[1] != '0' ? X_SPOT : X_WHITE], in[X_INK], (int)g.x + g.s[0]);
  snprintf(b, sizeof b, "%d", (int)(shown + .5f)); type(c, HEAD, W - 8 - typeW(HEAD, b), 22, b, in[X_PAPER]); if (combo) { snprintf(b, sizeof b, combo > 1 ? "%d x%d" : "%d", bank, combo); type(c, TYPE, W - 8 - typeW(TYPE, b), 36, b, in[X_SPOT]); }
  for (int i = 0; i < 3; i++) { int bx = 6 + i * 20; uint16_t col = in[i < boards ? X_SPOT : X_K1]; c.fillRect(bx + 2, 9, 12, 2, col); c.fillRect(bx, 7, 3, 2, col); c.fillRect(bx + 13, 7, 3, 2, col); c.fillRect(bx + 4, 12, 2, 2, in[i < boards ? X_PAPER : X_K1]); c.fillRect(bx + 10, 12, 2, 2, in[i < boards ? X_PAPER : X_K1]); }
  if (dist < 330 && !spins) { label(c, 100, 84, "A: jump", in[X_WHITE], in[X_INK], 2); label(c, 100, 100, "then the arrows", in[X_SPOT], in[X_INK], 3); }
}
static bool over() { return st == DONE && stT > 80; }
static Input bot() {                                                         // sees one obstacle ahead, does a trick when there is time, sometimes gets greedy
  Input in = {}; static bool hold; float near = 999, w = 0; int k = -1; for (int i = 0; i < no; i++) { float a = ob[i].x - PX_; if (ob[i].kind == SNOW || (ob[i].used && ob[i].kind != HOLE)) continue; if (a + wide(ob[i]) > 0 && a < near) { near = a; w = wide(ob[i]); k = ob[i].kind; } }
  if (st == ROLL) { float lead = k == RAIL || k == LEDGE ? speed * .42f : k == CART || k == HYDRANT ? speed * .22f + 4 : speed * .10f + 6; hold = false; if (k >= 0 && near < lead + (int)(hash2((int)dist / 48, 3) % 9) && near > 0) { in.hit[K_A] = in.held[K_A] = hold = true; } }
  else if (st == AIR) { in.held[K_A] = hold; float left = (v + sqrtf(v * v + 2 * GRAV * (h > 0 ? h : 0))) / GRAV; if (trick < 0 && left > .42f && (k != RAIL && k != LEDGE) && rnd(8) == 0) { int q = rnd(3); in.hit[q == 0 ? K_LEFT : q == 1 ? K_RIGHT : K_DOWN] = true; } } (void)w; return in;
}
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_HOLES, x, 0, INKS_EMBER); }
}  // namespace holes
static const Game GAME_HOLES = { "potholes", "skate home. good luck", nullptr, holes::begin, holes::tick, holes::draw, holes::over, holes::score, holes::bot, holes::poster, false, 2500 };
