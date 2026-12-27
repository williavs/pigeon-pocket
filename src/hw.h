// Hardware abstraction: ST7789 double-buffered SPI display (Core 0), debounced buttons + stuck
// detection, 48 kHz PDM headphone or I2S MAX98357A speaker audio (Core 0). Leftover motor code stays switched off: pin 7 belongs to the amp.
#pragma once
#include "game.h"
#include "synth.h"

enum { OUT_PDM, OUT_AMP };
static const int AUDIO_OUT = OUT_AMP;       // speaker on the MAX98357A. OUT_PDM = the old headphone circuit
struct SleepState { float idleS; bool usb, held, bot, metronome, beats, recording, looping, writing; };

#ifdef SIM_BUILD

static inline void hwSetBacklight(int /*bright1to10*/, bool /*dimmed*/) {}
static inline void *hwBigAlloc(size_t n) { return calloc(1, n); }
static float simBack = 0; static uint16_t simBackCol = 0; static bool simDim = false; static inline void hwLights(float s, uint16_t c, float v, bool dim = false) { simBack = dim ? 0 : v * s; simBackCol = c; simDim = dim; }
static float simMicHz = 0; static uint32_t simMicT = 0;                   // the simulator's ears: a decaying string at simMicHz
static int16_t (*simMicGen)(uint32_t idx24k) = nullptr;                   // optional custom 24 kHz fake mic source for tests
static int16_t *simRecDst = nullptr;
static uint32_t simRecCap = 0, simRecPos = 0, simRecPhase = 0;
static bool simRecArmed = false;
static float simRecLev = 0.0f;
void micOn(bool) {} bool micSeen() { return true; }
bool micLatest(int16_t *o, int n) { simMicT += 960; for (int i = 0; i < n; i++) { float t = (simMicT + i) / 12000.0f; o[i] = simMicHz > 0 ? (int16_t)(2500 * (sinf(6.28318f * simMicHz * t) * .6f + sinf(12.56637f * simMicHz * t) * .5f + sinf(18.8496f * simMicHz * t) * .3f)) : 0; } return true; }
void micRecStart(int16_t *dst, uint32_t maxSamples) { simRecDst = dst; simRecCap = maxSamples; simRecPos = 0; simRecPhase = 0; simRecLev = 0.0f; simRecArmed = (dst != nullptr && maxSamples > 0); }
uint32_t micRecStop() { simRecArmed = false; return simRecPos; }
uint32_t micRecCount() { return simRecPos; }
float micRecLevel() { return simRecLev; }
static inline void simMicStep(int frames48k) {
  if (!simRecArmed || !simRecDst) return;
  int n24 = frames48k / 2;
  int32_t pk = 0;
  for (int i = 0; i < n24 && simRecPos < simRecCap; i++) {
    int16_t s = 0;
    if (simMicGen) {
      s = simMicGen(simRecPhase);
    } else if (simMicHz > 0.0f) {
      float t = (float)simRecPhase / 24000.0f;
      float w = 6.2831853f * simMicHz * t;
      s = (int16_t)lroundf(4500.0f * (sinf(w) * 0.6f + sinf(w * 2.0f) * 0.3f + sinf(w * 3.0f) * 0.1f));
    }
    simRecDst[simRecPos++] = s;
    simRecPhase++;
    int32_t a = s < 0 ? -(int32_t)s : (int32_t)s;
    if (a > pk) pk = a;
  }
  float lv = (float)pk / 16000.0f;
  simRecLev = lv > 1.0f ? 1.0f : lv;
  if (simRecPos >= simRecCap) simRecArmed = false;
}
static bool simUsbHost = false;
static int simSleepCount = 0;
static inline bool hwUsbHost() { return simUsbHost; }
static inline const char *hwWakeReason() { return "none"; }
static inline bool hwWokeFromSleep() { return false; }
static inline void hwWakeRelease() {}
static inline void hwClearInput() {}
static inline void hwSleep() { simSleepCount++; }

#else // ESP32-S3 hardware

#include <Arduino.h>
#include <initializer_list>
#include "driver/spi_master.h"
#include "esp_memory_utils.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/i2s_pdm.h"
#include "driver/i2s_std.h"
#include "driver/usb_serial_jtag.h"
#include "esp_sleep.h"
#include "esp_err.h"

