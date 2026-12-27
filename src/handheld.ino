// pigeon pocket: a one-off console (ESP32-S3), and the same code in a PC simulator. Start with AGENTS.md. Contract: game.h.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "synth.h"
#include "scores.h"
#include "hw.h"
#include "zine.h"
#include "games.h"

static constexpr float SLEEP_IDLE_S = 300.0f;         // auto-sleep after 5 min idle on battery; 60 min if metronome/beats/loop left playing
static constexpr float SLEEP_PLAY_S = 3600.0f;        // hard sleep cap when metronome, beats or sampler loop is left running with no button

static ScreenId screen = SCR_BOOT;
static float uiTime = 0, screenTime = 0, idleTime = 0, slide = 0, wipe = 9;
static int selGame = 0, volStep = 5, brightStep = 8, row = 0, abHold = 0, lastScore = 0, newRank = -1, initSlot = 0, holdT = 0;
static bool qualifies = false, isDimmed = false, botOverride = false, wantLeave = false, wakeGuard = false, sleepFlushTried = false;
static constexpr uint32_t RTC_SLEEP_MAGIC = 0x534C5031u;
#ifndef SIM_BUILD
RTC_DATA_ATTR static uint32_t rtcSleepMagic = 0;
RTC_DATA_ATTR static int rtcSelGame = 0;
#else
static uint32_t rtcSleepMagic = 0;
static int rtcSelGame = 0;
#endif
static char initials[4] = "MAT";
static ScoreTable curTable = {};
static uint32_t runSeed = 0xC0512026u;
static uint16_t *old = nullptr;                      // the sheet that was in the copier before: shown right of the light while it passes
static void (*pending)() = nullptr;                  // change of screen, carried out by consoleDraw() once the old one is copied
static float bAmp[6], bPh[6];

