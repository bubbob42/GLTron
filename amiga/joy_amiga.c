/*
 * joy_amiga.c -- GLTron for AmigaOS: a joystick or CD32 pad in the
 * joystick port (lowlevel.library port 1), as GLTron's "joy0".
 *
 * Rules (from GLQuake for R200; a port-0 mouse broke after lowlevel's
 * autosense was left on it):
 * - port 0 (the mouse port) is never read;
 * - port 1 is read only once something was found there, and its type is
 *   then locked (autosense clocks for a pad on every read);
 * - on exit port 1 goes back to autosense, port 0 to the mouse.
 *
 * Directions become SYSTEM_JOY_LEFT..DOWN, buttons SYSTEM_JOY_BUTTON_0..6
 * (red, blue, green, yellow, forward, reverse, play), each as a key down
 * and a key up, as GLTron's SDL code made them.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "base/nebu_system.h"
#include "input/nebu_input_system.h"
#include "amiga_video.h"

#include <exec/types.h>
#include <libraries/lowlevel.h>
#include <utility/tagitem.h>
#include <proto/exec.h>
#include <proto/lowlevel.h>

#include <stdio.h>

struct Library *LowLevelBase;
static int joy_found;
static ULONG joy_last;

struct JoyBit {
	ULONG bit;
	int key;
};

static const struct JoyBit joy_bits[] = {
	{ JPF_JOY_LEFT, SYSTEM_JOY_LEFT },
	{ JPF_JOY_RIGHT, SYSTEM_JOY_RIGHT },
	{ JPF_JOY_UP, SYSTEM_JOY_UP },
	{ JPF_JOY_DOWN, SYSTEM_JOY_DOWN },
	{ JPF_BUTTON_RED, SYSTEM_JOY_BUTTON_0 },
	{ JPF_BUTTON_BLUE, SYSTEM_JOY_BUTTON_1 },
	{ JPF_BUTTON_GREEN, SYSTEM_JOY_BUTTON_2 },
	{ JPF_BUTTON_YELLOW, SYSTEM_JOY_BUTTON_3 },
	{ JPF_BUTTON_FORWARD, SYSTEM_JOY_BUTTON_4 },
	{ JPF_BUTTON_REVERSE, SYSTEM_JOY_BUTTON_5 },
	{ JPF_BUTTON_PLAY, SYSTEM_JOY_BUTTON_6 },
	{ 0, 0 }
};

void Amiga_JoyOpen(void)
{
	ULONG state, type;
	int i;

	if (LowLevelBase == NULL)
		LowLevelBase = OpenLibrary((CONST_STRPTR) "lowlevel.library", 40);
	if (LowLevelBase == NULL)
		return;
	/* autosense needs a few reads to settle */
	type = JP_TYPE_NOTAVAIL;
	for (i = 0; i < 4; i++) {
		state = ReadJoyPort(1);
		type = state & JP_TYPE_MASK;
	}
	if (type == JP_TYPE_JOYSTK) {
		SetJoyPortAttrs(1, SJA_Type, SJA_TYPE_JOYSTK, TAG_DONE);
		joy_found = 1;
	} else if (type == JP_TYPE_GAMECTLR) {
		SetJoyPortAttrs(1, SJA_Type, SJA_TYPE_GAMECTLR, TAG_DONE);
		joy_found = 1;
	}
	if (joy_found)
		fprintf(stderr, "[input] %s in the joystick port\n",
			type == JP_TYPE_GAMECTLR ? "game controller" : "joystick");
	joy_last = 0;
}

void Amiga_JoyPoll(void)
{
	ULONG state, changed;
	int i;

	if (!joy_found || current == NULL || current->keyboard == NULL)
		return;
	state = ReadJoyPort(1) & ~JP_TYPE_MASK;
	changed = state ^ joy_last;
	if (changed == 0)
		return;
	joy_last = state;
	for (i = 0; joy_bits[i].bit != 0; i++) {
		if (changed & joy_bits[i].bit)
			current->keyboard((state & joy_bits[i].bit) ? SYSTEM_KEYSTATE_DOWN
					  : SYSTEM_KEYSTATE_UP, joy_bits[i].key, 0, 0);
	}
}

void Amiga_JoySetThreshold(float f)
{
	(void) f;       /* digital ports: nothing to threshold */
}

void Amiga_JoyClose(void)
{
	if (LowLevelBase == NULL)
		return;
	SetJoyPortAttrs(1, SJA_Type, SJA_TYPE_AUTOSENSE, TAG_DONE);
	SetJoyPortAttrs(0, SJA_Type, SJA_TYPE_MOUSE, TAG_DONE);
	CloseLibrary(LowLevelBase);
	LowLevelBase = NULL;
	joy_found = 0;
}
