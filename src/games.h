// What is on it, in menu order.
#pragma once
#include "g_holes.h"
#include "g_fry.h"
#include "g_wires.h"
#include "app_ask.h"
#include "app_beats.h"
#include "app_sampler.h"
#include "app_zine.h"
#include "app_chords.h"
#include "app_tuner.h"
#include "app_click.h"
#include "app_guts.h"
#include "app_hello.h"   // your starting point. add &APP_HELLO to the list below to see it in the menu
#include "app_readme.h"
static const Game *const GAMES[] = { &GAME_HOLES, &APP_FRY, &GAME_WIRES, &APP_BEATS, &APP_SAMPLER, &APP_ZINE, &APP_ASK, &APP_CHORDS, &APP_TUNER, &APP_CLICK, &APP_GUTS, &APP_README };
static const int NUM_GAMES = sizeof(GAMES) / sizeof(GAMES[0]);