namespace hw_detail {

// Display pins (ST7789 240x135 landscape, no reset pin)
static constexpr int T_BL = 13, T_DC = 12, T_CS = 11, T_DA = 10, T_CL = 9;
static constexpr int LED_FRONT = 3, LED_BACK = 48;   // front: plain LED through 330R (GPIO3 has a weak 2.5 V divider: harmless here). back: the WS2812 on the chip board
static constexpr int MOTOR_PIN = 7;          // through S8050 + 1k; only driven when AUDIO_OUT == OUT_AMP
static constexpr int MOTOR_FULL = 178;       // of 255: a 3 V motor on the 5 V rail gets about 3.3 V on average
static constexpr gpio_num_t PDM_L = GPIO_NUM_6, PDM_R = GPIO_NUM_7;
static constexpr gpio_num_t AMP_BCLK = GPIO_NUM_35, AMP_LRC = GPIO_NUM_7, AMP_DIN = GPIO_NUM_14, MIC_SD = GPIO_NUM_6;   // as wired (14 and 35 = back pads). Never GPIO3 for this: something on the board hangs on it
static constexpr int OUT_RATE = SYNTH_RATE;       // 48 kHz: as I remember the MAX98357A datasheet, 24 kHz is not on its list of rates
static constexpr size_t AUDIO_CHUNK = CHUNK; // 2 ms at 48 kHz
static constexpr int16_t PDM_PEAK_LIMIT = 9000;
static constexpr uint32_t BOOT_FADE_FRAMES = 9600; // 200 ms fade-in at boot

// Buttons matching Key enum: LEFT, RIGHT, UP, DOWN, A, B
static const uint8_t BTN_PIN[K_COUNT] = { 44, 8, 1, 2, 5, 4 };
// Wake pins: UP 1, DOWN 2, B 4, A 5, RIGHT 8. LEFT is GPIO 44 (not an RTC GPIO on ESP32-S3) and cannot wake from deep sleep.
static constexpr uint64_t WAKE_MASK = (1ULL << 1) | (1ULL << 2) | (1ULL << 4) | (1ULL << 5) | (1ULL << 8);
static constexpr gpio_num_t WAKE_PINS[5] = { GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_4, GPIO_NUM_5, GPIO_NUM_8 };
// The audio task reads the buttons every 2 ms, so a press can pluck a string before the game even knows about it.
struct BtnState { bool down, stuck; uint8_t low, high; };
static BtnState btn[K_COUNT];
static volatile uint32_t downBits = 0, latchBits = 0;
static portMUX_TYPE btnMux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t injUntil[K_COUNT] = {};
static void latch(int k) { portENTER_CRITICAL(&btnMux); latchBits = latchBits | (1u << k); portEXIT_CRITICAL(&btnMux); }
static void scanButtons() {
  uint32_t d = 0;
  for (int i = 0; i < K_COUNT; i++) {
    BtnState &b = btn[i];
    if (digitalRead(BTN_PIN[i]) == LOW) { b.high = 0; if (b.low < 2) b.low++; } else { b.low = 0; if (b.high < 8) b.high++; }
    if (!b.down && b.low == 2) { b.down = true; if (!b.stuck) { liveHit(i); latch(i); } }   // two readings in a row: 2-4 ms after the finger
    if (b.down && b.high == 8) { b.down = false; b.stuck = false; }                          // 16 ms of silence = let go, contacts have settled
    if (b.down && !b.stuck) d |= 1u << i;
  }
  downBits = d;
}

// Double-buffered GFXcanvas16. The frame goes out by DMA: pushing it with the CPU (SPIClass) plus the synth used up core 0
// and the task watchdog rebooted the board every 15-30 s.
static GFXcanvas16 fb[2] = { GFXcanvas16(W, H), GFXcanvas16(W, H) };
static spi_device_handle_t tspi = nullptr;
static SemaphoreHandle_t dispKick = nullptr, dispDone = nullptr;
static volatile int pushIdx = 0;
static int drawIdx = 0;
static bool blReady = false;
static int curBright = 8;
static bool curDimmed = false;

// Audio state
static i2s_chan_handle_t txHandle = nullptr, rxHandle = nullptr;
static int16_t micRing[4096]; static volatile uint32_t micN = 0; static volatile bool micWant = false, micAlive = false;   // 12 kHz
static portMUX_TYPE recMux = portMUX_INITIALIZER_UNLOCKED;
static int16_t *recDst = nullptr;
static volatile uint32_t recCap = 0, recPos = 0;
static volatile bool recArmed = false;
static volatile int32_t recPeak = 0;
static int32_t recDc = 0;
static gpio_drive_cap_t pdmDrive = GPIO_DRIVE_CAP_0;
static char circuitVerdict[2][20] = { "N/A", "N/A" };
static bool circuitOk = false;
static volatile uint32_t audioUnderruns = 0;
static int16_t *cap = nullptr; static volatile int capN = 0, capLeft = 0; static const int CAPMAX = 96000;   // recorder: what the synth made (L before the speaker stage, and the final sample), 2 s
static volatile int renderMax = 0;
static volatile bool soundWant = true; static bool soundOn = false;   // sound 0: no clocks, and the MAX98357A switches itself off
static volatile bool audioHalt = false, audioHalted = false;
static volatile int audioUs = 0;   // synth time per 5 ms chunk, x16

static bool motorBad = true;  // no motor in this build: pin 7 stays untouched.        // see audioBegin(): never drive pin 7 while this is set
static volatile float ledScale = .8f; static volatile bool ledDim = false;     // follows the "light" setting; dim keeps front ~2/255 and back off
static bool motorSeen = false;       // a transistor base on pin 7 was found at power-on

// Backlight brightness curve (1..10) -> 8-bit LEDC duty; dim mode = 10% (26/255)
static const uint8_t BL_DUTY[11] = { 0, 26, 40, 58, 80, 106, 134, 165, 198, 228, 255 };

static void applyBacklight() {
  if (!blReady) return;
  uint8_t duty = curDimmed ? 26 : BL_DUTY[curBright];
  ledcWrite(T_BL, duty);
}

static void tsend(const uint8_t *d, size_t n, bool data) {   // short, blocking
  spi_transaction_t t = {}; t.length = n * 8; t.flags = SPI_TRANS_USE_TXDATA;
  digitalWrite(T_DC, data);
  for (size_t i = 0; i < n; i += 4) { size_t k = min((size_t)4, n - i); memcpy(t.tx_data, d + i, k); t.length = k * 8; ESP_ERROR_CHECK(spi_device_polling_transmit(tspi, &t)); }
}
static void tcmd(uint8_t c, std::initializer_list<uint8_t> d = {}) {
  digitalWrite(T_CS, LOW); tsend(&c, 1, false); if (d.size()) tsend(d.begin(), d.size(), true); digitalWrite(T_CS, HIGH);
}

static void tftBegin() {
  pinMode(T_CS, OUTPUT); pinMode(T_DC, OUTPUT);
  digitalWrite(T_CS, HIGH);
  ledcAttach(T_BL, 5000, 8);
  ledcWrite(T_BL, 0);
  spi_bus_config_t bus = {}; bus.mosi_io_num = T_DA; bus.miso_io_num = -1; bus.sclk_io_num = T_CL; bus.quadwp_io_num = bus.quadhd_io_num = -1; bus.max_transfer_sz = W * H + 8;
  spi_device_interface_config_t dev = {}; dev.clock_speed_hz = 40000000; dev.mode = 0; dev.spics_io_num = -1; dev.queue_size = 2;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO)); ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &tspi));
  tcmd(0x01); delay(150);
  tcmd(0x11); delay(120);
  tcmd(0x3A, { 0x55 });
  tcmd(0x21);
  tcmd(0x13);
  tcmd(0x36, { 0xA0 }); // landscape
  int x0 = 40, y0 = 52, x1 = x0 + W - 1, y1 = y0 + H - 1;
  tcmd(0x2A, { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 });
  tcmd(0x2B, { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 });
  tcmd(0x29); delay(10);
}