static uint16_t backCol = 0, backWant = 0; static float backV = 0, backWantV = 0; static bool backAsked = false;
void backLight(uint16_t c, float v) { backWant = c; backWantV = v; backAsked = true; }
static uint16_t appColour(const char *n) {            // the ink each app is printed in
  static const struct { const char *n; const uint16_t *in; } T[] = { { "wires", INKS_MARIGOLD }, { "beats", INKS_MARIGOLD }, { "read me", INKS_MARIGOLD }, { "ask", INKS_BLUE }, { "tuner", INKS_BLUE }, { "zine", INKS_BLUE }, { "chords", INKS_MOSS }, { "click", INKS_PLUM } };
  for (auto &t : T) if (!strcmp(t.n, n)) return t.in[X_SPOT]; return INKS_EMBER[X_SPOT];
}
static void lightsTick() {                            // the back one: off by default, pulses in the app's colour unless an app asks for a colour
  uint16_t appCol = screen == SCR_BOOT ? INKS_EMBER[X_SPOT] : appColour(GAMES[selGame]->name);
  // SAFETY, do not loosen (see lightStep in synth.h): a new colour at most twice a second, through dark, and it can only swell slowly
  static uint16_t holdCol = 0; static float holdV = 0; static bool holdOn = false, holdFade = false; static int since = 30;
  if (since < 30) since++;
  bool want = backAsked && backWantV > 0; backAsked = false;
  if (want) {
    if (!holdOn) { if (syn::flashTry()) { holdOn = holdFade = true; holdCol = backWant; holdV = backWantV; since = 0; } }
    else if (backWant != holdCol) { if (since >= 30 && syn::flashTry()) { holdCol = backWant; holdV = backWantV; since = 0; } }
    else holdV = backWantV;
  } else { holdOn = false; holdV = 0; }
  if (holdOn) {
    if (backCol != holdCol && backV > .06f) backV *= .80f;
    else { backCol = holdCol; float d = (holdV - backV) * .10f; backV += d > .02f ? .02f : d < -.02f ? -.02f : d; }
  } else if (holdFade) {
    float d = -backV * .10f; if (d > -.008f) d = -.008f; if (d < -.02f) d = -.02f; backV += d;
    if (backV <= 0) { backV = 0; holdFade = false; }
  } else {
    float p = pulseNow(); if (backV <= .10f) backCol = appCol; backV = p;
  }
  syn::backBusy = want || holdOn || holdFade;
  hwLights(.35f + .065f * brightStep, backCol, backV, isDimmed);
}
static void loadTable() { curTable = scoresLoad(GAMES[selGame]->name, GAMES[selGame]->uncle); }
static void openStrings(float vel) { LiveKey k[6]; for (int i = 0; i < 6; i++) k[STRING_KEY[i]] = { (int8_t)i, (float)OPEN_STRING[i] + (i == 1 || i == 2 ? 2 : 0), vel }; setTone(T_WOBBLE); liveKeys(k); }   // E minor
static void startGame(int idx, uint32_t seed) {
  selGame = idx; stopTune(); damp(-1); liveKeys(nullptr); setTone(T_WOOD); rndSeed(seed ? seed : (++runSeed * 2654435761u)); GAMES[idx]->start(); abHold = 0; screen = SCR_PLAY; screenTime = 0; wantLeave = false;
}
static int hintsLeft = 6;                             // the first few times something opens, say how to get out of it
static float hintT = 9;
static void doStart() { startGame(selGame, 0); if (hintsLeft > 0) { hintsLeft--; hintT = 0; hintsSave(hintsLeft); } }
static void enterBoot() { screen = SCR_BOOT; screenTime = 0; holdT = 0; openStrings(.8f); }
static void enterMenu() { frontLight(0); stopTune(); wheels(0); damp(-1); liveKeys(nullptr); setTone(T_WOBBLE); screen = SCR_MENU; screenTime = 0; slide = 0; botOverride = false; loadTable(); }
static void enterOver() { wheels(0); loadTable(); qualifies = scoresQualifies(curTable, lastScore); initSlot = 0; newRank = -1; screen = SCR_OVER; screenTime = 0; stopTune(); }
static void enterScores() { loadTable(); screen = SCR_SCORES; screenTime = 0; }
static void go(void (*f)()) { if (!pending) pending = f; }
void leave() { wantLeave = true; }

static bool shouldSleep(const SleepState &s) {
  if (s.usb || s.held || s.bot || s.recording || s.writing) return false;
  bool playing = s.metronome || s.beats || s.looping;
  return s.idleS >= (playing ? SLEEP_PLAY_S : SLEEP_IDLE_S);
}
static SleepState curSleepState(bool btnHeld) {
  const Game *g = GAMES[selGame];
  return {
    idleTime, hwUsbHost(), btnHeld, botOverride,
    screen == SCR_PLAY && g == &APP_CLICK && click::on,
    screen == SCR_PLAY && g == &APP_BEATS && beats::on,
    sampler::isRecording(),
    screen == SCR_PLAY && g == &APP_SAMPLER && sampler::isPlaying(),
    sampler::isWriting()
  };
}
static bool prepareSleep() {
  // Save everything A+B-out saves today using each app's own save path (no new storage).
  // A game in progress (SCR_PLAY/SCR_PAUSE with !g->app) is lost on sleep; this is accepted.
  beats::on = false; beats::sheetOpen = false; beats::save();
  if (lib::loaded) lib::save();
  if (click::loaded) { click::save(); click::on = false; }
  zine::save();
  if (screen == SCR_OVER && qualifies && newRank < 0) {
    newRank = scoresInsert(GAMES[selGame]->name, initials, lastScore, GAMES[selGame]->uncle);
    qualifies = false;
  }
  settingsSave(volStep, brightStep);
  if (!sampler::flushForSleep()) return false;   // unsaved sampler data failed to write: do not sleep
  rtcSelGame = selGame; rtcSleepMagic = RTC_SLEEP_MAGIC;
  return true;
}
static bool enterSleep() {
  if (!prepareSleep()) return false;
  hwSleep();
  return true;
}

