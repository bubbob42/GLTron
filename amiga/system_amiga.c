/*
 * system_amiga.c -- GLTron for AmigaOS: nebu's system and input layer.
 *
 * Replaces nebu/base/system.c and nebu/input/input_system.c (SDL):
 * the main loop, the millisecond clock, keyboard and mouse.
 *
 * Input comes from the IDCMP of the GL context's window (video_amiga.c).
 * Keys are delivered as SDL 1.2 keysym numbers (amiga/include/SDL.h): the
 * main block through the user's keymap (MapRawKey, so a German keyboard's
 * z/y and umlauts arrive as printed), the keypad, cursor and function keys
 * through a table of Amiga raw key codes. Auto-repeat is dropped, as GLTron
 * asked SDL for (SDL_EnableKeyRepeat(0, 0)).
 *
 * The mouse: GLTron's game reads it RELATIVELY -- it warps the pointer to a
 * centre and takes the distance on the next move. While the pointer is
 * hidden (in the game) the window reports deltas (IDCMP_DELTAMOVE) and they
 * are handed on as centre + delta; nothing moves the real pointer.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "base/nebu_system.h"
#include "input/nebu_input_system.h"
#include "input/nebu_system_keynames.h"
#include "video/nebu_video_system.h"
#include "configuration/configuration.h"

#include "amiga_video.h"

#include <exec/types.h>
#include <exec/io.h>
#include <devices/timer.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/keymap.h>
#include <proto/timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Callbacks *current = 0;
static int return_code = -1;
static int redisplay = 0;

struct Library *KeymapBase;
struct Device *TimerBase;
static struct timerequest timer_io;
static int timer_open;
static struct timeval time_base;
static int time_based;

/* the mouse: relative while the pointer is hidden */
static int mouse_relative;
static int mouse_cx, mouse_cy;

/* ------------------------------------------------------------------ */
/* clock */

static int OpenClock(void)
{
	if (timer_open)
		return 1;
	memset(&timer_io, 0, sizeof(timer_io));
	if (OpenDevice((CONST_STRPTR) TIMERNAME, UNIT_MICROHZ, (struct IORequest *) &timer_io, 0) != 0)
		return 0;
	TimerBase = timer_io.tr_node.io_Device;
	timer_open = 1;
	return 1;
}

/* Test aid: with the variable GLTronLoadTimes set, each loading step at the
 * start prints its time since the program started ("[load]  1234 ms art"),
 * the measurement for a loading screen (docs/TODO.md). Its own clock, read
 * only when the variable is set: SystemGetElapsedTime(), the game's clock,
 * is not touched, so the time demo's numbers stay as they are. */
void Amiga_LoadTime(const char *step)
{
	static int state = -1;          /* -1 not read yet, 0 off, 1 on */
	static struct timeval base;
	struct timeval now;
	char buf[8];
	long ms;

	if (state < 0) {
		state = 0;
		if (GetVar((CONST_STRPTR) "GLTronLoadTimes", (STRPTR) buf, sizeof(buf), 0) > 0
		    && OpenClock()) {
			GetSysTime(&base);
			state = 1;
		}
	}
	if (state == 0)
		return;
	GetSysTime(&now);
	ms = (long) (now.tv_secs - base.tv_secs) * 1000L
	     + ((long) now.tv_micro - (long) base.tv_micro) / 1000L;
	printf("[load] %6ld ms  %s\n", ms, step);
}

int Amiga_VarSet(const char *name)
{
	char buf[8];

	return GetVar((CONST_STRPTR) name, (STRPTR) buf, sizeof(buf), 0) > 0;
}

/* the loading screen's clock: milliseconds since its first call, apart
   from the game's SystemGetElapsedTime() */
unsigned int Amiga_LoadClock(void)
{
	static int based;
	static struct timeval base;
	struct timeval now;

	if (!OpenClock())
		return 0;
	GetSysTime(&now);
	if (!based) {
		base = now;
		based = 1;
	}
	return (unsigned int) ((now.tv_secs - base.tv_secs) * 1000UL)
	       + (unsigned int) (((long) now.tv_micro - (long) base.tv_micro) / 1000L);
}

unsigned int SystemGetElapsedTime(void)
{
	struct timeval now;
	unsigned long secs, micro;

	if (!OpenClock())
		return 0;
	GetSysTime(&now);
	if (!time_based) {
		time_base = now;
		time_based = 1;
	}
	secs = now.tv_secs - time_base.tv_secs;
	if (now.tv_micro >= time_base.tv_micro) {
		micro = now.tv_micro - time_base.tv_micro;
	} else {
		micro = now.tv_micro + 1000000UL - time_base.tv_micro;
		secs--;
	}
	return (unsigned int) (secs * 1000UL + micro / 1000UL);
}