static void dispTask(void *) {
  for (;;) {
    xSemaphoreTake(dispKick, portMAX_DELAY);
    uint32_t *p = (uint32_t *)fb[pushIdx].getBuffer();
    for (int i = 0; i < W * H / 2; i++) p[i] = ((p[i] & 0x00FF00FF) << 8) | ((p[i] >> 8) & 0x00FF00FF);   // panel wants big endian
    digitalWrite(T_CS, LOW); uint8_t c = 0x2C; tsend(&c, 1, false); digitalWrite(T_DC, HIGH);
    static spi_transaction_t t[2]; spi_transaction_t *done;                                                 // one DMA run is at most 32 KB
    for (int k = 0; k < 2; k++) { t[k] = {}; t[k].length = W * H * 8; t[k].tx_buffer = (uint8_t *)p + k * W * H; ESP_ERROR_CHECK(spi_device_queue_trans(tspi, &t[k], portMAX_DELAY)); }
    for (int k = 0; k < 2; k++) spi_device_get_trans_result(tspi, &done, portMAX_DELAY);                     // sleeps, does not spin
    digitalWrite(T_CS, HIGH);
    if (!blReady) { blReady = true; applyBacklight(); }
    xSemaphoreGive(dispDone);
  }
}

static bool IRAM_ATTR onI2sSendQovf(i2s_chan_handle_t, i2s_event_data_t *, void *) {
  audioUnderruns++;
  return false;
}

static void pdmPinsFree() {
  const gpio_num_t pins[2] = { PDM_L, PDM_R };
  for (gpio_num_t p : pins) { gpio_reset_pin(p); gpio_set_pull_mode(p, GPIO_FLOATING); }
}

