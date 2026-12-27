// Renders the instrument to wav files so test_sound.py can measure it: ./sound <outdir>
#define SIM_BUILD
#include <algorithm>
#include <vector>
#include <string>
#include "../src/synth.h"
#include "../src/hw.h"
void leave() {}
#include "../src/app_beats.h"
static std::vector<int16_t> buf;
static void runFrames(int n) { size_t o = buf.size(); buf.resize(o + (size_t)n * 2); for (int i = 0; i < n; i += 96) synthRender(&buf[o + (size_t)i * 2], n - i < 96 ? n - i : 96); }
static void run(float sec) { runFrames((int)(sec * 48000)); }
static void save(std::string p) { FILE *f = fopen(p.c_str(), "wb"); uint32_t d = buf.size() * 2, v; auto w4 = [&](uint32_t x) { v = x; fwrite(&v, 4, 1, f); }; auto w2 = [&](uint16_t x) { fwrite(&x, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); w4(36 + d); fwrite("WAVEfmt ", 1, 8, f); w4(16); w2(1); w2(2); w4(48000); w4(192000); w2(4); w2(16); fwrite("data", 1, 4, f); w4(d); fwrite(buf.data(), 1, d, f); fclose(f); buf.clear(); }
static void quiet() { size_t n = buf.size(); damp(-1); run(1.2f); buf.resize(n); }
static void strum(const int *fr, float vel, float gap, bool up) { int k = 0; for (int j = 0; j < 6; j++) { int s = up ? 5 - j : j; if (fr[s] < 0) continue; pluck(s, OPEN_STRING[s] + fr[s], vel * (up ? .8f : 1), gap * k++); } }
int main(int c, char **v) {
  std::string d = v[1]; d += "/"; synthInit(); synthSetMasterVol(10, true);
  for (int s = 0; s < 6; s++) { for (int fr = 0; fr <= 12; fr++) { pluck(s, OPEN_STRING[s] + fr, .8f); run(1.5f); quiet(); } save(d + "tune" + std::to_string(s) + ".wav"); }   // tuning
  for (int s = 0; s < 6; s++) { pluck(s, OPEN_STRING[s], .8f); run(6); quiet(); } save(d + "decay.wav");
  static const int EM[6] = { 0, 2, 2, 0, 0, 0 }, C[6] = { -1, 3, 2, 0, 1, 0 }, G[6] = { 3, 2, 0, 0, 0, 3 }, D[6] = { -1, -1, 0, 2, 3, 2 }, E5[6] = { 0, 2, 2, -1, -1, -1 }, G5[6] = { 3, 5, 5, -1, -1, -1 }, A5[6] = { -1, 0, 2, 2, -1, -1 };
  const char *N[3] = { "wood", "wobble", "amp" };
  for (int t = 0; t < 3; t++) {
    setTone((Tone)t); const int *P[4] = { t == 2 ? E5 : EM, t == 2 ? G5 : C, t == 2 ? A5 : G, t == 2 ? E5 : D };
    for (int b = 0; b < 4; b++) { strum(P[b], .9f, 12, false); run(.857f); strum(P[b], .6f, 9, true); run(.4285f); strum(P[b], .8f, 9, false); run(.4285f); }
    run(2.5f); save(d + "strum_" + N[t] + ".wav"); quiet();
  }
  setTone(T_WOOD); for (int i = 0; i < 40; i++) { strum(EM, 1, 0, false); run(.43f); } save(d + "peak.wav"); quiet();                                        // loudest thing she can do
  for (int i = 0; i < 30; i++) { pluck(i % 6, OPEN_STRING[i % 6] + (i * 5) % 12, 1); run(.11f); } for (int i = 0; i < 20; i++) { pluck(2, 50 + i % 3 * 2, .9f); run(.09f); if (i % 4 == 3) { damp(-1); run(.12f); } } save(d + "fast.wav"); quiet();
  for (int b = 0; b < 4; b++) for (int e = 0; e < 8; e++) { if (e == 0 || e == 5) drum(D_KICK); if (e == 2 || e == 6) drum(D_SNARE); drum(D_HAT, e & 1 ? .5f : .9f); run(.25f); } save(d + "drums.wav");
  for (int i = 0; i < SFX_COUNT; i++) { sfx((Sfx)i); run(.6f); } save(d + "sfx.wav");
  synthSetMasterVol(7, true); setTone(T_WOOD); for (int b = 0; b < 4; b++) { strum(b & 1 ? C : EM, .9f, 12, false); drum(D_KICK); run(.5f); drum(D_SNARE); run(.5f); } wheels(.12f); run(1); wheels(.3f, 3.4f); run(1); wheels(0); for (size_t i = 0; i < buf.size(); i += 192) speakerStage(&buf[i], 96); save(d + "speaker.wav");
  quiet();

  // ---- beats v2: timing + choke probe for all 33 baked samples ----
  FILE *mf = fopen((d + "beats_meta.json").c_str(), "w");
  fprintf(mf, "{\n  \"probe\": [");
  synthSetMasterVol(10, true);
  setTone(T_WOBBLE);
  uint32_t probeOrigin = audioNow();
  static const int OFFSETS[7] = { 0, 13, 29, 47, 63, 81, 95 };
  for (int id = 0; id < SMP_COUNT; id++) {
    uint32_t target = audioNow() + 2400u + (uint32_t)OFFSETS[id % 7];
    smp(id, 0.9f, 0.0f, target);
    fprintf(mf, "%s{\"id\":%d,\"at\":%u}", id ? "," : "", id, (unsigned)(target - probeOrigin));
    runFrames(31200); // 0.65 s so every sample finishes completely before the next
  }
  // Choke test: open hat alone (0.45 s), then open hat cut by closed hat 80 ms later (0.45 s)
  uint32_t chokeBase = audioNow();
  uint32_t openSoloAt = chokeBase + 2400;
  smp(15, 0.9f, 0.0f, openSoloAt); // 808 open hat
  runFrames(24000);
  uint32_t openCutAt = audioNow() + 2400;
  smp(15, 0.9f, 0.0f, openCutAt);
  smp(14, 0.9f, 0.0f, openCutAt + 3840); // 808 closed hat 80 ms later
  runFrames(24000);
  save(d + "beats_probe.wav");
  fprintf(mf, "],\n  \"choke\": {\"solo_at\":%u,\"cut_at\":%u,\"choke_at\":%u},\n  \"beats\": [\n",
    (unsigned)(openSoloAt - probeOrigin), (unsigned)(openCutAt - probeOrigin), (unsigned)(openCutAt + 3840 - probeOrigin));

  // ---- render all 12 ready-made beats, 4 bars each ----
  struct HitRec { uint32_t rel; int row, st; };
  static std::vector<HitRec> hits;
  static uint32_t beatOrigin = 0;
  beats::simOnHit = [](uint32_t at, int row, int st) {
    hits.push_back({ at - beatOrigin, row, st });
  };

  for (int bi = 0; bi < beats::NUM_BEATS; bi++) {
    quiet();
    hits.clear();
    synthSetMasterVol(10, true);
    beats::begin();
    beats::loadBeat(bi, false);
    beatOrigin = audioNow();
    uint32_t firstStepRel = beats::nextFrame - beatOrigin;

    Input empty = {};
    while (beats::bar < 4) {
      beats::tick(empty);
      runFrames(SYNTH_RATE / 50); // exact 20 ms tick
    }
    beats::on = false;
    // Drain audio through end of 4th bar + 0.35 s tail so final hits ring cleanly
    uint32_t endTarget = beats::nextFrame + (uint32_t)(0.35f * SYNTH_RATE);
    if ((int32_t)(endTarget - audioNow()) > 0) runFrames((int)(endTarget - audioNow()));

    std::string slug = beats::PRESET[bi].name;
    for (char &ch : slug) if (ch == ' ') ch = '_';
    std::string wavName = "beat_" + slug + ".wav";
    save(d + wavName);

    fprintf(mf, "    {\"name\":\"%s\",\"wav\":\"%s\",\"bpm\":%d,\"swing\":%d,\"kit\":%d,\"t0\":%u,\"hits\":[",
      beats::PRESET[bi].name, wavName.c_str(), (int)beats::s.bpm, (int)beats::s.swing, (int)beats::s.kit, (unsigned)firstStepRel);
    for (size_t i = 0; i < hits.size(); i++) {
      fprintf(mf, "%s[%u,%d,%d]", i ? "," : "", (unsigned)hits[i].rel, hits[i].row, hits[i].st);
    }
    fprintf(mf, "]}%s\n", bi + 1 < beats::NUM_BEATS ? "," : "");
  }
  beats::simOnHit = nullptr;
  fprintf(mf, "  ]\n}\n");
  fclose(mf);
}