void Amiga_Delay(unsigned int ms)
{
	ULONG ticks;

	ticks = (ms + 19) / 20;
	if (ticks == 0)
		ticks = 1;
	Delay(ticks);
}

static void CloseClock(void)
{
	if (timer_open) {
		CloseDevice((struct IORequest *) &timer_io);
		timer_open = 0;
		TimerBase = NULL;
	}
}

/* ------------------------------------------------------------------ */
/* keys */

/* Amiga raw key code -> SDL 1.2 keysym; 0 = through the keymap */
static const unsigned short raw_to_key[0x80] = {
	/* 0x00 */ 0, 0, 0, 0, 0, 0, 0, 0,
	/* 0x08 */ 0, 0, 0, 0, 0, 0, 0, SDLK_KP0,
	/* 0x10 */ 0, 0, 0, 0, 0, 0, 0, 0,
	/* 0x18 */ 0, 0, 0, 0, 0, SDLK_KP1, SDLK_KP2, SDLK_KP3,
	/* 0x20 */ 0, 0, 0, 0, 0, 0, 0, 0,
	/* 0x28 */ 0, 0, 0, 0, 0, SDLK_KP4, SDLK_KP5, SDLK_KP6,
	/* 0x30 */ 0, 0, 0, 0, 0, 0, 0, 0,
	/* 0x38 */ 0, 0, 0, 0, SDLK_KP_PERIOD, SDLK_KP7, SDLK_KP8, SDLK_KP9,
	/* 0x40 */ SDLK_SPACE, SDLK_BACKSPACE, SDLK_TAB, SDLK_KP_ENTER,
	           SDLK_RETURN, SDLK_ESCAPE, SDLK_DELETE, SDLK_INSERT,
	/* 0x48 */ SDLK_PAGEUP, SDLK_PAGEDOWN, SDLK_KP_MINUS, SDLK_F11,
	           SDLK_UP, SDLK_DOWN, SDLK_RIGHT, SDLK_LEFT,
	/* 0x50 */ SDLK_F1, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8,
	/* 0x58 */ SDLK_F9, SDLK_F10, 300, 302, SDLK_KP_DIVIDE, SDLK_KP_MULTIPLY,
	           SDLK_KP_PLUS, SDLK_HELP,
	/* 0x60 */ SDLK_LSHIFT, SDLK_RSHIFT, SDLK_CAPSLOCK, SDLK_LCTRL,
	           SDLK_LALT, SDLK_RALT, SDLK_LMETA, SDLK_RMETA,
	/* 0x68 */ 0, 0, 0, 0, 0, 0, 0, SDLK_F12,
	/* 0x70 */ SDLK_HOME, SDLK_END, 0, 0, 0, 0, 0, 0,
	/* 0x78 */ 0, 0, 0, 0, 0, 0, 0, 0
};

/* raw key codes of the main block that go through the keymap */
static int ThroughKeymap(UWORD raw)
{
	if (raw <= 0x0D)
		return 1;
	if (raw >= 0x10 && raw <= 0x1B)
		return 1;
	if (raw >= 0x20 && raw <= 0x2B)
		return 1;
	if (raw >= 0x30 && raw <= 0x3A)
		return 1;
	return 0;
}

static int MapKey(UWORD raw)
{
	struct InputEvent ie;
	UBYTE buf[4];
	LONG n;

	if (raw >= 0x80)
		return 0;
	if (raw_to_key[raw] != 0)
		return raw_to_key[raw];
	if (!ThroughKeymap(raw) || KeymapBase == NULL)
		return 0;
	memset(&ie, 0, sizeof(ie));
	ie.ie_Class = IECLASS_RAWKEY;
	ie.ie_Code = raw;
	ie.ie_Qualifier = 0;
	n = MapRawKey(&ie, (STRPTR) buf, sizeof(buf), NULL);
	if (n != 1)
		return 0;
	/* SDL keysyms are lower case */
	if (buf[0] >= 'A' && buf[0] <= 'Z')
		return buf[0] - 'A' + 'a';
	return buf[0];
}

struct KeyName {
	int key;
	const char *name;
};