// Quiet, brief boot check (~680 ms total): discharges 220uF caps (>4 tau through 470R+32R) then
// tests each ear with a 20 ms weak-drive pulse. Raises CAP_3 only if both ears pass OK.
static bool pdmCircuitCheck() {
  const gpio_num_t pins[2] = { PDM_L, PDM_R };
  for (gpio_num_t p : pins) { analogSetPinAttenuation(p, ADC_11db); analogReadMilliVolts(p); }
  for (gpio_num_t p : pins) {
    gpio_set_drive_capability(p, GPIO_DRIVE_CAP_0);
    gpio_set_level(p, 0);
    gpio_set_direction(p, GPIO_MODE_OUTPUT);
  }
  delay(480); // discharge both 220uF caps together

  bool good = true;
  for (int d = 0; d < 2; d++) {
    gpio_set_direction(pins[!d], GPIO_MODE_DISABLE);
    gpio_set_level(pins[d], 1);
    delayMicroseconds(150);
    int v0 = analogReadMilliVolts(pins[d]);
    int other = analogReadMilliVolts(pins[!d]);
    delay(20);
    int v1 = analogReadMilliVolts(pins[d]);
    gpio_set_level(pins[d], 0);
    gpio_set_direction(pins[!d], GPIO_MODE_OUTPUT);
    gpio_set_level(pins[!d], 0);
    const char *what = v0 > 3050 ? "UNPLUGGED" : v0 < 60 ? "SHORTED" : other > 80 ? "WRONG_LUG" :
                       v0 < 900 ? "NO_RES" : (v1 - v0 < 50) ? "NO_CAP" : "OK";
    snprintf(circuitVerdict[d], sizeof(circuitVerdict[d]), "%s", what);
    good &= (strcmp(what, "OK") == 0);
    if (d == 0) delay(100);
  }
  if (!strcmp(circuitVerdict[0], "UNPLUGGED") || !strcmp(circuitVerdict[1], "UNPLUGGED")) {   // no headphones: nothing to protect
    for (auto &v : circuitVerdict) strlcpy(v, "UNPLUGGED", sizeof v);
    good = true;
  }
  delay(60);
  pdmPinsFree();
  return good;
}

static void IRAM_ATTR micTake(const int32_t *w) {   // left slot (L/R to GND), 48 -> 12 kHz ring + optional 24 kHz averaged-pair capture into PSRAM
  static int32_t a1 = 0, a2 = 0, a3 = 0, dc = 0; static int k = 0; static int64_t sum = 0; int32_t any = 0;
  for (size_t i = 0; i < AUDIO_CHUNK; i++) { int32_t v = w[i * 2] >> 12; any |= w[i * 2]; sum += (v + a1 + a2 + a3) >> 2; a3 = a2; a2 = a1; a1 = v; if (++k == 4) { k = 0; int32_t y = (int32_t)(sum >> 2); sum = 0; dc += (y - dc) >> 9; y -= dc; y = y > 32767 ? 32767 : y < -32768 ? -32768 : y; micRing[micN & 4095] = (int16_t)y; micN = micN + 1; } }
  if (recArmed) {
    int16_t tmp[AUDIO_CHUNK / 2];
    int32_t pk = 0;
    for (size_t i = 0; i < AUDIO_CHUNK / 2; i++) {
      int32_t v0 = w[i * 4] >> 12;
      int32_t v1 = w[i * 4 + 2] >> 12;
      int32_t avg = (v0 + v1) >> 1;
      if (avg > 32767) avg = 32767; else if (avg < -32768) avg = -32768;
      tmp[i] = (int16_t)avg;
      recDc += (avg - recDc) >> 9;
      int32_t a = avg - recDc; if (a < 0) a = -a;
      if (a > pk) pk = a;
    }
    portENTER_CRITICAL(&recMux);
    if (recArmed && recDst && recPos < recCap) {
      uint32_t rem = recCap - recPos;
      uint32_t n = rem < (AUDIO_CHUNK / 2) ? rem : (AUDIO_CHUNK / 2);
      memcpy(recDst + recPos, tmp, n * sizeof(int16_t));
      recPos = recPos + n;
      if (recPos >= recCap) recArmed = false;
    }
    portEXIT_CRITICAL(&recMux);
    recPeak = pk;
  }
  if (any && any != -1) micAlive = true;
}
static void audioTask(void *) {
  static int16_t buf[AUDIO_CHUNK * 2];
  uint32_t fadePos = 0;
  for (;;) {
    if (audioHalt) {
      if (AUDIO_OUT == OUT_AMP && soundOn) { i2s_channel_disable(rxHandle); i2s_channel_disable(txHandle); soundOn = false; }
      else if (AUDIO_OUT == OUT_PDM && txHandle) { i2s_channel_disable(txHandle); }
      audioHalted = true;
      vTaskDelay(portMAX_DELAY);
    }
    scanButtons();
    uint32_t t0 = micros(); synthRender(buf, (int)AUDIO_CHUNK); { int us = (int)(micros() - t0); if (us > renderMax) renderMax = us; } audioUs += ((int)(micros() - t0) * 16 - audioUs) / 16;   // running mean x16
    if (AUDIO_OUT == OUT_PDM) {
      for (size_t i = 0; i < AUDIO_CHUNK; i++) {
        float g = (fadePos < BOOT_FADE_FRAMES) ? ((float)fadePos++ / (float)BOOT_FADE_FRAMES) : 1.0f;
        for (int ch = 0; ch < 2; ch++) {
          int32_t s = (int32_t)lroundf((float)buf[i * 2 + ch] * g);
          if (s > PDM_PEAK_LIMIT) s = PDM_PEAK_LIMIT;
          else if (s < -PDM_PEAK_LIMIT) s = -PDM_PEAK_LIMIT;
          buf[i * 2 + ch] = (int16_t)s;
        }
      }
    } else {
      static int16_t pre[AUDIO_CHUNK]; if (capLeft > 0) for (size_t i = 0; i < AUDIO_CHUNK; i++) pre[i] = buf[i * 2];
      speakerStage(buf, (int)AUDIO_CHUNK);
      if (capLeft > 0) { for (size_t i = 0; i < AUDIO_CHUNK && capLeft > 0; i++) { cap[capN * 2] = pre[i]; cap[capN * 2 + 1] = buf[i * 2]; capN = capN + 1; capLeft = capLeft - 1; } }
      { static int was = -1; float f = syn::frontLev * ledScale; int d = (int)(f * f * 34 + .5f); if (d < 1) d = 1; int duty = ledDim ? (d < 2 ? d : 2) : d; if (duty != was) { was = duty; ledcWrite(LED_FRONT, duty); } }   // squared: the eye is not linear; steady power light never 0
    }
    if (AUDIO_OUT == OUT_AMP) {
      if (soundWant != soundOn) { if (soundWant) { i2s_channel_enable(txHandle); i2s_channel_enable(rxHandle); } else { i2s_channel_disable(rxHandle); i2s_channel_disable(txHandle); } soundOn = soundWant; }
      if (!soundOn) { static TickType_t wake = xTaskGetTickCount(); vTaskDelayUntil(&wake, pdMS_TO_TICKS(2)); continue; }   // keep the game clock and the buttons going
    }
    size_t written = 0; esp_err_t err; size_t bytes;
    if (AUDIO_OUT == OUT_AMP) {
      static int32_t wide[AUDIO_CHUNK * 2]; for (size_t i = 0; i < AUDIO_CHUNK * 2; i++) wide[i] = (int32_t)buf[i] << 16; bytes = sizeof(wide); err = i2s_channel_write(txHandle, wide, bytes, &written, 100);
      size_t got = 0; if (i2s_channel_read(rxHandle, wide, sizeof(wide), &got, 0) == ESP_OK && got == sizeof(wide)) micTake(wide);
    } else { bytes = sizeof(buf); err = i2s_channel_write(txHandle, buf, bytes, &written, 100); }
    if (err != ESP_OK || written != bytes) audioUnderruns++;
  }
}

