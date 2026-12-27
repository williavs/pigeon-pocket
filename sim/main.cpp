// PC simulator for TINSEL: runs the exact same console, synth, scores, tunes, and game code.
#define SIM_BUILD
#include <algorithm>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <zlib.h>

#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/asan_interface.h>
#endif

#include "../src/handheld.ino"

// Guarded GFXcanvas16: detects any out-of-range buffer write via canaries (+ ASan redzones under make san).
class CheckedCanvas : public GFXcanvas16 {
  static constexpr size_t GUARD = 512;
  uint16_t *raw;
  void poison(bool on) {
#if defined(__SANITIZE_ADDRESS__)
    if (on) {
      __asan_poison_memory_region(raw, GUARD * sizeof(uint16_t));
      __asan_poison_memory_region(raw + GUARD + W * H, GUARD * sizeof(uint16_t));
    } else {
      __asan_unpoison_memory_region(raw, GUARD * sizeof(uint16_t));
      __asan_unpoison_memory_region(raw + GUARD + W * H, GUARD * sizeof(uint16_t));
    }
#else
    (void)on;
#endif
  }
public:
  CheckedCanvas() : GFXcanvas16(W, H, false) {
    raw = (uint16_t *)malloc((W * H + 2 * GUARD) * sizeof(uint16_t));
    if (!raw) { fprintf(stderr, "OOM\n"); exit(1); }
    for (size_t i = 0; i < GUARD; i++) raw[i] = 0xBEEFu;
    memset(raw + GUARD, 0, W * H * sizeof(uint16_t));
    for (size_t i = 0; i < GUARD; i++) raw[GUARD + W * H + i] = 0xCAFEu;
    buffer = raw + GUARD;
    buffer_owned = false;
    poison(true);
  }
  ~CheckedCanvas() { poison(false); free(raw); }
  void verify(const char *ctx) {
    poison(false);
    if (buffer != raw + GUARD || width() != W || height() != H) {
      fprintf(stderr, "FATAL: canvas state corrupted during %s\n", ctx);
      exit(2);
    }
    for (size_t i = 0; i < GUARD; i++) {
      if (raw[i] != 0xBEEFu || raw[GUARD + W * H + i] != 0xCAFEu) {
        fprintf(stderr, "FATAL: canvas out-of-range write detected during %s\n", ctx);
        exit(2);
      }
    }
    poison(true);
  }
};

// Minimal PNG writer using zlib
static void putBE32(std::vector<uint8_t> &out, uint32_t v) {
  out.push_back((v >> 24) & 0xFF); out.push_back((v >> 16) & 0xFF);
  out.push_back((v >> 8) & 0xFF);  out.push_back(v & 0xFF);
}

static void writeChunk(std::vector<uint8_t> &out, const char type[4], const uint8_t *data, uint32_t len) {
  putBE32(out, len);
  size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  if (len) out.insert(out.end(), data, data + len);
  uint32_t crc = (uint32_t)crc32(0L, out.data() + start, 4 + len);
  putBE32(out, crc);
}

static void writePngRGB(const char *path, const uint8_t *rgb, int w, int h) {
  std::vector<uint8_t> raw((size_t)h * (1 + (size_t)w * 3));
  for (int y = 0; y < h; y++) {
    uint8_t *dst = raw.data() + (size_t)y * (1 + (size_t)w * 3);
    dst[0] = 0;
    memcpy(dst + 1, rgb + (size_t)y * w * 3, (size_t)w * 3);
  }
  uLongf zlen = compressBound((uLong)raw.size());
  std::vector<uint8_t> zbuf(zlen);
  if (compress2(zbuf.data(), &zlen, raw.data(), (uLong)raw.size(), 6) != Z_OK) {
    fprintf(stderr, "FATAL: zlib compress failed\n"); exit(1);
  }
  std::vector<uint8_t> png = { 137, 80, 78, 71, 13, 10, 26, 10 };
  std::vector<uint8_t> ihdr;
  putBE32(ihdr, (uint32_t)w); putBE32(ihdr, (uint32_t)h);
  ihdr.insert(ihdr.end(), { 8, 2, 0, 0, 0 }); // 8-bit RGB
  writeChunk(png, "IHDR", ihdr.data(), (uint32_t)ihdr.size());
  writeChunk(png, "IDAT", zbuf.data(), (uint32_t)zlen);
  writeChunk(png, "IEND", nullptr, 0);
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "FATAL: cannot open %s\n", path); exit(1); }
  fwrite(png.data(), 1, png.size(), f);
  fclose(f);
}

