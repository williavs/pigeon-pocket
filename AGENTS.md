# pigeon pocket: notes for a coding assistant

A handheld with a 240x135 screen, six buttons, a speaker and a microphone. Its owner may never have programmed before: explain in plain words, make one small
change at a time, and put it on the device so they can see it.

## Build and load
- `pio run` checks that it compiles. `pio run -t upload` compiles and loads it over USB. There is nothing else to set up beyond `pip install platformio`.
- No port found: another cable (it must carry data), or hold BOOT on the little chip board, tap RST, let go of BOOT, upload again.
- Broken? The page at https://williavs.github.io/pigeon-pocket/ puts the original back. Nothing here can damage the hardware except the first two rules below.

## Three rules
1. Do not change the pins in `src/hw.h`. They are soldered.
2. Do not raise `LOUD` or the 28000 limit in `src/synth.h`. That is what the speaker can take.
3. Do not loosen the flash limit (`FLASH_GAP` and the lines marked SAFETY): never more than 3 flashes a second, both lights together, and no flashing the whole screen.
   It protects people with photosensitive epilepsy. `cd sim && make test` checks the lights.

## Where things are
| file | what |
|---|---|
| `src/games.h` | the menu: which apps, in which order |
| `src/app_hello.h` | the smallest possible app. Copy it to start a new one |
| `src/app_*.h`, `src/g_*.h` | one file per app or game |
| `src/game.h` | everything an app may call: sound, buttons, screen, mic |
| `src/zine.h` | drawing: `print` pictures, `type` text, `label`, `tape`, `shade`, `wire` |
| `src/synth.h`, `src/guitar.h`, `src/kits.h` | sound |
| `src/hw.h` | the real screen, buttons, amp and mic |
| `sim/` | runs the whole thing on a computer, for testing. Nothing in it goes on the device |
| `tools.py` | talks to the device over USB: `uv run tools.py stat shot:screen.png` prints its health and saves a picture of its screen |
| `docs/` | the website: instructions, and the files that put the original back |
| `art/` | the pictures are printed by python: `cd art && uv run make.py` (or `pip install numpy scipy pillow` and `python make.py`). Never edit `src/art.h` by hand. This needs the fonts named in `art/letters.py`; without them, draw with the helpers in `src/zine.h` instead |

## How an app works
An app is one header with four functions: `begin()` once, `tick(in)` 50 times a second, `draw(c)` for every frame, `poster(c, x, t)` for its flyer in the menu.
- Buttons: `in.hit[K_A]` = just pressed, `in.held[K_A]` = is down. Keys: `K_LEFT K_RIGHT K_UP K_DOWN K_A K_B`. Holding A+B must leave the app.
- Draw the whole screen every time and stay under 6 ms. Never use `delay()`, `new` or `malloc` in `tick` or `draw`.
- Sound: `drum(D_KICK)`, `sfx(SFX_BONUS)`, `pluck(string 0..5, midi note)`, `smp(sample id, loudness, semitones, audioNow())`.
- Lights: front (pin 3, plain LED) is steady dim when on and rises slightly with `frontLight(0..1)` when in tune or recording; back (pin 48, onboard RGB) gives one soft pulse in the app's colour on a press, beat or `lightTap(0..1)`, or holds a colour for one tick with `backLight(colour, 0..1)`. See rule 3.
- Some names are taken by the chip's own headers and will not compile: `bit F min max round abs sq tone B0`.
- Look: photocopied flyer. Ink, paper, one spot colour per screen. Words short, dry, lower case, no exclamation marks.
- Sleep: `SLEEP_IDLE_S` in `src/handheld.ino` sets the idle timeout (5 min on battery, 60 min if left playing); new apps that keep state must save it in `prepareSleep()`.

## Try it without the device (optional, Mac/Linux with g++ and zlib)
`cd sim && make && ./sim shot 0 5 out.png` draws app 0 after 5 seconds to a picture. `./sim play "1:A:900 3:RIGHT 4:SHOT" out` presses buttons.

## Pins (soldered)
| part | pins |
|---|---|
| screen | CL 9, DA 10, CS 11, DC 12, BL 13 |
| buttons | LEFT 44 (RX), RIGHT 8, UP 1, DOWN 2, B 4, A 5 |
| amp | BCLK 35, LRC 7, DIN 14 |
| mic | SCK 35, WS 7, SD 6 |
| front LED | 3 (plain LED, through 330R) |
| back RGB | 48 (onboard RGB) |
