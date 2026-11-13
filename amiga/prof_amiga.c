/*
 * prof_amiga.c -- GLTron for AmigaOS: a PC profile of the timedemo.
 *
 * With the variable GLTronProfile=<file> set, the timedemo is sampled
 * every 5 ms (at most 12,000 samples) by RadeonGL's PC sampler
 * (../RadeonGL/glsmoke/pcprof.c, the one GLQuake uses). The file holds two
 * anchors -- minigl.library's glTexCoord2f hook and this program's main --
 * from which RadeonGL's tools/profile.py places the library and the
 * program:
 *
 *   python3 ../RadeonGL/tools/profile.py <file> --prog dist/GLTron/GLTron \
 *       --lib <the minigl.library that ran>
 *
 * The sampler costs a few percent: time profiled runs separately.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "pcprof.h"
#include <proto/minigl.h>
#include <proto/dos.h>

#include <stdlib.h>

int main(int argc, char *argv[]);

static char prof_path[256];
static ULONG prof_lib;

static int ProfMixerWanted(void)
{
	char buf[8];

	return GetVar((CONST_STRPTR) "GLTronProfileMixer", (STRPTR) buf, sizeof(buf), 0) > 0;
}

static void ProfStart(void)
{
	if (prof_lib != 0)
		return;
	if (GetVar((CONST_STRPTR) "GLTronProfile", (STRPTR) prof_path, sizeof(prof_path), 0) <= 0)
		return;
	prof_lib = (ULONG) MiniGLDispatch->GLTexCoord2f;
	/* GLTronProfileLongs=n (64..512): longwords kept per sample, for deep
	 * call chains; the sample count shrinks to keep the file ~3 MB */
	{
		char buf[16];
		ULONG longs = 64;
		if (GetVar((CONST_STRPTR) "GLTronProfileLongs", (STRPTR) buf, sizeof(buf), 0) > 0)
			longs = strtoul(buf, NULL, 10);
		if (longs < 64)
			longs = 64;
		if (longs > 512)
			longs = 512;
		if (!PcProf_Start(5000, 768000UL / longs, longs))
			prof_lib = 0;
	}
}

static void ProfStop(void)
{
	if (prof_lib == 0)
		return;
	PcProf_Stop(prof_path, prof_lib, (ULONG) main);
	prof_lib = 0;
}

/* the timedemo (the game's task) -- not when the mixer is profiled */
void Amiga_ProfStart(void)
{
	if (!ProfMixerWanted())
		ProfStart();
}

void Amiga_ProfStop(void)
{
	if (!ProfMixerWanted())
		ProfStop();
}

/* GLTronProfileMixer=1 (with GLTronProfile=<file>): the sound process
 * sampled instead, from its start to its end (amiga/audio_amiga.c's
 * MixerProc; the sampler's reply port is the caller's, so the same task
 * starts and stops it) */
void Amiga_ProfMixerStart(void)
{
	if (ProfMixerWanted())
		ProfStart();
}

void Amiga_ProfMixerStop(void)
{
	if (ProfMixerWanted())
		ProfStop();
}