static void rgb565ToRGB(uint16_t p, uint8_t &r, uint8_t &g, uint8_t &b) {
  r = (uint8_t)(((p >> 11) & 31) * 255 / 31);
  g = (uint8_t)(((p >> 5)  & 63) * 255 / 63);
  b = (uint8_t)((p & 31) * 255 / 31);
}

static void saveCanvasPNG(const GFXcanvas16 &c, const char *path, int scale = 3) {
  int ow = W * scale, oh = H * scale;
  std::vector<uint8_t> img((size_t)ow * oh * 3);
  const uint16_t *px = c.getBuffer();
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      uint8_t r, g, b;
      rgb565ToRGB(px[y * W + x], r, g, b);
      for (int sy = 0; sy < scale; sy++) {
        for (int sx = 0; sx < scale; sx++) {
          size_t idx = ((size_t)(y * scale + sy) * ow + (x * scale + sx)) * 3;
          img[idx] = r; img[idx + 1] = g; img[idx + 2] = b;
        }
      }
    }
  }
  writePngRGB(path, img.data(), ow, oh);
}

static void stepAudioTick() {
  static int16_t discard[(SYNTH_RATE / 50) * 2];
  simMicStep(SYNTH_RATE / 50);
  synthRender(discard, SYNTH_RATE / 50);
}

static void writeWav(const char *path, const int16_t *stereo, uint32_t frames) {
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "FATAL: cannot open %s\n", path); exit(1); }
  uint32_t dataBytes = frames * 4;
  uint32_t riffSize = 36 + dataBytes;
  uint16_t fmt = 1, ch = 2, align = 4, bits = 16;
  uint32_t sr = SYNTH_RATE, byteRate = SYNTH_RATE * 4, fmtSize = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riffSize, 4, 1, f); fwrite("WAVE", 1, 4, f);
  fwrite("fmt ", 1, 4, f); fwrite(&fmtSize, 4, 1, f); fwrite(&fmt, 2, 1, f);
  fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&byteRate, 4, 1, f);
  fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f);
  fwrite(stereo, 1, dataBytes, f);
  fclose(f);
}

static Key parseKey(const char *s) {
  if (!strcasecmp(s, "LEFT")  || !strcasecmp(s, "L")) return K_LEFT;
  if (!strcasecmp(s, "RIGHT") || !strcasecmp(s, "R")) return K_RIGHT;
  if (!strcasecmp(s, "UP")    || !strcasecmp(s, "U")) return K_UP;
  if (!strcasecmp(s, "DOWN")  || !strcasecmp(s, "D")) return K_DOWN;
  if (!strcasecmp(s, "A")) return K_A;
  if (!strcasecmp(s, "B")) return K_B;
  return K_COUNT;
}

static int parseGameIdx(const char *s) {
  char *end = nullptr;
  long v = strtol(s, &end, 10);
  if (!end || *end != '\0' || v < 0 || v >= NUM_GAMES) {
    fprintf(stderr, "FATAL: invalid game index '%s' (have %d games)\n", s, NUM_GAMES);
    exit(1);
  }
  return (int)v;
}

static void feed(const Input &in) { for (int k = 0; k < K_COUNT; k++) if (in.hit[k]) liveHit(k); }