static int probe[4][3];                // pins 8 (control: a button, open), 14, 7, 35: millivolts with pull-up, with pull-down, and driven high weakly for 200 us
static void probePins() {
  static const int P[3] = { 8, 14, 7 };
  for (int i = 0; i < 3; i++) {
    gpio_num_t p = (gpio_num_t)P[i]; analogSetPinAttenuation(P[i], ADC_11db); analogReadMilliVolts(P[i]);
    gpio_set_direction(p, GPIO_MODE_DISABLE); gpio_set_pull_mode(p, GPIO_PULLUP_ONLY); delay(20); probe[i][0] = analogReadMilliVolts(P[i]); gpio_set_pull_mode(p, GPIO_PULLDOWN_ONLY); delay(20); probe[i][1] = analogReadMilliVolts(P[i]);
    gpio_set_pull_mode(p, GPIO_FLOATING); gpio_set_drive_capability(p, GPIO_DRIVE_CAP_0); gpio_set_level(p, 1); gpio_set_direction(p, GPIO_MODE_OUTPUT); delayMicroseconds(200); probe[i][2] = analogReadMilliVolts(P[i]); gpio_set_level(p, 0); delay(1); gpio_reset_pin(p);
  }
  gpio_num_t b = GPIO_NUM_35; gpio_reset_pin(b); gpio_set_direction(b, GPIO_MODE_INPUT); gpio_set_pull_mode(b, GPIO_PULLUP_ONLY); delay(5); probe[3][0] = gpio_get_level(b) * 3300; gpio_set_pull_mode(b, GPIO_PULLDOWN_ONLY); delay(5); probe[3][1] = gpio_get_level(b) * 3300;   // no analog on 35: only high or low
  gpio_set_pull_mode(b, GPIO_FLOATING); gpio_set_drive_capability(b, GPIO_DRIVE_CAP_0); gpio_set_direction(b, GPIO_MODE_INPUT_OUTPUT); gpio_set_level(b, 1); delayMicroseconds(50); probe[3][2] = gpio_get_level(b) * 3300; gpio_set_level(b, 0); gpio_reset_pin(b);
  pinMode(8, INPUT_PULLUP);
}
static void audioBegin() {
  synthInit();
  if (AUDIO_OUT == OUT_AMP) probePins();
  if (AUDIO_OUT == OUT_PDM) {
    strings::RATE = 48076.9f;                     // what the clock divider really gives
    circuitOk = pdmCircuitCheck();
    pdmDrive = circuitOk ? GPIO_DRIVE_CAP_3 : GPIO_DRIVE_CAP_0;
  } else {
    snprintf(circuitVerdict[0], sizeof(circuitVerdict[0]), "AMP"); snprintf(circuitVerdict[1], sizeof(circuitVerdict[1]), "-");
    circuitOk = true;
  }

  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chanCfg.auto_clear = true; chanCfg.dma_desc_num = 7; chanCfg.dma_frame_num = AUDIO_CHUNK;
  ESP_ERROR_CHECK(i2s_new_channel(&chanCfg, &txHandle, AUDIO_OUT == OUT_AMP ? &rxHandle : nullptr));   // amp and mic share both clocks

  if (AUDIO_OUT == OUT_PDM) {
    i2s_pdm_tx_config_t txCfg = {
      .clk_cfg = I2S_PDM_TX_CLK_DAC_DEFAULT_CONFIG(SYNTH_RATE),
      .slot_cfg = I2S_PDM_TX_SLOT_DAC_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
      .gpio_cfg = { .clk = I2S_GPIO_UNUSED, .dout = PDM_L, .dout2 = PDM_R, .invert_flags = { .clk_inv = 0 } },
    };
    txCfg.slot_cfg.line_mode = I2S_PDM_TX_TWO_LINE_DAC;
    ESP_ERROR_CHECK(i2s_channel_init_pdm_tx_mode(txHandle, &txCfg));
    gpio_set_drive_capability(PDM_L, pdmDrive);
    gpio_set_drive_capability(PDM_R, pdmDrive);
  } else {
    i2s_std_config_t stdCfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(OUT_RATE),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),   // the mic only speaks 32-bit slots; the amp takes them too
      .gpio_cfg = {
        .mclk = I2S_GPIO_UNUSED, .bclk = AMP_BCLK, .ws = AMP_LRC, .dout = AMP_DIN, .din = MIC_SD,
        .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false }
      },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(txHandle, &stdCfg)); ESP_ERROR_CHECK(i2s_channel_init_std_mode(rxHandle, &stdCfg));
    ledcAttach(LED_FRONT, 5000, 8); ledcWrite(LED_FRONT, 0); rgbLedWrite(LED_BACK, 0, 0, 0);
  }

  i2s_event_callbacks_t cbs = {};
  cbs.on_send_q_ovf = onI2sSendQovf;
  i2s_channel_register_event_callback(txHandle, &cbs, nullptr);

  // Preload silence before enable so PDM bias settles without pops
  static const int16_t zeros[AUDIO_CHUNK * 2] = {};
  size_t loaded = 0;
  i2s_channel_preload_data(txHandle, zeros, sizeof(zeros), &loaded);
  if (AUDIO_OUT == OUT_PDM) ESP_ERROR_CHECK(i2s_channel_enable(txHandle));
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 4, nullptr, 0);
}