static void consoleInit(bool fromSleep = false) {
  scoresInit(); settingsLoad(volStep, brightStep); hintsLeft = hintsLoad(); synthInit(); synthSetMasterVol(volStep); hwSetBacklight(brightStep, false);
  if (!old) old = (uint16_t *)hwBigAlloc(W * H * 2); if (old) memset(old, 0, W * H * 2);
  if (fromSleep && rtcSleepMagic == RTC_SLEEP_MAGIC && rtcSelGame >= 0 && rtcSelGame < NUM_GAMES) selGame = rtcSelGame;
  rtcSleepMagic = 0;
  uiTime = idleTime = 0; isDimmed = botOverride = sleepFlushTried = false; wakeGuard = fromSleep; pending = nullptr; loadTable();
  if (fromSleep) enterMenu(); else enterBoot();
  wipe = -.25f;
}

static bool resting();
static void consoleStep(const Input &in);
static void consoleTick(const Input &in) { consoleStep(in); lightsTick(); if (!wakeGuard) for (bool h : in.hit) if (h) { lightTap(.85f); break; } }
static void consoleStep(const Input &in) {
  uiTime += DT; screenTime += DT; if (hintT < 9) hintT += DT; if (wipe < 9) wipe += DT / .42f;
  bool any = false, held = false; for (int i = 0; i < K_COUNT; i++) { any |= in.hit[i]; held |= in.held[i]; }
  if (wakeGuard) { if (any || held) idleTime = 0; if (!held && screenTime >= .25f) wakeGuard = false; return; }
  if (any && resting()) { idleTime = 0; sleepFlushTried = false; if (isDimmed) { isDimmed = false; hwSetBacklight(brightStep, false); } return; }
  if (any || held) { idleTime = 0; sleepFlushTried = false; if (isDimmed) { isDimmed = false; hwSetBacklight(brightStep, false); return; } }
  else if ((idleTime += DT) >= 180 && !isDimmed && !(screen == SCR_PLAY && botOverride)) { isDimmed = true; hwSetBacklight(brightStep, true); }
  if (idleTime >= SLEEP_IDLE_S && sampler::anyDirty() && !sampler::isRecording() && !sleepFlushTried) { if (!synthBusy()) { sleepFlushTried = true; sampler::flushSave(); } else if (idleTime >= SLEEP_PLAY_S) { sleepFlushTried = true; sampler::flushForSleep(); } }
  if (shouldSleep(curSleepState(any || held))) { enterSleep(); return; }
  slide *= .74f; if (fabsf(slide) < .6f) slide = 0;
  if (pending) return;

  if (screen == SCR_BOOT) {
    if (screenTime - DT < .62f && screenTime >= .62f) { for (int s = 0; s < 6; s++) { pluck(s, OPEN_STRING[s] + (s == 1 || s == 2 ? 2 : 0), .62f, s * 34); rumble(20, .2f + s * .1f, s * 34); } }
    for (int s = 0; s < 6; s++) { float a = stringLevel(s); bAmp[s] = a > bAmp[s] ? a : bAmp[s] + (a - bAmp[s]) * .3f; bPh[s] += .9f + .21f * s; if (bPh[s] > 6.2831853f) bPh[s] -= 6.2831853f; }
    holdT = held ? holdT + 1 : 0; if (any) rumble(20, .5f); if (holdT == 35) { rumble(60, 1); go(enterMenu); }
  } else if (screen == SCR_MENU) {
    sampler::flushSave();
    int d = in.hit[K_RIGHT] - in.hit[K_LEFT];
    if (d) { selGame = (selGame + NUM_GAMES + d) % NUM_GAMES; slide = d * W; static const uint8_t N[6] = { 52, 55, 59, 62, 64, 67 }; pluck(selGame % 6, N[selGame % 6], .55f); rumble(18, .5f); loadTable(); }
    else if (in.hit[K_A]) { rumble(45, 1); go(doStart); }
    else if (in.hit[K_B]) { row = 0; screen = SCR_SETTINGS; }
  } else if (screen == SCR_SETTINGS) {
    if (in.hit[K_UP] || in.hit[K_DOWN]) { row ^= 1; drum(D_TICK, .4f); }
    int d = in.hit[K_RIGHT] - in.hit[K_LEFT];
    if (d) {
      if (!row) { volStep = volStep + d < 0 ? 0 : volStep + d > 10 ? 10 : volStep + d; synthSetMasterVol(volStep); }
      else { brightStep = brightStep + d < 1 ? 1 : brightStep + d > 10 ? 10 : brightStep + d; hwSetBacklight(brightStep, false); }
      pluck(3, 55, .7f); pluck(5, 64, .7f, 15);
    }
    if (in.hit[K_A] || in.hit[K_B]) { settingsSave(volStep, brightStep); screen = SCR_MENU; }
  } else if (screen == SCR_PLAY) {
    const Game *g = GAMES[selGame];
    if (!g->app) { if (in.held[K_A] && in.held[K_B]) { if (++abHold >= 40) { row = 0; screen = SCR_PAUSE; abHold = 0; wheels(0); drum(D_KICK, .6f); return; } } else abHold = 0; }
    if (botOverride) { Input b = g->bot(); for (int k = 0; k < K_COUNT; k++) if (b.hit[k]) liveHit(k); g->tick(b); } else g->tick(in);
    if (wantLeave) { wantLeave = false; go(enterMenu); }
    else if (g->over()) { lastScore = g->score(); go(enterOver); }
  } else if (screen == SCR_PAUSE) {
    if (in.hit[K_UP]) { row = (row + 2) % 3; drum(D_TICK, .4f); } else if (in.hit[K_DOWN]) { row = (row + 1) % 3; drum(D_TICK, .4f); }
    else if (in.hit[K_B]) screen = SCR_PLAY;
    else if (in.hit[K_A]) { if (row == 0) screen = SCR_PLAY; else go(row == 1 ? doStart : enterMenu); }
  } else if (screen == SCR_OVER) {
    if (screenTime < .5f) return;                    // she was mashing a second ago
    if (qualifies) {
      char &ch = initials[initSlot]; int d = in.hit[K_UP] - in.hit[K_DOWN]; if (d) { ch = 'A' + (ch - 'A' + 26 + d) % 26; pluck(3, 55 + (ch - 'A') / 2, .5f); }
      if (in.hit[K_LEFT]) initSlot = (initSlot + 2) % 3; if (in.hit[K_RIGHT]) initSlot = (initSlot + 1) % 3; if (in.hit[K_B] && initSlot) initSlot--;
      if (in.hit[K_A]) { if (initSlot < 2) { initSlot++; pluck(4, 59 + initSlot * 2, .6f); } else { newRank = scoresInsert(GAMES[selGame]->name, initials, lastScore, GAMES[selGame]->uncle); for (int s = 0; s < 6; s++) pluck(s, OPEN_STRING[s], .8f, s * 14); go(enterScores); } }
    } else if (in.hit[K_A]) go(doStart); else if (in.hit[K_B]) go(enterMenu); else if (in.hit[K_UP] || in.hit[K_DOWN]) go(enterScores);
  } else if (screen == SCR_SCORES) { if (in.hit[K_A]) go(doStart); else if (in.hit[K_B]) go(enterMenu); }
}

