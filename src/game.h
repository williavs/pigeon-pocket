// The contract between the console and its games. Same code on the ESP32 and in the PC simulator.
#pragma once
#include <stdint.h>
#include <Adafruit_GFX.h>

static const int W = 240, H = 135;          // landscape
static const float DT = 1.0f / 50;          // tick() is called exactly 50 times a second, draw() once per shown frame

enum Key { K_LEFT, K_RIGHT, K_UP, K_DOWN, K_A, K_B, K_COUNT };
struct Input { bool held[K_COUNT]; bool hit[K_COUNT]; };   // hit = went down during this tick

// Sound effects are short synth patches; a game may call sfx() as often as it likes, the newest wins its channel.
enum Sfx { SFX_MOVE, SFX_OK, SFX_BACK, SFX_THROW, SFX_DROP, SFX_SCORE, SFX_BONUS, SFX_HIT, SFX_CRASH, SFX_JUMP, SFX_BUILD, SFX_WARN, SFX_WIN, SFX_LOSE, SFX_COUNT };
void sfx(Sfx s, float pitch = 1.0f);        // pitch 1.0 = normal; raise it for combos
void rumble(int ms, float strength = 1.0f, float delayMs = 0);   // a kick: strong ones pulse the back light (there is no motor); the newest call wins unless a stronger one is still running
void wheels(float level, float pitch = 1);   // four wheels on asphalt, held until changed; 0 = off. pitch 2+ = metal on a rail
uint32_t rnd(uint32_t n);                   // 0..n-1, seeded per game start (repeatable in the simulator)
inline float rndf(float a, float b) { return a + (b - a) * (rnd(100001) / 100000.0f); }

// Music: a tune is up to 3 voices of notes. The console owns playback; the clock below is what the player HEARS, so a rhythm
// game must use it and never count ticks.
struct Note { uint8_t midi; uint8_t len; }; // midi 0 = rest; len in 1/4 beats
struct Tune { const char *title; int bpm; const Note *voice[3]; int count[3]; bool loop; bool guitar = false; };  // guitar: all voices are plucked strings
void playTune(const Tune *t, float volume = 1.0f, float speed = 1.0f);
void stopTune();
float tuneBeat();                           // position in beats (fractional), or -1 when nothing plays
bool tuneDone();

// Six strings, one per button. s = 0 (low E) .. 5 (high E). Plucking a ringing string restarts it, like a real one.
static const uint8_t OPEN_STRING[6] = { 40, 45, 50, 55, 59, 64 };       // E2 A2 D3 G3 B3 E4
static const Key STRING_KEY[6] = { K_LEFT, K_DOWN, K_UP, K_RIGHT, K_B, K_A };
void pluck(int s, float midi, float vel = 1.0f, float delayMs = 0);
void band(int s, float midi, float vel, float delayMs = 0);   // the same, on the backing guitar: never steals the player's strings
void damp(int s = -1);                      // palm on the string(s); -1 = all
float stringLevel(int s);                   // 0..1, how loud string s is ringing right now: drives the drawn wobble
enum Drum { D_KICK, D_SNARE, D_HAT, D_TICK };
void drum(Drum d, float vel = 1.0f, float delayMs = 0);
enum Tone { T_WOOD, T_WOBBLE, T_AMP, T_COUNT };   // acoustic body / chorus and room / small amp turned up
void setTone(Tone t);
uint32_t audioNow();                        // samples made so far at 48 kHz: the clock for anything that must sit in time
// Live strings: while a map is set, a press sounds inside the audio task, about 12 ms after the finger. hit[] still arrives for the drawing.
struct LiveKey { int8_t kind; float midi, vel; };   // kind 0..5 = pluck that string, 6 / 7 = strum down / up, 8..11 = hold chord 0..3, -1 = nothing
void liveKeys(const LiveKey *map6);         // copied; nullptr = off
void liveShape(int i, const uint8_t *midi6); // chord i (0..3) for the strums
int liveChord();                            // which one is held now
float bandLevel(int s);                     // like stringLevel, for the backing guitar
// Two lights. Front (one colour): steady dim power light; an app may slowly raise it with frontLight(). Back (any colour): off by default,
// pulses in the app's colour on presses, kicks and lightTap(); an app may hold a colour, every tick, for as long as it wants.
void frontLight(float v);                   // 0..1, held until changed
void backLight(uint16_t colour, float v);   // this tick only
void lightTap(float v);                     // 0..1, one soft back-light pulse (dropped inside FLASH_GAP)
float frontNow();                           // how bright the front one is right now
float pulseNow();                           // how bright the back pulse is right now
// The microphone (INMP441). 12 kHz mono, always the newest samples; plus 24 kHz capture into caller buffer (PSRAM).
void micOn(bool on);
bool micSeen();                             // has it ever sent anything but zeros
bool micLatest(int16_t *out, int n);        // the last n samples (n <= 4096); false = not enough yet
void micRecStart(int16_t *dst, uint32_t maxSamples);   // arm 24 kHz mono int16 capture (never allocates)
uint32_t micRecStop();                      // disarm capture and return samples captured
uint32_t micRecCount();                     // samples captured so far
float micRecLevel();                        // 0..1 recent peak while recording
void audioMute(bool on);                    // mute board's own sound while recording; restore after
void leave();                               // an app that owns A+B calls this to go back to the menu

struct Game {
  const char *name, *tag;                   // tag = one short line under the name in the menu
  void (*icon)(GFXcanvas16 &c, int x, int y, float t);   // old menu, unused
  void (*start)();                          // reset everything; called for every new run
  void (*tick)(const Input &in);
  void (*draw)(GFXcanvas16 &c);             // paints the whole screen; must finish in 6 ms on the ESP32
  bool (*over)();                           // true once the run has ended AND its own ending animation has finished
  int (*score)();
  Input (*bot)();                           // plays the game sensibly: used by the simulator tests and the menu's demo mode
  void (*poster)(GFXcanvas16 &c, int x, float t) = nullptr;   // full-screen 240x135 menu art shifted x px sideways (clip it yourself); see AGENTS.md
  bool app = false;                         // not a game: no score, handles A+B by itself
  int uncle = 0;                            // the score "WV3" starts with in this game's table (0 = no table: strings, ink)
};

// palette
constexpr uint16_t rgb(int r, int g, int b);
// colour helper: rgb(255,200,0) -> 565
constexpr uint16_t rgb(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static const uint16_t INK = rgb(0x0C,0x0F,0x1A), DUSK = rgb(0x1F,0x2A,0x44), PLUM = rgb(0x4A,0x2C,0x52), EMBER = rgb(0xF0,0x58,0x3A),
                      PAPER = rgb(0xF3,0xE9,0xD8), MARIGOLD = rgb(0xFF,0xB8,0x4D), MOSS = rgb(0x2F,0x6B,0x5E), BONE = rgb(0xF3,0xE9,0xD8);
