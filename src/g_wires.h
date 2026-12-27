// wires: every pigeon is a note of a real guitar piece. Pluck its string as it reaches the mark and it flies; the note only sounds
// if you play it. What you leave to the band is played by the band, so the piece is whole on every level.
#pragma once
#include "app_chords.h"
#include "songbook.h"
namespace wires {
struct N { uint16_t step; uint8_t s, midi, state; };                       // state: 0 on the wire, 1 good, 2 perfect, 3 missed, 9 the band has it
static const int MAXN = 460, MAXS = 420, HX = 62, Y0 = 21, GAP = 12; static const float PX = 25;
static N n[MAXN]; static int nn, steps, perBar; static uint32_t at[MAXS + 1]; static uint8_t kick[MAXS], beatHat[MAXS]; static int count0;
static const char *SONGS[4] = { "rising sun", "romance", "mountain king", "your chords" }, *LEVEL[3] = { "some of it", "most of it", "every note" };
enum { PICK, RIDE, END, DONE }; static int st, song, lvl = 0, stT, first, sent, drumAt; static uint32_t T0, seen; static float raw, rawMax, t, scroll;
static int streak, best, lamps, okN, missN, hop, stumble, ringT[6], lateT; static bool late; static int botSong, botLvl; static float amp[6], ph[6], roll;
struct Fly { float x, y, vx, vy, t; bool on; }; static Fly fly[10]; static int flyN;
static int mult() { return streak >= 40 ? 4 : streak >= 20 ? 3 : streak >= 8 ? 2 : 1; }
static int score() { static const int TOP[3] = { 4000, 7000, 10000 }; return rawMax > 0 ? (int)(raw / rawMax * TOP[lvl] + .5f) : 0; }
static void put(int step, int s, int midi, int from) { if (nn < MAXN && step < MAXS) n[nn++] = { (uint16_t)step, (uint8_t)s, (uint8_t)midi, (uint8_t)(lvl >= from ? 0 : 9) }; }
static int home(int midi) { int s = 5; while (s > 0 && OPEN_STRING[s] > midi) s--; return s; }
static void notes(const Chord &ch, uint8_t *m) { for (int s = 0; s < 6; s++) m[s] = OPEN_STRING[s] + SHAPES[ch.root][ch.fl][s]; }
static void arpeggio(const uint8_t (*c)[6], const uint8_t *rootPc, int bars, int per) {   // the right hand of a folk song: thumb, then up and down the strings
  static const uint8_t P[3][8] = { { 9, 2, 3, 4, 5, 4 }, { 9, 3, 4, 5, 4, 3 }, { 9, 3, 4, 5, 9, 3, 5, 4 } };
  for (int b = 0; b < bars; b++) {
    const uint8_t *m = c[b]; int root = 0; while (root < 3 && (!m[root] || m[root] % 12 != rootPc[b])) root++;
    for (int k = 0; k < per; k++) {
      int s = P[per == 8 ? 2 : b / 4 & 1][k]; if (s == 9) s = k && m[root + 1] ? root + 1 : root; while (s < 5 && !m[s]) s++; if (!m[s]) s = root;
      put(count0 + b * per + k, s, m[s], k == 0 || k == per / 2 ? 0 : k == per / 2 + 1 || k == per - 1 ? 1 : 2);
    }
    if (b >= 8) { kick[count0 + b * per] = 1; kick[count0 + b * per + per / 2] = 2; for (int k = 0; k < per; k++) beatHat[count0 + b * per + k] = 1; }
  }
  steps = count0 + bars * per; perBar = per;
}
static uint8_t barMidi[32][6], barRoot[32];
static void clockwork(float bpmStep, float bpmEnd) { double f = 0; for (int i = 0; i <= steps; i++) { at[i] = (uint32_t)f; float u = i < count0 ? 0 : (float)(i - count0) / (steps - count0); f += 48000 * 60.0 / (bpmStep + (bpmEnd - bpmStep) * u); } }
static void build() {
  nn = 0; memset(kick, 0, sizeof kick); memset(beatHat, 0, sizeof beatHat);
  if (song == 0) {
    static const Chord V[16] = { {5,MIN},{0,MAJ},{1,MAJ},{3,MAJ}, {5,MIN},{0,MAJ},{2,MAJ},{2,DOM7}, {5,MIN},{0,MAJ},{1,MAJ},{3,MAJ}, {5,MIN},{2,DOM7},{5,MIN},{5,MIN} }; 
    for (int i = 0; i < 32; i++) { notes(V[i & 15], barMidi[i]); barRoot[i] = ROOT_PC[V[i & 15].root]; } count0 = 6; arpeggio(barMidi, barRoot, 32, 6); clockwork(222, 222); setTone(T_WOOD);
  } else if (song == 1) {                                                   // anonymous, Spain, 19th century: tune on the thin string, triplets under it
    static const uint8_t MEL[48] = { 71,71,71, 71,69,67, 67,66,64, 64,67,71, 76,76,76, 76,74,72, 72,71,69, 69,71,72, 71,72,71, 75,72,71, 71,69,67, 67,66,64, 66,66,66, 66,67,66, 64,64,64, 64,64,64 };
    static const uint8_t UND[16][3] = { {40,59,55},{40,59,55},{40,59,55},{40,59,55},{40,59,55},{40,59,55},{45,64,60},{45,64,60},{47,66,63},{47,66,63},{40,59,55},{40,59,55},{47,59,57},{47,59,57},{40,59,55},{40,59,55} };
    count0 = 9; perBar = 9;
    for (int b = 0; b < 16; b++) { put(count0 + b * 9, UND[b][0] < 45 ? 0 : 1, UND[b][0], 0); for (int q = 0; q < 3; q++) { int k = count0 + b * 9 + q * 3; put(k, 5, MEL[b * 3 + q], q ? 0 : 2); put(k + 1, 4, UND[b][1], 1); put(k + 2, 3, UND[b][2], 2); } }
    steps = count0 + 144; clockwork(228, 228); setTone(T_WOBBLE);
  } else if (song == 2) {                                                   // Grieg, 1875, and it does not slow down
    static const uint8_t A[32] = { 47,49,50,52,54,50,54,0, 53,49,53,0,52,48,52,0, 47,49,50,52,54,50,54,59, 57,54,50,54,57,0,0,0 }, F[32] = { 54,56,58,59,61,58,61,0, 62,58,62,0,61,58,61,0, 54,56,58,59,61,58,61,0, 62,58,62,0,61,0,0,0 };
    count0 = 8; perBar = 8; for (int p = 0; p < 6; p++) for (int i = 0; i < 32; i++) { int m = (p == 2 || p == 3 ? F : A)[i], k = count0 + p * 32 + i; if (p > 3 && m) m += 12; if (m) put(k, home(m), m, i % 2 == 0 && i % 4 == 0 ? 0 : i % 2 == 0 || i % 8 > 3 ? 1 : 2); if (p) { if (i % 4 == 0) kick[k] = i % 8 ? 2 : 1; if (p > 1) beatHat[k] = 1; if (p > 3 && i % 8 == 3) kick[k] = 1; } }
    steps = count0 + 192; clockwork(190, 400); setTone(T_AMP);
  } else {                                                                  // whatever she wrote in strings
    lib::load(); lib::Pick p[8]; int c = lib::kept.count; for (int i = 0; i < 8; i++) p[i] = c ? lib::kept.p[i % c] : lib::cur; int bars = c == 3 || c == 6 ? 24 : c == 5 ? 20 : c == 7 ? 21 : 24;
    for (int i = 0; i < bars; i++) { const lib::Pick &q = p[i % (c ? c : 1)]; lib::midi(q, barMidi[i]); barRoot[i] = q.root; } count0 = 8; arpeggio(barMidi, barRoot, bars, 8); clockwork(210, 210); setTone(T_WOBBLE);
  }
  rawMax = 0; int c = 0; for (int i = 0; i < nn; i++) if (!n[i].state) { c++; rawMax += c >= 40 ? 4 : c >= 20 ? 3 : c >= 8 ? 2 : 1; }
}
static void feel() {                                                        // each string is ready with the note of its next bird, or a dull thud
  LiveKey k[6]; uint32_t ear = audioNow() - LATENCY_FRAMES;
  for (int s = 0; s < 6; s++) { k[STRING_KEY[s]] = { (int8_t)s, (float)OPEN_STRING[s], .10f }; for (int i = first; i < nn; i++) { int32_t d = (int32_t)(T0 + at[n[i].step] - ear); if (d > 9600) break; if (n[i].s == s && !n[i].state) { k[STRING_KEY[s]].midi = n[i].midi; k[STRING_KEY[s]].vel = .95f; break; } } }
  liveKeys(k);
}
static void begin() { botSong = rnd(4); botLvl = rnd(3); st = PICK; stT = 0; t = scroll = 0; nn = 0; raw = rawMax = 0; streak = best = okN = missN = 0; lamps = 6; for (int s = 0; s < 6; s++) { amp[s] = 0; ringT[s] = 0; } for (Fly &f : fly) f.on = false; liveKeys(nullptr); hop = stumble = lateT = 0; }
static void ride() { build(); raw = 0; streak = best = okN = missN = first = sent = drumAt = 0; lamps = 6; T0 = audioNow() + 12000; seen = syn::heardN; st = RIDE; stT = 0; hop = stumble = 0; feel(); }
static float xOf(uint32_t f, uint32_t ear) {                                 // where a moment of the music is on the street
  int32_t d = (int32_t)(T0 + f - ear); float spp = at[count0 + 1] > at[count0] ? (at[count0 + 1] - at[count0]) / PX : 500; return HX + d / spp;
}
static void takeOff(float x, float y, bool perfect) { Fly &f = fly[flyN++ % 10]; f = { x, y, rndf(-30, 50), perfect ? -120.0f : -70.0f, 0, true }; }
static void lose() { streak = 0; missN++; if (!stumble) rumble(24, .1f); if (!stumble && lamps > (lvl ? 0 : 1)) lamps--; stumble = 30; }   // a fumble of several notes costs one light
static void judge(int s, uint32_t when) {
  int pick = -1, other = 0; float bd = 1;
  for (int i = first; i < nn; i++) { float d = (int32_t)(when - (T0 + at[n[i].step])) / 48000.0f; if (d < -.20f) break; if (n[i].state || fabsf(d) > .125f) continue; if (n[i].s == s) { if (fabsf(d) < fabsf(bd)) { bd = d; pick = i; } } else other = 1; }
  if (pick < 0) { if (other) { streak = 0; if (stumble < 8) stumble = 8; } return; }
  bool perfect = fabsf(bd) < .055f; N &q = n[pick]; q.state = perfect ? 2 : 1; streak++; okN++; if (streak > best) best = streak; raw += (perfect ? 1 : .6f) * mult(); if (streak % 4 == 0 && lamps < 6) lamps++;
  if (streak == 8 || streak == 20 || streak == 40) { hop = 26; rumble(130, 1); } else rumble(perfect ? 34 : 16, perfect ? .7f : .2f);
  ringT[s] = perfect ? 12 : 6; late = bd > 0; lateT = perfect ? 0 : 18; takeOff(HX + bd * -80, Y0 + (5 - s) * GAP, perfect);
}
static void tick(const Input &in) {
  t += DT; stT++; roll += DT; if (hop) hop--; if (stumble) stumble--; if (lateT) lateT--;
  for (int s = 0; s < 6; s++) { if (ringT[s]) ringT[s]--; float a = stringLevel(s), b = bandLevel(s) * .7f; if (b > a) a = b; amp[s] = a > amp[s] ? a : amp[s] + (a - amp[s]) * .3f; ph[s] += .95f + .23f * s; if (ph[s] > 6.2831853f) ph[s] -= 6.2831853f; }
  for (Fly &f : fly) if (f.on) { f.t += DT; f.x += f.vx * DT; f.y += f.vy * DT; f.vx += 40 * DT; if (f.y < -24) f.on = false; }
  if (st == PICK) {
    scroll += 30 * DT; int d = in.hit[K_DOWN] - in.hit[K_UP], l = in.hit[K_RIGHT] - in.hit[K_LEFT];
    if (d) { song = (song + 4 + d) % 4; static const uint8_t R[4] = { 45, 52, 47, 55 }; setTone(song == 2 ? T_AMP : T_WOOD); pluck(home(R[song]), R[song], .8f); } if (l) { lvl = (lvl + 3 + l) % 3; drum(D_TICK, .5f); }
    if (in.hit[K_A] && stT > 8) ride(); return;
  }
  uint32_t now = audioNow(), ear = now - LATENCY_FRAMES;
  if (st == RIDE) {
    for (; sent < nn && (int32_t)(T0 + at[n[sent].step] - now) < 3400; sent++) if (n[sent].state == 9) syn::pushAt(T0 + at[n[sent].step], syn::E_BAND, n[sent].s, n[sent].midi, .50f);
    for (; drumAt < steps && (int32_t)(T0 + at[drumAt] - now) < 3400; drumAt++) { uint32_t a = T0 + at[drumAt]; int k = drumAt; if (k < count0 ? k % 3 == 0 || (perBar == 8 && k % 2 == 0) : false) syn::pushAt(a, syn::E_DRUM, D_TICK, 0, .7f); if (kick[k]) syn::pushAt(a, syn::E_DRUM, kick[k] == 1 ? D_KICK : D_SNARE, 0, kick[k] == 1 ? .7f : .42f); if (beatHat[k]) syn::pushAt(a, syn::E_DRUM, D_HAT, 0, .22f); }
    uint32_t h = syn::heardN; if (h - seen > 60) seen = h - 60; for (; seen != h; seen++) { syn::Heard &e = syn::heard[seen & 63]; judge(e.s, e.at - LATENCY_FRAMES - 100); }
    for (int i = first; i < nn; i++) { float d = (int32_t)(ear - (T0 + at[n[i].step])) / 48000.0f; if (d < .13f) break; if (!n[i].state) { n[i].state = 3; lose(); } }
    while (first < nn && n[first].state && (int32_t)(ear - (T0 + at[n[first].step])) > 60000) first++;
    feel(); scroll = -(xOf(0, ear) - HX);
    bool played = (int32_t)(ear - (T0 + at[steps])) > 24000; if (played || lamps <= 0) { st = END; stT = 0; liveKeys(nullptr); if (!played) { for (int s = 0; s < 6; s++) band(s, OPEN_STRING[s] - 1 + s % 2, .4f, s * 40); damp(-1); } else if (missN == 0) hop = 26; }
  } else if (st == END && stT > 80) st = DONE;
}
static void bird(GFXcanvas16 &c, const Art &a, float x, float y) { print(c, a, (int)x - 9, (int)y - a.h + 2, INKS_MARIGOLD); }
static void street(GFXcanvas16 &c, float s, int dim) {
  Inks in = INKS_MARIGOLD; c.fillRect(0, 0, W, 118, in[X_INK]); for (int i = 0; i < 26; i++) { uint32_t h = hash2(i, 5); int x = (int)(h % 251 - (int)(s * .04f) % 251 + 251) % 251; dot(c, x, (h >> 9) % 70, in[X_K4], 10 + (h >> 20) % 18); }
  int o = (int)(s * .35f) % A_STREET.w; if (o < 0) o += A_STREET.w; print(c, A_STREET, -o, 72, in); if (o > A_STREET.w - W) print(c, A_STREET, A_STREET.w - o, 72, in);
  c.fillRect(0, 118, W, H - 118, in[X_DUSK]); c.fillRect(0, 118, W, 1, in[X_K4]); int d = (int)s % 48; for (int x = -d - 48; x < W; x += 48) if (x + 20 > 0) c.fillRect(x < 0 ? 0 : x, 131, x < 0 ? 20 + x : 20, 2, in[X_K4]); (void)dim;
}
static void rider(GFXcanvas16 &c, int x) {
  Inks in = INKS_MARIGOLD; int pose, dy = 0; if (hop) { float u = 1 - hop / 26.0f; dy = (int)(-34 * u * (1 - u) * 4 * .55f); pose = u < .12f || u > .85f ? 2 : 3; } else if (stumble) { pose = 2; x += stumble & 2 ? 1 : -1; } else pose = fmodf(roll, 1.9f) < .34f ? 1 : 0;
  const Art *P[4] = { &A_SKATE0, &A_SKATE1, &A_SKATE2, &A_SKATE3 }; for (int i = -13; i < 14; i++) { dot(c, x + i, 129, in[X_INK], 24); dot(c, x + i, 130, in[X_INK], 24); } print(c, *P[pose], x - 18, 130 - 45 + dy + (hop ? 0 : (int)(roll * 7) & 1), in);
}
static void draw(GFXcanvas16 &c) {
  Inks in = INKS_MARIGOLD; char b[24];
  if (st == PICK) {
    street(c, scroll, 0);
    for (int i = 0; i < 4; i++) { int y = 24 + i * 19; bool on = i == song; wire(c, 0, W, y + 3, on ? 3 * sqrtf(amp[0] + amp[1] + amp[2] + amp[3]) : 0, ph[1], 1.2f, in[on ? X_PAPER : X_K2]); int e = type(c, HEAD, 14, y - 1, SONGS[i], in[on ? X_SPOT : X_K4]); if (on) bird(c, (int)(t * 1.3f) % 4 == 3 ? A_BIRD1 : A_BIRD0, e + 18, y + 3); }
    int w = typeW(TYPE, LEVEL[lvl]) + 34; tape(c, 8, 104, w, 15, in[X_SPOT], lvl); keyMark(c, K_LEFT, 17, 111, in[X_INK]); type(c, TYPE, 25, 115, LEVEL[lvl], in[X_INK]); keyMark(c, K_RIGHT, w - 1, 111, in[X_INK]); label(c, W - 40, 104, "A go", in[X_WHITE], in[X_INK], 4); return;
  }
  uint32_t ear = audioNow() - LATENCY_FRAMES; street(c, scroll, 0);
  int p = 300 - (int)scroll % 300; for (int k = -1; k < 1; k++) { int x = p + k * 300; if (x > -20 && x < W + 20) { for (int y = 8; y < 118; y++) for (int i = -1; i < 2; i++) dot(c, x + i, y, in[X_K2], 32); for (int s = 0; s < 6; s++) for (int i = -7; i < 8; i++) dot(c, x + i, Y0 + s * GAP + 2, in[X_K2], 32); } }
  for (int s = 0; s < 6; s++) { int y = Y0 + (5 - s) * GAP; wire(c, 0, W + 30, y, 5.5f * sqrtf(amp[s]), ph[s], 1.7f - .16f * s, amp[s] > .04f ? blend(in[X_K4], in[X_SPOT], amp[s] > .4f ? 32 : (int)(amp[s] * 60) + 8) : in[X_K4]); }
  for (int s = 0; s < 6; s++) {                                              // the mark: a gap in the dark where the bird has to be
    int y = Y0 + (5 - s) * GAP;
    for (int j = -5; j <= 5; j++) { dot(c, HX - 1, y + j, in[X_PAPER], ringT[s] ? 32 : 12); dot(c, HX, y + j, in[X_PAPER], ringT[s] ? 32 : 12); }
  }
  for (int i = nn - 1; i >= first; i--) {                                     // far ones first
    if (n[i].state && n[i].state != 3) continue; float x = xOf(at[n[i].step], ear); if (x > W + 12 || x < -12) continue; int y = Y0 + (5 - n[i].s) * GAP; bool near = x < HX + 16 && !n[i].state; int st9 = step9(t);
    bird(c, n[i].state == 3 || hash2(n[i].step, st9 / 9) % 7 == 0 ? A_BIRD1 : near ? A_BIRDHOT : A_BIRD0, x, y - (amp[n[i].s] > .25f && st9 & 1 ? 1 : 0));
  }
  for (int s = 0; s < 6; s++) { int y = Y0 + (5 - s) * GAP; tape(c, 32, y - 6, 14, 12, ringT[s] ? in[X_SPOT] : in[X_WHITE], s); keyMark(c, STRING_KEY[s], 39, y, in[X_INK]); }
  for (Fly &f : fly) if (f.on) { const Art *F[4] = { &A_BIRD2, &A_BIRD3, &A_BIRD4, &A_BIRD3 }; print(c, *F[(int)(f.t * 16) & 3], (int)f.x - 13, (int)f.y - 16, in); }
  rider(c, st == END && lamps > 0 ? HX - 2 + stT * stT / 14 : HX - 2);
  for (int i = 0; i < 6; i++) { bool on = i < lamps; c.fillCircle(11, 100 - i * 9, on ? 3 : 2, in[on ? X_SPOT : X_K1]); }   // porch lights still on
  int m = mult(); if (m > 1) { snprintf(b, sizeof b, "x%d", m); type(c, HEAD, 4, 28, b, in[X_SPOT]); } if (streak > 2) { snprintf(b, sizeof b, "%d", streak); type(c, TYPE, 5, 42, b, in[X_K5]); }
  snprintf(b, sizeof b, "%d", score()); type(c, TYPE, W - 6 - typeW(TYPE, b), 130, b, in[X_PAPER]); if (lateT) type(c, TYPE, HX + 26, 129, late ? "late" : "early", in[X_K5]);
  if ((int32_t)(ear - T0) < (int32_t)at[count0]) label(c, 84, 98, "pluck it on the line", in[X_WHITE], in[X_INK], 2);
}
static bool over() { return st == DONE; }
static Input bot() {                                                        // plays like a decent beginner: a few hundredths off, forgets one in twelve
  Input in = {}; if (st == PICK) { if (stT % 10 == 9) in.hit[song != botSong ? K_DOWN : lvl != botLvl ? K_RIGHT : K_A] = true; return in; } if (st != RIDE) return in; uint32_t now = audioNow();
  for (int i = first; i < nn; i++) { int32_t d = (int32_t)(T0 + at[n[i].step] + LATENCY_FRAMES - now); if (d > 960) break; if (n[i].state) continue; uint32_t h = hash2(n[i].step, n[i].s + 77); if (h % 12 == 0) continue; int32_t off = (int32_t)(h >> 8) % 4000 - 1200; if (d + off < 480) in.hit[STRING_KEY[n[i].s]] = in.held[STRING_KEY[n[i].s]] = true; } return in;
}
static void poster(GFXcanvas16 &c, int x, float) { print(c, A_P_WIRES, x, 0, INKS_MARIGOLD); }
}  // namespace wires
static const Game GAME_WIRES = { "wires", "every bird is a note", nullptr, wires::begin, wires::tick, wires::draw, wires::over, wires::score, wires::bot, wires::poster, false, 2600 };