static int cmdShot(int argc, char **argv) {
  if (argc < 5) { fprintf(stderr, "usage: sim shot <game#|menu|over|scores> <seconds> <out.png> [seed]\n"); return 1; }
  const char *target = argv[2];
  double sec = atof(argv[3]);
  const char *out = argv[4];
  uint32_t seed = (argc >= 6) ? (uint32_t)strtoul(argv[5], nullptr, 10) : 12345u;
  int ticks = (int)lround(sec * 50.0);
  if (ticks < 1) ticks = 1;

  CheckedCanvas cv;
  consoleInit();

  if (!strcmp(target, "boot")) {
    Input none = {};
    int bt = ticks;
    for (int i = 0; i < bt; i++) { consoleTick(none); stepAudioTick(); }
    consoleDraw(cv); cv.verify("shot boot");
  } else if (!strcmp(target, "demo")) {
    enterMenu();
    startGame(0, seed);
    Input none = {};
    for (int i = 0; i < ticks; i++) { consoleTick(none); stepAudioTick(); }
    consoleDraw(cv); cv.verify("shot demo");
  } else if (!strcmp(target, "menu")) {
    enterMenu();
    Input none = {};
    for (int i = 0; i < ticks; i++) { consoleTick(none); stepAudioTick(); }
    consoleDraw(cv); cv.verify("shot menu");
  } else if (!strcmp(target, "over")) {
    selGame = 0;
    curTable = scores_detail::emptyTable();
    lastScore = 420; enterOver();
    Input none = {};
    for (int i = 0; i < ticks; i++) { consoleTick(none); stepAudioTick(); }
    consoleDraw(cv); cv.verify("shot over");
  } else if (!strcmp(target, "scores")) {
    selGame = 0;
    ScoreTable sample = scores_detail::emptyTable();
    const char *inits[4] = { "WIL", "ELF", "JOL", "SNO" };
    const int vals[4] = { 640, 420, 310, 185 };
    sample.count = 4;
    for (int i = 0; i < 4; i++) { memcpy(sample.row[i].init, inits[i], 4); sample.row[i].pts = vals[i]; }
    enterScores(); newRank = 1;
    curTable = sample;
    Input none = {};
    for (int i = 0; i < ticks; i++) { consoleTick(none); stepAudioTick(); }
    consoleDraw(cv); cv.verify("shot scores");
  } else {
    int gi = parseGameIdx(target);
    startGame(gi, seed);
    for (int i = 0; i < ticks; i++) {
      Input bin = GAMES[gi]->bot(); feed(bin);
      GAMES[gi]->tick(bin);
      stepAudioTick();
      if (GAMES[gi]->over()) break;
    }
    GAMES[gi]->draw(cv); cv.verify("shot game");
  }
  saveCanvasPNG(cv, out, 3);
  printf("saved %s\n", out);
  return 0;
}

static int cmdSheet(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: sim sheet <game#> <out.png> [seed]\n"); return 1; }
  int gi = parseGameIdx(argv[2]);
  const char *out = argv[3];
  uint32_t seed = (argc >= 5) ? (uint32_t)strtoul(argv[4], nullptr, 10) : 12345u;

  CheckedCanvas cv;
  consoleInit();
  startGame(gi, seed);

  std::vector<std::vector<uint16_t>> frames;
  const int maxTicks = 120 * 50;
  for (int t = 0; t < maxTicks; t++) {
    Input bin = GAMES[gi]->bot(); feed(bin);
    GAMES[gi]->tick(bin);
    stepAudioTick();
    if (t % 5 == 0 || GAMES[gi]->over()) {
      GAMES[gi]->draw(cv); cv.verify("sheet");
      frames.emplace_back(cv.getBuffer(), cv.getBuffer() + W * H);
    }
    if (GAMES[gi]->over()) break;
  }
  if (frames.empty()) { GAMES[gi]->draw(cv); frames.emplace_back(cv.getBuffer(), cv.getBuffer() + W * H); }

  const int cols = 4, rows = 3, sc = 2, pad = 6;
  int tw = W * sc, th = H * sc;
  int ow = cols * tw + (cols + 1) * pad;
  int oh = rows * th + (rows + 1) * pad;
  std::vector<uint8_t> img((size_t)ow * oh * 3, 18);

  for (int i = 0; i < 12; i++) {
    size_t fi = (frames.size() > 1) ? ((size_t)i * (frames.size() - 1) / 11) : 0;
    const uint16_t *px = frames[fi].data();
    int ox = pad + (i % cols) * (tw + pad);
    int oy = pad + (i / cols) * (th + pad);
    for (int y = 0; y < H; y++) {
      for (int x = 0; x < W; x++) {
        uint8_t r, g, b; rgb565ToRGB(px[y * W + x], r, g, b);
        for (int sy = 0; sy < sc; sy++) for (int sx = 0; sx < sc; sx++) {
          size_t idx = ((size_t)(oy + y * sc + sy) * ow + (ox + x * sc + sx)) * 3;
          img[idx] = r; img[idx + 1] = g; img[idx + 2] = b;
        }
      }
    }
  }
  writePngRGB(out, img.data(), ow, oh);
  printf("saved %s (12 frames from %zu samples, score=%d)\n", out, frames.size(), GAMES[gi]->score());
  return 0;
}