static void buttonsBegin() {
  for (int i = 0; i < K_COUNT; i++) pinMode(BTN_PIN[i], INPUT_PULLUP);
  delay(5);
  for (int i = 0; i < K_COUNT; i++) { bool low = digitalRead(BTN_PIN[i]) == LOW; btn[i] = { low, low, 0, 0 }; }   // held at power-on = ignore until let go
}

} // namespace hw_detail

static inline void *hwBigAlloc(size_t n) { return ps_calloc(1, n); }   // PSRAM; null if there is none
static inline void hwInit() {
  hw_detail::buttonsBegin();
  hw_detail::audioBegin();
  hw_detail::tftBegin();
  hw_detail::dispKick = xSemaphoreCreateBinary();
  hw_detail::dispDone = xSemaphoreCreateBinary();
  xSemaphoreGive(hw_detail::dispDone);
  xTaskCreatePinnedToCore(hw_detail::dispTask, "disp", 4096, nullptr, 2, nullptr, 0);
}

static inline void hwSetBacklight(int bright1to10, bool dimmed) {
  if (bright1to10 < 1) bright1to10 = 1;
  if (bright1to10 > 10) bright1to10 = 10;
  hw_detail::curBright = bright1to10;
  hw_detail::curDimmed = dimmed;
  hw_detail::applyBacklight();
}

static inline void hwInjectKey(Key k, uint32_t ms) {
  if (k < 0 || k >= K_COUNT) return;
  hw_detail::injUntil[k] = millis() + (ms < 20 ? 20 : ms > 5000 ? 5000 : ms); liveHit(k); hw_detail::latch(k);
}
static inline Input hwReadInput() {
  Input in = {}; uint32_t now = millis();
  portENTER_CRITICAL(&hw_detail::btnMux); uint32_t got = hw_detail::latchBits; hw_detail::latchBits = 0; portEXIT_CRITICAL(&hw_detail::btnMux);
  for (int i = 0; i < K_COUNT; i++) {
    bool virt = hw_detail::injUntil[i] && (int32_t)(hw_detail::injUntil[i] - now) > 0; if (!virt) hw_detail::injUntil[i] = 0;
    in.held[i] = (hw_detail::downBits >> i & 1) || virt; in.hit[i] = got >> i & 1; if (in.hit[i]) in.held[i] = true;
  }
  return in;
}

