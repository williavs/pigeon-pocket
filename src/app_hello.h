// hello: the smallest app. Copy this file, rename everything called "hello", add it to games.h, and it is in the menu.
#pragma once
#include "zine.h"
#include "synth.h"
namespace hello {
static int x, y, leaving;
static void begin() { x = 120; y = 70; leaving = 0; setTone(T_WOOD); }                       // once, when it opens
static void tick(const Input &in) {                                                         // 50 times a second
  if (in.held[K_LEFT])  x -= 2;
  if (in.held[K_RIGHT]) x += 2;
  if (in.held[K_UP])    y -= 2;
  if (in.held[K_DOWN])  y += 2;
  if (in.hit[K_A]) pluck(3, 55 + x / 20, .8f);                                              // a guitar note, higher on the right
  if (in.hit[K_B]) drum(D_SNARE, .8f);
  leaving = in.held[K_A] && in.held[K_B] ? leaving + 1 : 0; if (leaving == 25) leave();     // hold A+B: back to the menu
}
static void draw(GFXcanvas16 &c) {                                                          // paint the whole screen, every time
  Inks in = INKS_BLUE;                                                                      // INKS_EMBER, _MARIGOLD, _MOSS, _BLUE, _PLUM
  print(c, A_SHEET, 0, 0, in);                                                              // a sheet of paper
  type(c, HEAD, 10, 26, "hello", in[X_INK]);
  printC(c, A_BIRD0, x, y, in);                                                             // more pictures: the names in art.h
  label(c, 10, 114, "arrows, A, B", in[X_SPOT], in[X_INK]);
}
static bool over() { return false; } static int score() { return 0; } static Input bot() { return {}; }
static void poster(GFXcanvas16 &c, int x0, float) { c.fillRect(x0 < 0 ? 0 : x0, 0, W, H, INKS_BLUE[X_SPOT]); type(c, BIG, x0 + 20, 80, "hello", INKS_BLUE[X_INK], 0, W); }
}  // namespace hello
static const Game APP_HELLO = { "hello", "yours to change", nullptr, hello::begin, hello::tick, hello::draw, hello::over, hello::score, hello::bot, hello::poster, true, 0 };