static bool resting() { return (screen == SCR_BOOT || screen == SCR_MENU) && idleTime > 40 && zine::filled(); }   // her own pages, when nobody is touching it
static void drawScreen(GFXcanvas16 &c) {
  if (resting()) { zine::show(c, idleTime - 40); return; }
  Inks in = INKS_EMBER; const Game *g = GAMES[selGame]; char b[40];
  if (screen == SCR_BOOT) {
    print(c, A_BOOT, 0, 0, in); bool ring = false;
    for (int s = 0; s < 6; s++) { ring |= bAmp[s] > .05f; wire(c, -8, W + 8, 85 - 11.5f * s, 5.5f * sqrtf(bAmp[s]), bPh[s], 2.4f - .26f * s, bAmp[s] > .04f ? blend(in[X_INK], in[X_SPOT], bAmp[s] > .5f ? 32 : (int)(bAmp[s] * 44) + 10) : in[X_INK]); }
    int st = step9(uiTime); for (int i = 0; i < 7; i++) printC(c, *A_LETTER[i][ring ? (st + i * 2 + (int)(hash2(st, i) & 1)) % 3 : 0], LETTER_AT[i][0], LETTER_AT[i][1], in);
    print(c, A_ONE, 6, 2, in);
    if (screenTime > 4) label(c, 116, 117, "hold one to open", in[X_WHITE], in[X_INK], step9(uiTime) / 3 % 3);
    if (holdT > 4) c.fillRect(0, H - 3, holdT * W / 35, 3, in[X_WHITE]);
  } else if (screen == SCR_MENU || screen == SCR_SETTINGS) {
    int x = (int)slide; g->poster(c, x, uiTime); if (x) GAMES[(selGame + NUM_GAMES + (x > 0 ? -1 : 1)) % NUM_GAMES]->poster(c, x > 0 ? x - W : x + W, uiTime);
    if (screen == SCR_MENU && !x) {
      label(c, 6, 117, g->tag, in[X_WHITE], in[X_INK], selGame);
      label(c, W - 24, 117, "A", in[X_SPOT], in[X_INK], 3);
      if (!g->app && curTable.count) { snprintf(b, sizeof b, "%s %ld", curTable.row[0].init, (long)curTable.row[0].pts); int w = typeW(TYPE, b) + 10; label(c, W - w - 5, 100, b, in[X_INK], in[X_PAPER], 8); }
    }
    if (screen == SCR_SETTINGS) {
      tape(c, 24, 34, 192, 68, in[X_WHITE], 4); static const char *N[2] = { "loud", "light" }; int v[2] = { volStep, brightStep };
      for (int r = 0; r < 2; r++) { int y = 48 + r * 27; type(c, TYPE, 34, y + 10, N[r], in[X_INK]); for (int k = 0; k < 10; k++) { int h = 4 + k * 3 / 2; if (k < v[r]) c.fillRect(82 + k * 12, y + 14 - h, 9, h, in[r == row ? X_SPOT : X_INK]); else c.fillRect(82 + k * 12, y + 12, 9, 2, in[X_K4]); } }
    }
  } else if (screen == SCR_PLAY || screen == SCR_PAUSE) {
    g->draw(c); if (abHold > 12) c.fillRect(0, 0, abHold * W / 40, 3, in[X_PAPER]);
    if (screen == SCR_PLAY && hintT > .5f && hintT < 3.4f && strcmp(g->name, "read me")) label(c, 48, 2, "hold A+B to get out", INKS_EMBER[X_SPOT], INKS_EMBER[X_INK], 6);
    if (screen == SCR_PAUSE) { static const char *O[3] = { "keep going", "start over", "out" }; for (int i = 0; i < 3; i++) { bool on = i == row; int w = typeW(HEAD, O[i]) + 18; tape(c, 20 + i * 7, 24 + i * 29, w, 25, on ? in[X_SPOT] : in[X_WHITE], i); type(c, HEAD, 29 + i * 7, 44 + i * 29, O[i], in[X_INK]); } }
  } else if (screen == SCR_OVER) {
    print(c, A_SHEET, 0, 0, in); snprintf(b, sizeof b, "%d", lastScore); type(c, BIG, 14, 47, b, in[X_SPOT]); type(c, BIG, 12, 45, b, in[X_INK]); type(c, TYPE, 14, 62, g->name, in[X_K3]);
    if (qualifies) {
      type(c, TYPE, 14, 82, "sign it", in[X_INK]);
      for (int i = 0; i < 3; i++) { bool on = i == initSlot; char s[2] = { initials[i], 0 }; int x = 84 + i * 48; tape(c, x, on ? 72 : 76, 42, on ? 52 : 46, on ? in[X_SPOT] : in[X_WHITE], i + step9(uiTime) / 3 % 3 * on); type(c, BIG, x + 21 - typeW(BIG, s) / 2, 114, s, in[X_INK]); }
    } else { bool uncle = curTable.count && !strcmp(curTable.row[0].init, "WV3"); snprintf(b, sizeof b, uncle ? "%s still has it: %ld" : "best: %s %ld", curTable.row[0].init, (long)curTable.row[0].pts); type(c, TYPE, 14, 84, b, in[X_INK]); label(c, 14, 104, "A  again?", in[X_INK], in[X_PAPER], 1); label(c, 100, 104, "B  out", in[X_WHITE], in[X_INK], 2); }
  } else if (screen == SCR_SCORES) {
    print(c, A_SHEET, 0, 0, in); type(c, HEAD, 12, 24, g->name, in[X_INK]);
    for (int i = 0; i < curTable.count; i++) { int y = 47 + i * 18; bool on = i == newRank; if (on) tape(c, 8, y - 13, 210, 18, in[X_SPOT], i); type(c, HEAD, 14, y + 1, curTable.row[i].init, in[X_INK]); snprintf(b, sizeof b, "%ld", (long)curTable.row[i].pts); type(c, HEAD, 210 - typeW(HEAD, b), y + 1, b, in[X_INK]); }
  }
}
static int showN = 0;                                // bench aid: a big number on the screen during sound tests
static void consoleDraw(GFXcanvas16 &c) {
  drawScreen(c); if (showN) { c.fillScreen(INKS_EMBER[X_PAPER]); char b[8]; snprintf(b, sizeof b, "%d", showN); type(c, BIG, 108, 82, b, INKS_EMBER[X_INK]); }
  if (pending) { if (old) memcpy(old, c.getBuffer(), W * H * 2); void (*f)() = pending; pending = nullptr; f(); wipe = 0; return; }
  if (wipe < 1.15f && old) { float x = wipe * (W + 40) - 14; int a = x < 0 ? 0 : x > W ? W : (int)x; for (int y = 0; y < H; y++) if (a < W) memcpy(c.getBuffer() + y * W + a, old + y * W + a, (W - a) * 2); lamp(c, x); }
}