static const struct KeyName key_names[] = {
	{ SDLK_BACKSPACE, "backspace" }, { SDLK_TAB, "tab" },
	{ SDLK_RETURN, "return" }, { SDLK_ESCAPE, "escape" },
	{ SDLK_SPACE, "space" }, { SDLK_DELETE, "delete" },
	{ SDLK_KP0, "[0]" }, { SDLK_KP1, "[1]" }, { SDLK_KP2, "[2]" },
	{ SDLK_KP3, "[3]" }, { SDLK_KP4, "[4]" }, { SDLK_KP5, "[5]" },
	{ SDLK_KP6, "[6]" }, { SDLK_KP7, "[7]" }, { SDLK_KP8, "[8]" },
	{ SDLK_KP9, "[9]" }, { SDLK_KP_PERIOD, "[.]" },
	{ SDLK_KP_DIVIDE, "[/]" }, { SDLK_KP_MULTIPLY, "[*]" },
	{ SDLK_KP_MINUS, "[-]" }, { SDLK_KP_PLUS, "[+]" },
	{ SDLK_KP_ENTER, "enter" }, { 300, "[(]" }, { 302, "[)]" },
	{ SDLK_UP, "up" }, { SDLK_DOWN, "down" },
	{ SDLK_RIGHT, "right" }, { SDLK_LEFT, "left" },
	{ SDLK_INSERT, "insert" }, { SDLK_HOME, "home" }, { SDLK_END, "end" },
	{ SDLK_PAGEUP, "page up" }, { SDLK_PAGEDOWN, "page down" },
	{ SDLK_F1, "f1" }, { SDLK_F2, "f2" }, { SDLK_F3, "f3" },
	{ SDLK_F4, "f4" }, { SDLK_F5, "f5" }, { SDLK_F6, "f6" },
	{ SDLK_F7, "f7" }, { SDLK_F8, "f8" }, { SDLK_F9, "f9" },
	{ SDLK_F10, "f10" }, { SDLK_F11, "f11" }, { SDLK_F12, "f12" },
	{ SDLK_CAPSLOCK, "caps lock" },
	{ SDLK_LSHIFT, "left shift" }, { SDLK_RSHIFT, "right shift" },
	{ SDLK_LCTRL, "ctrl" }, { SDLK_RCTRL, "right ctrl" },
	{ SDLK_LALT, "left alt" }, { SDLK_RALT, "right alt" },
	{ SDLK_LMETA, "left amiga" }, { SDLK_RMETA, "right amiga" },
	{ SDLK_HELP, "help" },
	{ 0, NULL }
};

char *SystemGetKeyName(int key)
{
	static char one[2];
	int i;

	if (key >= SYSTEM_CUSTOM_KEYS) {
		for (i = 0; i < CUSTOM_KEY_COUNT; i++) {
			if (custom_keys.key[i].key == key)
				return custom_keys.key[i].name;
		}
		return "unknown custom key";
	}
	for (i = 0; key_names[i].name != NULL; i++) {
		if (key_names[i].key == key)
			return (char *) key_names[i].name;
	}
	if (key > 32 && key < 256 && key != 127) {
		one[0] = (char) key;
		one[1] = 0;
		return one;
	}
	return "unknown key";
}

/* ------------------------------------------------------------------ */
/* the mouse and input grabbing */

void SystemGrabInput(void)
{
}

void SystemUngrabInput(void)
{
}

void SystemWarpPointer(int x, int y)
{
	mouse_cx = x;
	mouse_cy = y;
}

void SystemHidePointer(void)
{
	Amiga_VideoPointer(0);
	mouse_relative = 1;
	Amiga_VideoDeltaMouse(1);
}

void SystemUnhidePointer(void)
{
	Amiga_VideoPointer(1);
	mouse_relative = 0;
	Amiga_VideoDeltaMouse(0);
}

void SystemMouse(int buttons, int state, int x, int y)
{
	if (current && current->mouse != NULL)
		current->mouse(buttons, state, x, y);
}

void SystemMouseMotion(int x, int y)
{
	if (current && current->mouseMotion != NULL)
		current->mouseMotion(x, y);
}

void SystemSetJoyThreshold(float f)
{
	Amiga_JoySetThreshold(f);
}

/* SDL events never exist here; declared by nebu_system.h */
void SystemHandleInput(SDL_Event *event)
{
	(void) event;
}

static void Key(int state, int key)
{
	if (key != 0 && current && current->keyboard != NULL)
		current->keyboard(state, key, 0, 0);
}

static void Button(int button, int pressed, int x, int y)
{
	SystemMouse(button, pressed ? SDL_PRESSED : SDL_RELEASED, x, y);
}

/* Window closed or Ctrl-C: GLTron's own way out of the menu */
static void Quit(int rc)
{
	saveSettings();
	exit(rc);
}

/* the contexts opened so far (amiga/video_amiga.c) */
extern unsigned long amiga_gl_generation;

/* test aid GLTronQuitAfter=<seconds>: leave as the menu's Quit does once
   that long has passed (unattended menu tests: test/auto/RunMenuRestart,
   whose program text is only written when GLTron ends). Read once. */
static long quit_after = -2;