static void printStats(const char *kind, std::vector<double> &secs, std::vector<int> &pts) {
  std::sort(secs.begin(), secs.end());
  std::sort(pts.begin(), pts.end());
  size_t n = secs.size();
  printf("%s: runs=%zu sec(min/med/max)=%.2f/%.2f/%.2f score(min/med/max)=%d/%d/%d\n",
    kind, n, secs.front(), secs[n / 2], secs.back(), pts.front(), pts[n / 2], pts.back());
}

static int cmdSoak(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: sim soak <game#> <runs> [seed]\n"); return 1; }
  int gi = parseGameIdx(argv[2]);
  int runs = atoi(argv[3]);
  if (runs < 1) runs = 1;
  uint32_t baseSeed = (argc >= 5) ? (uint32_t)strtoul(argv[4], nullptr, 10) : 777u;

  CheckedCanvas cv;
  const int MAX_TICKS = 20 * 60 * 50; // 20 minutes hard limit
  const Game *g = GAMES[gi];

  for (int mode = 0; mode < 2; mode++) {
    std::vector<double> secs;
    std::vector<int> pts;
    secs.reserve((size_t)runs); pts.reserve((size_t)runs);

    for (int r = 0; r < runs; r++) {
      uint32_t seed = baseSeed + (uint32_t)(mode * 100000 + r * 997);
      uint32_t mashRng = seed ^ 0x9E3779B9u;
      auto nextMash = [&]() -> uint32_t {
        mashRng ^= mashRng << 13; mashRng ^= mashRng >> 17; mashRng ^= mashRng << 5;
        return mashRng;
      };
      stopTune();
      rndSeed(seed);
      g->start();

      Input prev = {};
      int holdLeft = 0;
      bool curHeld[K_COUNT] = {};
      int t = 0;
      for (; t < MAX_TICKS; t++) {
        Input in = {};
        if (mode == 0) {
          in = g->bot(); feed(in);
        } else {
          if (holdLeft <= 0) {
            holdLeft = 1 + (int)(nextMash() % 8);
            uint32_t bits = nextMash();
            for (int k = 0; k < K_COUNT; k++) curHeld[k] = ((bits >> k) & 1u) && ((nextMash() & 3u) == 0);
          }
          holdLeft--;
          for (int k = 0; k < K_COUNT; k++) {
            in.held[k] = curHeld[k];
            in.hit[k] = curHeld[k] && !prev.held[k];
          }
          prev = in; feed(in);
        }
        g->tick(in);
        stepAudioTick();
        if (t % 5 == 0 || g->over()) { g->draw(cv); cv.verify(mode == 0 ? "soak bot" : "soak mash"); }
        if (g->over()) break;
      }
      if (!g->over()) {
        fprintf(stderr, "FATAL: %s run %d (seed %u) exceeded 20 minutes without over()\n",
          mode == 0 ? "bot" : "mash", r, seed);
        return 1;
      }
      secs.push_back((double)t / 50.0);
      pts.push_back(g->score());
    }
    printStats(mode == 0 ? "bot " : "mash", secs, pts);
  }
  return 0;
}

static int cmdWav(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: sim wav <jingle|deck|wish|carol|sfx> <out.wav>\n"); return 1; }
  const char *name = argv[2], *out = argv[3];
  synthInit();
  synthSetMasterVol(10, true);
  stopTune();

  std::vector<int16_t> samples;
  if (!strcasecmp(name, "sfx")) {
    const int stepFrames = SYNTH_RATE / 2;
    samples.resize((size_t)(SFX_COUNT * stepFrames + SYNTH_RATE / 2) * 2, 0);
    for (int i = 0; i < SFX_COUNT; i++) {
      sfx((Sfx)i, 1.0f);
      synthRender(samples.data() + (size_t)i * stepFrames * 2, stepFrames);
    }
    synthRender(samples.data() + (size_t)SFX_COUNT * stepFrames * 2, SYNTH_RATE / 2);
  }
  int peak = 0;
  for (int16_t s : samples) { int a = abs((int)s); if (a > peak) peak = a; }
  writeWav(out, samples.data(), (uint32_t)(samples.size() / 2));
  printf("saved %s (%.2fs, peak=%d)\n", out, (double)(samples.size() / 2) / SYNTH_RATE, peak);
  return 0;
}