#ifndef SIM_BUILD

static char serBuf[96];
static size_t serLen = 0;
static bool shotReq = false;
static uint32_t fpsFrames = 0, fpsVal = 0, fpsLastMs = 0, worstDrawUs = 0;

static Key parseKeyName(const char *s) {
  if (!s) return K_COUNT;
  if (!strcasecmp(s, "LEFT")  || !strcasecmp(s, "L")) return K_LEFT;
  if (!strcasecmp(s, "RIGHT") || !strcasecmp(s, "R")) return K_RIGHT;
  if (!strcasecmp(s, "UP")    || !strcasecmp(s, "U")) return K_UP;
  if (!strcasecmp(s, "DOWN")  || !strcasecmp(s, "D")) return K_DOWN;
  if (!strcasecmp(s, "A")) return K_A;
  if (!strcasecmp(s, "B")) return K_B;
  return K_COUNT;
}

static void handleSerialLine(char *line) {
  while (*line == ' ' || *line == '\t') line++;
  if (!*line) return;
  if (!strcmp(line, "shot")) {
    shotReq = true;
  } else if (!strcmp(line, "stat")) {
    Serial.printf("STAT rendermax_us=%d sound=%d vol=%d fps=%lu worst_draw_ms=%.2f heap=%lu psram=%d screen=%d motor=%s buzzes=%lu underruns=%lu circuit=L:%s,R:%s drive=%d synth=%.0f%% dma=%d up=%lus reset=%d idle=%d usb=%d wake=%s\n",
      hwRenderMax(), hwSoundOn(), volStep, (unsigned long)fpsVal, (double)worstDrawUs / 1000.0, (unsigned long)ESP.getFreeHeap(), hwPsram(), (int)screen, hwMotorBad() ? "none" : "on", (unsigned long)syn::buzzCount,
      (unsigned long)hwAudioUnderruns(), hwCircuitL(), hwCircuitR(), hwPdmDrive(), hwAudioLoad(), hwDmaOk(), millis() / 1000, (int)esp_reset_reason(), (int)idleTime, hwUsbHost() ? 1 : 0, hwWakeReason());
    worstDrawUs = 0;
  } else if (!strcmp(line, "sleep")) {
    if (!prepareSleep()) { Serial.print("ERR sleep\n"); }
    else { Serial.print("OK sleep\n"); Serial.flush(); delay(20); hwSleep(); }
  } else if (!strncmp(line, "press ", 6)) {
    char kname[16] = {};
    int ms = 120;
    sscanf(line + 6, "%15s %d", kname, &ms);
    Key k = parseKeyName(kname);
    if (k < K_COUNT) { hwInjectKey(k, (uint32_t)ms); Serial.printf("OK press %s %d\n", kname, ms); }
    else Serial.print("ERR key\n");
  } else if (!strncmp(line, "strum ", 6)) {               // strum <tone>: worst case for the audio task
    setTone((Tone)atoi(line + 6)); for (int i = 0; i < 6; i++) { pluck(i, OPEN_STRING[i], 1, i * 10); band(i, OPEN_STRING[i] + 5, .6f, i * 5); }
    drum(D_KICK); drum(D_HAT, 1, 30); sfx(SFX_BONUS); Serial.print("OK strum\n");
  } else if (!strncmp(line, "game ", 5)) {
    int n = atoi(line + 5);
    if (n >= 0 && n < NUM_GAMES) { startGame(n, 0); Serial.printf("OK game %d\n", n); }
    else Serial.print("ERR game\n");
  } else if (!strcmp(line, "pins")) {
    for (int i = 0; i < 4; i++) Serial.printf("pin %d: pull-up %d mV, pull-down %d mV, driven %d mV\n", "\10\16\7\43"[i], hwProbe(i)[0], hwProbe(i)[1], hwProbe(i)[2]);
  } else if (!strcmp(line, "factory")) {                    // wipe scores, chords, beats, pages, samples: the way it should be on Christmas morning
    scores_detail::prefs.clear(); sampler::wipeStorage(); Serial.print("OK factory, restarting\n"); delay(200); ESP.restart();
  } else if (!strncmp(line, "tone ", 5)) {                 // tone 0 = off
    float hz = 0, am = 1000; sscanf(line + 5, "%f %f", &hz, &am); toneAmp = am > 6000 ? 6000 : am; toneHz = hz; Serial.printf("OK tone %.0f %.0f\n", hz, (double)toneAmp);
  } else if (!strcmp(line, "cap")) {                        // record 2 s of a strum + drum
    hwCapStart(); delay(150); for (int i = 0; i < 6; i++) pluck(i, OPEN_STRING[i] + (i == 1 || i == 2 ? 2 : 0), .8f, i * 30); drum(D_KICK, .8f, 900); drum(D_SNARE, .6f, 1300);
  } else if (!strcmp(line, "capdump")) { hwCapDump();
  } else if (!strncmp(line, "test", 4)) {                   // test [amp]: 0.4 s of digital silence, 0.5 s of one note, then the amp is off again whatever happens
    int amp = line[4] ? atoi(line + 5) : 150; if (amp > 6000) amp = 6000;
    toneAmp = 0; toneHz = 660; hwSound(true); delay(400); for (int k = 1; k <= 20; k++) { toneAmp = amp * k / 20.0f; delay(4); } delay(420); for (int k = 20; k >= 0; k--) { toneAmp = amp * k / 20.0f; delay(4); }
    delay(30); hwSound(false); delay(20); toneHz = 0; Serial.printf("OK test %d, sound=%d\n", amp, hwSoundOn());
  } else if (!strncmp(line, "show ", 5)) { showN = atoi(line + 5); Serial.printf("OK show %d\n", showN);
  } else if (!strcmp(line, "mic")) {                        // what the microphone hears right now
    static int16_t m[1204]; bool ok = micLatest(m, 1204); int lo = 0, hi = 0; for (int i = 0; ok && i < 1204; i++) { if (m[i] < lo) lo = m[i]; if (m[i] > hi) hi = m[i]; } pitch::Found f = pitch::find(m); Serial.printf("MIC alive=%d low=%d high=%d level=%.4f hz=%.1f clear=%.2f\n", hwMicAlive(), lo, hi, f.level, f.hz, f.clear);
  } else if (!strncmp(line, "sound ", 6)) {                // sound 1 / sound 0: start or stop the amp's clocks
    hwSound(atoi(line + 6) != 0); delay(20); Serial.printf("OK sound %d\n", hwSoundOn());
  } else if (!strncmp(line, "vol ", 4)) {
    volStep = atoi(line + 4); volStep = volStep < 0 ? 0 : volStep > 10 ? 10 : volStep; synthSetMasterVol(volStep); Serial.printf("OK vol %d\n", volStep);
  } else if (!strcmp(line, "leds")) {                       // front on, then back red, green, blue, white
    frontLight(1); delay(900); frontLight(0); static const uint16_t C[4] = { 0xF800, 0x07E0, 0x001F, 0xFFFF }; for (uint16_t k : C) { hwLights(1, k, 1); delay(700); } hwLights(1, 0, 0); Serial.print("OK leds: front, red, green, blue, white\n");
  } else if (!strcmp(line, "menu")) {
    enterMenu(); Serial.print("OK menu\n");
  } else if (!strcmp(line, "boot")) {
    enterBoot(); Serial.print("OK boot\n");
  } else if (!strncmp(line, "bot ", 4)) {
    botOverride = (atoi(line + 4) != 0);
    Serial.printf("OK bot %d\n", botOverride ? 1 : 0);
  }
}