static void QuitAfter(void)
{
	char buf[16];

	if (quit_after == -2) {
		quit_after = -1;
		if (GetVar((CONST_STRPTR) "GLTronQuitAfter", (STRPTR) buf, sizeof(buf), 0) > 0)
			quit_after = atol(buf);
		SystemGetElapsedTime();     /* the clock starts now */
	}
	if (quit_after > 0 && SystemGetElapsedTime() > (unsigned int) quit_after * 1000U) {
		fprintf(stderr, "[test] GLTronQuitAfter: %ld s passed, leaving\n", quit_after);
		Quit(0);
	}
}

static void PollEvents(void)
{
	struct Window *win;
	struct IntuiMessage *im;
	ULONG cls;
	UWORD code, qual;
	WORD mx, my;
	unsigned long gen;

	if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)
		Quit(5);
	QuitAfter();

	Amiga_JoyPoll();

	win = Amiga_VideoInputWindow();
	if (win == NULL || win->UserPort == NULL)
		return;
	gen = amiga_gl_generation;
	while ((im = (struct IntuiMessage *) GetMsg(win->UserPort)) != NULL) {
		cls = im->Class;
		code = im->Code;
		qual = im->Qualifier;
		mx = im->MouseX;
		my = im->MouseY;
		ReplyMsg((struct Message *) im);

		switch (cls) {
		case IDCMP_RAWKEY:
			if (qual & IEQUALIFIER_REPEAT)
				break;
			if (code & IECODE_UP_PREFIX)
				Key(SYSTEM_KEYSTATE_UP, MapKey(code & ~IECODE_UP_PREFIX));
			else
				Key(SYSTEM_KEYSTATE_DOWN, MapKey(code));
			break;
		case IDCMP_MOUSEBUTTONS:
			if (mouse_relative) {
				mx = mouse_cx;
				my = mouse_cy;
			}
			switch (code) {
			case SELECTDOWN: Button(SDL_BUTTON_LEFT, 1, mx, my); break;
			case SELECTUP:   Button(SDL_BUTTON_LEFT, 0, mx, my); break;
			case MENUDOWN:   Button(SDL_BUTTON_RIGHT, 1, mx, my); break;
			case MENUUP:     Button(SDL_BUTTON_RIGHT, 0, mx, my); break;
			case MIDDLEDOWN: Button(SDL_BUTTON_MIDDLE, 1, mx, my); break;
			case MIDDLEUP:   Button(SDL_BUTTON_MIDDLE, 0, mx, my); break;
			default: break;
			}
			break;
		case IDCMP_MOUSEMOVE:
			if (mouse_relative) {
				if (mx != 0 || my != 0)
					SystemMouseMotion(mouse_cx + mx, mouse_cy + my);
			} else {
				SystemMouseMotion(mx, my);
			}
			break;
		case IDCMP_CLOSEWINDOW:
			Quit(0);
			break;
		default:
			break;
		}
		/* A key or a click may have opened the screen again from inside
		   its callback (the menu's Shadow Type, resolutions, Windowed,
		   Display sync: c_video_restart). The window read above and its
		   port are gone then -- GetMsg on them read freed memory and
		   ReplyMsg jumped into it (Guru 80000003, the user 2026-11-13).
		   Stop here; the next round reads the new window's port. */
		if (amiga_gl_generation != gen)
			break;
	}
}

/* ------------------------------------------------------------------ */
/* the main loop */

int SystemMainLoop(void)
{
	return_code = -1;
	while (return_code == -1) {
		PollEvents();
		if (current == NULL)
			continue;
		if (redisplay) {
			current->display();
			redisplay = 0;
		} else {
			current->idle();
		}
	}
	if (current->exit)
		(current->exit)();
	return return_code;
}

void SystemRegisterCallbacks(Callbacks *cb)
{
	current = cb;
}

void SystemExitLoop(int value)
{
	return_code = value;
}

void SystemPostRedisplay(void)
{
	redisplay = 1;
}

void SystemExit(void)
{
	exit(0);
}

/* ------------------------------------------------------------------ */
/* opened by init_amiga.c's inputInit, closed by Amiga_InputShutdown */

int Amiga_SystemOpen(void)
{
	if (KeymapBase == NULL)
		KeymapBase = OpenLibrary((CONST_STRPTR) "keymap.library", 36);
	if (KeymapBase == NULL)
		fprintf(stderr, "[input] no keymap.library 36: letter keys will not work\n");
	if (!OpenClock()) {
		fprintf(stderr, "[system] timer.device did not open\n");
		return 0;
	}
	return 1;
}

void Amiga_SystemClose(void)
{
	if (KeymapBase != NULL) {
		CloseLibrary(KeymapBase);
		KeymapBase = NULL;
	}
	CloseClock();
}