static int cmdPlay(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "usage: sim play \"<sec:KEY ...>\" [out.png]\n"); return 1; }
  const char *script = argv[2];
  const char *out = (argc >= 4) ? argv[3] : "/tmp/tinsel-play.png";

  struct Ev { int startTick, endTick; Key k; };
  std::vector<Ev> evs; int shotAt[32], nShots = 0, hzAt[32], nHz = 0; double hzVal[32];
  int maxTick = 100;
  char *copy = strdup(script);
  for (char *tok = strtok(copy, " \t"); tok; tok = strtok(nullptr, " \t")) {
    char *col = strchr(tok, ':');
    if (!col) { fprintf(stderr, "FATAL: bad script token '%s'\n", tok); free(copy); return 1; }
    *col = '\0';
    double t = atof(tok);
    char *kstr = col + 1;
    if (!strncmp(kstr, "HZ", 2)) { hzAt[nHz] = (int)lround(t * 50); hzVal[nHz++] = atof(kstr + 2); continue; }
    if (!strcmp(kstr, "SHOT")) { if (nShots < 32) { shotAt[nShots++] = (int)lround(t * 50); if (shotAt[nShots - 1] + 1 > maxTick) maxTick = shotAt[nShots - 1] + 1; } continue; }
    int holdMs = 120;
    char *col2 = strchr(kstr, ':');
    if (col2) { *col2 = '\0'; holdMs = atoi(col2 + 1); }
    Key k = parseKey(kstr);
    if (k == K_COUNT) { fprintf(stderr, "FATAL: unknown key '%s'\n", kstr); free(copy); return 1; }
    int st = (int)lround(t * 50.0);
    int ht = (holdMs * 50 + 999) / 1000; if (ht < 1) ht = 1;
    evs.push_back({ st, st + ht, k });
    if (st + ht + 50 > maxTick) maxTick = st + ht + 50;
  }
  free(copy);

  CheckedCanvas cv;
  consoleInit();
  bool prevHeld[K_COUNT] = {};
  for (int t = 0; t <= maxTick; t++) {
    Input in = {};
    for (const Ev &e : evs) if (t >= e.startTick && t < e.endTick) in.held[e.k] = true;
    for (int k = 0; k < K_COUNT; k++) {
      in.hit[k] = in.held[k] && !prevHeld[k];
      prevHeld[k] = in.held[k];
    }
    for (int k = 0; k < nHz; k++) if (hzAt[k] == t) simMicHz = hzVal[k];
    for (int k = 0; k < K_COUNT; k++) if (in.hit[k]) liveHit(k);
    consoleTick(in);
    stepAudioTick();
    if (t % 2 == 0) consoleDraw(cv);
    for (int s = 0; s < nShots; s++) if (shotAt[s] == t) { consoleDraw(cv); char f[256]; snprintf(f, sizeof f, "%s.%d.png", out, s); saveCanvasPNG(cv, f, 3); }
  }
  consoleDraw(cv); cv.verify("play");
  saveCanvasPNG(cv, out, 3);
  printf("saved %s (ticks=%d screen=%d)\n", out, maxTick, (int)screen);
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: sim <shot|sheet|soak|wav|play> ...\n");
    return 1;
  }
  if (!strcmp(argv[1], "shot"))  return cmdShot(argc, argv);
  if (!strcmp(argv[1], "sheet")) return cmdSheet(argc, argv);
  if (!strcmp(argv[1], "soak"))  return cmdSoak(argc, argv);
  if (!strcmp(argv[1], "wav"))   return cmdWav(argc, argv);
  if (!strcmp(argv[1], "play"))  return cmdPlay(argc, argv);
  fprintf(stderr, "unknown command: %s\n", argv[1]);
  return 1;
}