static void pollSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      if (serLen > 0) { serBuf[serLen] = '\0'; handleSerialLine(serBuf); serLen = 0; }
    } else if (serLen + 1 < sizeof(serBuf)) {
      serBuf[serLen++] = c;
    }
  }
}

void setup() {
  hwWakeRelease();
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  hwInit();
  bool woke = hwWokeFromSleep();
  consoleInit(woke);
  if (woke) hwClearInput();
  fpsLastMs = millis();
}

void loop() {
  static uint32_t lastUs = micros();
  static uint32_t accUs = 0;
  static constexpr uint32_t TICK_US = 20000; // fixed 50 Hz

  pollSerial();

  uint32_t nowUs = micros();
  accUs += (nowUs - lastUs);
  lastUs = nowUs;

  int ticks = 0;
  while (accUs >= TICK_US && ticks < 3) {
    Input in = hwReadInput();
    consoleTick(in);
    accUs -= TICK_US;
    ticks++;
  }
  if (accUs >= TICK_US * 3) accUs = 0; // cap backlog after stalls (e.g. shot)

  GFXcanvas16 &cv = hwDrawCanvas();
  uint32_t d0 = micros();
  consoleDraw(cv);
  uint32_t dt = micros() - d0;
  if (dt > worstDrawUs) worstDrawUs = dt;

  if (shotReq) {
    shotReq = false;
    hwDumpShot(cv);
  }
  hwSwapAndPush();

  fpsFrames++;
  uint32_t nowMs = millis();
  if (nowMs - fpsLastMs >= 1000) {
    fpsVal = fpsFrames;
    fpsFrames = 0;
    fpsLastMs = nowMs;
  }
}

#endif // !SIM_BUILD
