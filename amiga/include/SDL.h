/*
 * SDL.h -- GLTron for AmigaOS. This is NOT SDL.
 *
 * GLTron's portable code names a few SDL constants and types. This header
 * gives them the values the Amiga layer (amiga/system_amiga.c) produces, so
 * those files compile unchanged. Key numbers follow SDL 1.2's keysym
 * numbering because GLTron's Lua configuration (scripts/config.lua and every
 * saved gltron.ini) stores keys as those numbers.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_SDL_H
#define GLTRON_AMIGA_SDL_H

#include "amiga_port.h"

/* keys: SDL 1.2 keysym numbers (printable keys are their ASCII code) */
enum {
	SDLK_UNKNOWN = 0,
	SDLK_BACKSPACE = 8,
	SDLK_TAB = 9,
	SDLK_RETURN = 13,
	SDLK_ESCAPE = 27,
	SDLK_SPACE = 32,
	SDLK_DELETE = 127,
	SDLK_KP0 = 256,
	SDLK_KP1, SDLK_KP2, SDLK_KP3, SDLK_KP4,
	SDLK_KP5, SDLK_KP6, SDLK_KP7, SDLK_KP8, SDLK_KP9,
	SDLK_KP_PERIOD = 266,
	SDLK_KP_DIVIDE = 267,
	SDLK_KP_MULTIPLY = 268,
	SDLK_KP_MINUS = 269,
	SDLK_KP_PLUS = 270,
	SDLK_KP_ENTER = 271,
	SDLK_KP_EQUALS = 272,
	SDLK_UP = 273,
	SDLK_DOWN = 274,
	SDLK_RIGHT = 275,
	SDLK_LEFT = 276,
	SDLK_INSERT = 277,
	SDLK_HOME = 278,
	SDLK_END = 279,
	SDLK_PAGEUP = 280,
	SDLK_PAGEDOWN = 281,
	SDLK_F1 = 282,
	SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8,
	SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12, SDLK_F13, SDLK_F14, SDLK_F15,
	SDLK_CAPSLOCK = 301,
	SDLK_RSHIFT = 303,
	SDLK_LSHIFT = 304,
	SDLK_RCTRL = 305,
	SDLK_LCTRL = 306,
	SDLK_RALT = 307,
	SDLK_LALT = 308,
	SDLK_RMETA = 309,
	SDLK_LMETA = 310,
	SDLK_HELP = 315,
	SDLK_LAST
};

/* SDL 1.2 has no SDLK_ENTER; nebu names it once (SYSTEM_KEY_ENTER) */
#define SDLK_ENTER SDLK_KP_ENTER

/* mouse: the values GLTron compares against */
#define SDL_MOUSEBUTTONDOWN 5
#define SDL_MOUSEBUTTONUP   6
#define SDL_RELEASED        0
#define SDL_PRESSED         1
#define SDL_BUTTON_LEFT     1
#define SDL_BUTTON_MIDDLE   2
#define SDL_BUTTON_RIGHT    3

/* nebu_system.h declares SystemHandleInput(SDL_Event *); the Amiga layer
 * does not use it, only the name must exist */
typedef struct GLTronAmigaEvent SDL_Event;

#define SDL_Delay(ms) Amiga_Delay(ms)

#endif /* GLTRON_AMIGA_SDL_H */