static inline GFXcanvas16 &hwDrawCanvas() {
  return hw_detail::fb[hw_detail::drawIdx];
}

static inline void hwSwapAndPush() {
  xSemaphoreTake(hw_detail::dispDone, portMAX_DELAY);
  hw_detail::pushIdx = hw_detail::drawIdx;
  hw_detail::drawIdx ^= 1;
  xSemaphoreGive(hw_detail::dispKick);
}

static inline void hwDumpShot(GFXcanvas16 &c) {
  Serial.setTxTimeoutMs(200);
  Serial.print("SHOT 240 135\n");
  const uint16_t *px = c.getBuffer();
  static const char HEXC[17] = "0123456789ABCDEF";
  char row[W * 4 + 2];
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      uint16_t v = px[y * W + x];
      row[x * 4 + 0] = HEXC[(v >> 12) & 0xF];
      row[x * 4 + 1] = HEXC[(v >> 8) & 0xF];
      row[x * 4 + 2] = HEXC[(v >> 4) & 0xF];
      row[x * 4 + 3] = HEXC[v & 0xF];
    }
    row[W * 4] = '\n';
    Serial.write((const uint8_t *)row, W * 4 + 1);
  }
  Serial.print("END\n");
  Serial.setTxTimeoutMs(0);
}

static inline uint32_t hwAudioUnderruns() { return hw_detail::audioUnderruns; }
static inline const char *hwCircuitL() { return hw_detail::circuitVerdict[0]; }
static inline const char *hwCircuitR() { return hw_detail::circuitVerdict[1]; }
static inline float hwAudioLoad() { return hw_detail::audioUs / 16.0f / 20.0f; }   // percent of one core
static inline int hwPsram() { return ESP.getPsramSize() / 1024; }
static inline bool hwDmaOk() { return esp_ptr_dma_capable(hw_detail::fb[0].getBuffer()) && esp_ptr_dma_capable(hw_detail::fb[1].getBuffer()); }
static inline int hwPdmDrive() { return (int)hw_detail::pdmDrive; }

