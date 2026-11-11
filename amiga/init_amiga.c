/*
 * init_amiga.c -- GLTron for AmigaOS: replaces src/game/init_sdl.c.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "game/init.h"
#include "amiga_video.h"

#include <stdio.h>
#include <stdlib.h>

int video_initialized = 0;

/* audio_amiga.c opens AHI itself in Audio_Init */
void audioInit(void)
{
}

/* The first platform call of GLTron's start (initVideo comes before
 * initInput): the keymap and the clock open here. */
void videoInit(void)
{
	if (!Amiga_SystemOpen()) {
		fprintf(stderr, "[init] the Amiga system layer did not open\n");
		exit(1);
	}
	video_initialized = 1;
}

void inputInit(void)
{
	Amiga_JoyOpen();
}

void Amiga_InputShutdown(void)
{
	Amiga_JoyClose();
	Amiga_SystemClose();
}
