// Neither light (nor both combined) may ever flash more than 3 times in any second, whatever plays: make test-light
#define main main_
#include "main.cpp"
#undef main
#include <deque>
struct Meter {
  std::deque<int> on[2], both; float was[2], low[2]; bool up[2] = { false, false }; int here[3] = { 0, 0, 0 }; int win;
  Meter(int w, float f0, float b0) : was{ f0, b0 }, low{ f0, b0 }, win(w) {}
  void step(int k, float f, float b) {
    float now[2] = { f, b };
    for (int i = 0; i < 2; i++) {
      float v = now[i]; if (v < low[i]) low[i] = v;
      if (!up[i] && v > low[i] + .1f) { up[i] = true; on[i].push_back(k); both.push_back(k); }
      if (up[i] && v < was[i]) { up[i] = false; low[i] = v; }
      was[i] = v;
      while (!on[i].empty() && k - on[i].front() >= win) on[i].pop_front();
      here[i] = std::max(here[i], (int)on[i].size());
    }
    while (!both.empty() && k - both.front() >= win) both.pop_front();
    here[2] = std::max(here[2], (int)both.size());
  }
};
static bool settle(int ticks, float &idleFront) {
  int16_t b[192]; frontLight(0); Input z = {};
  for (int k = 0; k < ticks; k++) { consoleTick(z); for (int j = 0; j < 10; j++) synthRender(b, 96); }
  idleFront = frontNow();
  if (backV != 0.0f || pulseNow() != 0.0f) { printf("FAIL: back not 0 after %.1f s (backV=%.4f pulse=%.4f)\n", ticks * DT, backV, pulseNow()); return false; }
  if (idleFront <= 0.0f) { puts("FAIL: front power light is off when idle"); return false; }
  return true;
}
int main() {
  consoleInit(); enterMenu(); int worst = 0; float top = 0, jump = 0, idleF = 0; CheckedCanvas cv; int16_t b[192]; Input z = {}, mash = {}; mash.hit[K_UP] = true;
  // idle: front sits at an exact constant power level; back is exactly 0 after 2 s of nothing
  if (!settle(100, idleF)) return 1;
  for (int k = 0; k < 100; k++) { consoleTick(z); for (int j = 0; j < 10; j++) { synthRender(b, 96); if (frontNow() != idleF) { puts("FAIL: front drifted while idle"); return 1; } } if (backV != 0.0f) { puts("FAIL: back non-zero while idle"); return 1; } }
  printf("idle: front steady %.3f, back %.3f\n", idleF, backV);
  // kicks at every speed: back pulses <= 3/s, front never moves
  for (int bpm : { 60, 120, 180, 240, 400, 900 }) {
    if (!settle(150, idleF)) return 1;
    Meter m(500, frontNow(), pulseNow()); float wasP = 0; double next = 0;
    for (int k = 0; k < 500 * 12; k++) {
      if (k * 2.0 >= next) { next += 60000.0 / bpm; drum(D_KICK, 1); rumble(20, 1); }
      synthRender(b, 96); float p = pulseNow(), f = frontNow();
      if (f != idleF) { puts("FAIL: front moved on kicks"); return 1; }
      top = fmaxf(top, p); jump = fmaxf(jump, fabsf(p - wasP)); wasP = p; m.step(k, f, p);
    }
    printf("%d bpm: front %d, back %d, combined %d a second\n", bpm, m.here[0], m.here[1], m.here[2]);
    worst = std::max(worst, m.here[2]);
  }
  // a note wobbling around "in tune": both lights asked to change as fast as the screen runs
  for (int every : { 1, 2, 4, 7, 12, 20, 30 }) {
    if (!settle(150, idleF)) return 1;
    Meter m(63, frontNow(), backV); float wasF = frontNow(), wasP = pulseNow();
    for (int k = 0; k < 60 * 12; k++) {
      bool good = (k / every) & 1; frontLight(good ? 1 : 0); backLight(good ? 0x07E0 : 0x001F, good ? 1 : .35f); lightsTick();
      for (int j = 0; j < 8; j++) { synthRender(b, 96); jump = fmaxf(jump, fmaxf(fabsf(frontNow() - wasF), fabsf(pulseNow() - wasP))); wasF = frontNow(); wasP = pulseNow(); }
      m.step(k, frontNow(), backV);
    }
    printf("wobble every %d frames: front %d, back %d, combined %d a second\n", every, m.here[0], m.here[1], m.here[2]);
    worst = std::max(worst, m.here[2]);
  }
  // button mashing every frame
  { if (!settle(150, idleF)) return 1;
    Meter m(50, frontNow(), backV); float wasP = 0, mTop = 0;
    for (int k = 0; k < 50 * 12; k++) {
      consoleTick(mash);
      for (int j = 0; j < 10; j++) { synthRender(b, 96); float p = pulseNow(); jump = fmaxf(jump, fabsf(p - wasP)); wasP = p; if (p > mTop) mTop = p; }
      if (frontNow() != idleF) { puts("FAIL: front moved on button mashing"); return 1; }
      m.step(k, frontNow(), backV);
    }
    printf("mash every frame: front %d, back %d, combined %d a second (peak %.2f)\n", m.here[0], m.here[1], m.here[2], mTop);
    if (mTop < .3f) { puts("FAIL: button mashing produced no back pulse"); return 1; }
    worst = std::max(worst, m.here[2]);
    if (!settle(100, idleF)) return 1;
  }
  // mashing mixed with kicks at 180 and 400 bpm
  for (int bpm : { 180, 400 }) {
    if (!settle(150, idleF)) return 1;
    Meter m(50, frontNow(), backV); float wasP = 0; double next = 0;
    for (int k = 0; k < 50 * 12; k++) {
      consoleTick(mash);
      for (int j = 0; j < 10; j++) {
        int s = k * 10 + j; if (s * 2.0 >= next) { next += 60000.0 / bpm; drum(D_KICK, 1); rumble(20, 1); }
        synthRender(b, 96); float p = pulseNow(); jump = fmaxf(jump, fabsf(p - wasP)); wasP = p;
      }
      if (frontNow() != idleF) { puts("FAIL: front moved on mash+kicks"); return 1; }
      m.step(k, frontNow(), backV);
    }
    printf("mash + %d bpm: front %d, back %d, combined %d a second\n", bpm, m.here[0], m.here[1], m.here[2]);
    worst = std::max(worst, m.here[2]);
  }
  // mashing while colour requests start and stop (both same colour and alternating)
  for (int alt = 0; alt < 2; alt++) for (int every : { 1, 2, 4, 7, 12, 20, 30 }) {
    if (!settle(150, idleF)) return 1;
    Meter m(50, frontNow(), backV); float wasP = 0;
    for (int k = 0; k < 50 * 12; k++) {
      bool on = (k / every) & 1; if (on) backLight(alt && ((k / every / 2) & 1) ? 0x001F : 0x07E0, 1);
      lightsTick(); lightTap(.85f);
      for (int j = 0; j < 10; j++) { synthRender(b, 96); float p = pulseNow(); jump = fmaxf(jump, fabsf(p - wasP)); wasP = p; }
      m.step(k, frontNow(), backV);
    }
    printf("mash + colour(%s) every %d: front %d, back %d, combined %d a second\n", alt ? "alt" : "same", every, m.here[0], m.here[1], m.here[2]);
    worst = std::max(worst, m.here[2]);
  }
  // verify back returns to exact 0 within 2 s after a full-brightness app colour hold
  { backLight(0x07E0, 1); for (int k = 0; k < 60; k++) { backLight(0x07E0, 1); lightsTick(); for (int j = 0; j < 10; j++) synthRender(b, 96); }
    if (!settle(100, idleF)) return 1; }
  // presses while frontLight toggles
  for (int every : { 1, 2, 4, 7, 12, 20, 30 }) {
    if (!settle(150, idleF)) return 1;
    Meter m(50, frontNow(), backV); float wasF = frontNow(), wasP = pulseNow();
    for (int k = 0; k < 50 * 12; k++) {
      frontLight((k / every) & 1 ? 1 : 0); consoleTick(mash);
      for (int j = 0; j < 10; j++) { synthRender(b, 96); jump = fmaxf(jump, fmaxf(fabsf(frontNow() - wasF), fabsf(pulseNow() - wasP))); wasF = frontNow(); wasP = pulseNow(); }
      m.step(k, frontNow(), backV);
    }
    printf("mash + frontLight every %d: front %d, back %d, combined %d a second\n", every, m.here[0], m.here[1], m.here[2]);
    worst = std::max(worst, m.here[2]);
  }
  // dimmed screen: back light stays off
  { isDimmed = true; lightTap(1); for (int j = 0; j < 30; j++) synthRender(b, 96); lightsTick();
    if (simBack != 0.0f) { puts("FAIL: back light on while dimmed"); return 1; }
    isDimmed = false; }
  printf("most flashes in any second (per light or combined): %d; brightest pulse %.2f; biggest change in 2 ms %.3f\n", worst, top, jump);
  if (worst > 3 || jump > .08f || top < .3f) { puts("FAIL"); return 1; } puts("ok");
}