static inline const int *hwProbe(int i) { return hw_detail::probe[i]; }
static inline void hwLights(float scale, uint16_t col, float v, bool dim = false) {   // called from the main loop; the back LED only gets a message when something changed
  hw_detail::ledScale = scale; hw_detail::ledDim = dim; static uint32_t was = 1; static uint32_t at = 0; if (millis() - at < 30) return; at = millis(); v = dim ? 0 : v * scale; v = v < 0 ? 0 : v > 1 ? 1 : v;
  float k = v * v * 20; int r = (int)((col >> 11) / 31.0f * k + .5f), g = (int)((col >> 5 & 63) / 63.0f * k * .8f + .5f), b = (int)((col & 31) / 31.0f * k + .5f);   // at most 20 of 255: a glow, not a lamp, and it saves the battery
  uint32_t now = r << 16 | g << 8 | b; if (now != was) { was = now; rgbLedWrite(hw_detail::LED_BACK, r, g, b); }
}
static inline void hwSound(bool on) { hw_detail::soundWant = on; }
static inline bool hwSoundOn() { return hw_detail::soundOn; }
static inline void hwCapStart() { using namespace hw_detail; if (!cap) cap = (int16_t *)ps_malloc(CAPMAX * 4); capN = 0; capLeft = CAPMAX; }
static inline void hwCapDump() {      // raw little-endian int16 pairs after a header line
  using namespace hw_detail; while (capLeft > 0) delay(10); Serial.setTxTimeoutMs(1000); Serial.printf("CAP %d\n", capN); for (int i = 0; i < capN * 4;) i += Serial.write((uint8_t *)cap + i, capN * 4 - i > 1024 ? 1024 : capN * 4 - i); Serial.print("\nENDCAP\n"); Serial.setTxTimeoutMs(0);
}
static inline int hwRenderMax() { int v = hw_detail::renderMax; hw_detail::renderMax = 0; return v; }
static inline bool hwMicAlive() { return hw_detail::micAlive; }
static inline bool hwMotorBad() { return hw_detail::motorBad; }
static inline bool hwMotorSeen() { return hw_detail::motorSeen; }
static inline bool hwUsbHost() { return usb_serial_jtag_is_connected(); }   // true only while a USB host sends SOF; a plain charger returns false
static inline bool hwWokeFromSleep() { return esp_reset_reason() == ESP_RST_DEEPSLEEP; }
static inline const char *hwWakeReason() {
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_EXT1: return "ext1";
    case ESP_SLEEP_WAKEUP_EXT0: return "ext0";
    case ESP_SLEEP_WAKEUP_TIMER: return "timer";
    case ESP_SLEEP_WAKEUP_TOUCHPAD: return "touch";
    case ESP_SLEEP_WAKEUP_ULP: return "ulp";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "none";
    default: return "other";
  }
}
static inline void hwWakeRelease() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)hw_detail::T_BL);
  gpio_hold_dis((gpio_num_t)hw_detail::LED_FRONT);
  gpio_hold_dis((gpio_num_t)hw_detail::LED_BACK);
  for (gpio_num_t p : hw_detail::WAKE_PINS) rtc_gpio_deinit(p);
}
static inline void hwClearInput() {
  portENTER_CRITICAL(&hw_detail::btnMux);
  hw_detail::latchBits = 0;
  portEXIT_CRITICAL(&hw_detail::btnMux);
}
static inline void hwSleep() {
  using namespace hw_detail;
  // 1. Fade sound to digital silence before stopping I2S clocks (no pop)
  toneHz = 0; toneAmp = 0; stopTune(); wheels(0); damp(-1);
  synthSetMasterVol(0); delay(70);
  audioMute(true); delay(25);
  // 2. Stop audioTask + I2S clocks so MAX98357A shuts itself down and LED_FRONT is not rewritten
  soundWant = false; audioHalt = true;
  for (int i = 0; i < 100 && !audioHalted; i++) delay(2);
  // 3. Wait for any in-flight display DMA transfer
  if (dispDone) xSemaphoreTake(dispDone, pdMS_TO_TICKS(200));
  // 4. Front LED off, back RGB off (blocking RMT send + >80 us WS2812 latch)
  ledcWrite(LED_FRONT, 0); ledcDetach(LED_FRONT); pinMode(LED_FRONT, OUTPUT); digitalWrite(LED_FRONT, LOW);
  rgbLedWrite(LED_BACK, 0, 0, 0); delay(2); pinMode(LED_BACK, OUTPUT); digitalWrite(LED_BACK, LOW);
  // 5. Backlight low and ST7789 off (DISPOFF 0x28 then SLPIN 0x10, wait 120 ms)
  ledcWrite(T_BL, 0); ledcDetach(T_BL); pinMode(T_BL, OUTPUT); digitalWrite(T_BL, LOW);
  tcmd(0x28); tcmd(0x10); delay(120);
  // 6. Hold pins that could otherwise float backlight or LEDs on (deep_sleep_hold needed on S3 for digital GPIO 48)
  gpio_hold_en((gpio_num_t)T_BL);
  gpio_hold_en((gpio_num_t)LED_FRONT);
  gpio_hold_en((gpio_num_t)LED_BACK);
  gpio_deep_sleep_hold_en();
  // 7. Wait until no wake button is held so it does not wake immediately (LEFT=44 is not RTC and cannot wake)
  for (int hi = 0; hi < 30; ) {
    bool low = false;
    for (gpio_num_t p : WAKE_PINS) if (digitalRead((int)p) == LOW) low = true;
    hi = low ? 0 : hi + 10;
    delay(10);
  }
  // 8. Configure ext1 wake (any low) with RTC pull-ups and RTC_PERIPH kept on
  for (gpio_num_t p : WAKE_PINS) {
    rtc_gpio_init(p); rtc_gpio_set_direction(p, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_en(p); rtc_gpio_pulldown_dis(p);
  }
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  esp_sleep_disable_ext1_wakeup_io(0);
  esp_sleep_enable_ext1_wakeup_io(WAKE_MASK, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_deep_sleep_start();
}

void micOn(bool on) { hw_detail::micWant = on; }
bool micSeen() { return hw_detail::micAlive; }
bool micLatest(int16_t *o, int n) { using namespace hw_detail; uint32_t e = micN; if (n > 4000 || e < (uint32_t)n) return false; for (int i = 0; i < n; i++) o[i] = micRing[(e - n + i) & 4095]; return true; }
void micRecStart(int16_t *dst, uint32_t maxSamples) {
  using namespace hw_detail;
  portENTER_CRITICAL(&recMux);
  recDst = dst; recCap = maxSamples; recPos = 0; recPeak = 0; recDc = 0;
  recArmed = (dst != nullptr && maxSamples > 0);
  portEXIT_CRITICAL(&recMux);
}
uint32_t micRecStop() {
  using namespace hw_detail;
  portENTER_CRITICAL(&recMux);
  recArmed = false;
  uint32_t n = recPos;
  portEXIT_CRITICAL(&recMux);
  return n;
}
uint32_t micRecCount() { return hw_detail::recPos; }
float micRecLevel() { float v = (float)hw_detail::recPeak / 16000.0f; return v > 1.0f ? 1.0f : v; }

#endif // SIM_BUILD
