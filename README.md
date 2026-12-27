# pigeon pocket

the code for a handheld. one was made, by hand. this is everything that runs on it.

![](docs/screens.png)

how to work it: **[every app, every button](https://williavs.github.io/pigeon-pocket/how.html)**

you can't break it. if something goes wrong, put the original back:
**[williavs.github.io/pigeon-pocket](https://williavs.github.io/pigeon-pocket/)** (chrome or edge, plug it in, click the button)

## change something

1. get the code: green **Code** button, **Download ZIP**, unzip it. or `git clone`.
2. install python, then `pip install platformio`
3. plug the handheld in with a usb-c cable that does data
4. in the folder: `pio run -t upload`

the first time downloads a lot. after that it takes about half a minute. saved beats, chords and drawings stay.

## easy first things

| want to | open | look for |
|---|---|---|
| change what the pigeon says | `src/app_ask.h` | `SAID` |
| record your own sounds | nothing. open `sampler` on it | |
| write your own ready-made beat | `src/app_beats.h` | `P_BOOMBAP` |
| change the colours | `art/press.py` | `SPOT` |
| make your own app | copy `src/app_hello.h` | the whole file, it's 30 lines |

## with an ai

open this folder in whatever you use (claude code, cursor, codex, copilot, anything) and tell it what you want in normal words:

> read AGENTS.md. make the pigeon say goodnight if i ask it something after a long time. then put it on my handheld.

no coding tool? paste `AGENTS.md` and the file you want to change into any chat and ask it to give you the whole file back.

## what's in it

esp32-s3 supermini, 1.14" st7789 screen, max98357a amp, inmp441 mic, 2 w speaker, six buttons, two leds, a lot of solder. pins are in `AGENTS.md`.

the front light means it's on. the back one blinks when you press something, never more than 3 times a second. leave that limit alone, faster can cause seizures.

| folder | what |
|---|---|
| `src/` | everything that runs on it |
| `art/` | makes the pictures |
| `docs/` | the website |
| `sim/` | runs it on a computer, for testing. you can ignore it |

songs are public domain. the code is yours, do what you want with it (MIT).
