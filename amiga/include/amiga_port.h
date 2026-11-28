/*
 * amiga_port.h -- GLTron for AmigaOS: forced into every source file
 * (Makefile: -include amiga/include/amiga_port.h).
 *
 * exit(): GLTron calls exit() from many places (fatal errors, the end of
 * the credits). The game runs on a stack of its own (amiga/main_amiga.c);
 * Amiga_Exit() closes the GL context and minigl.library, then jumps back to
 * that stack's base, where main() frees it and returns to libnix. A plain
 * exit() from the swapped stack would leave the GL screen open and the
 * stack allocated.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_PORT_H
#define GLTRON_AMIGA_PORT_H

#ifndef GLTRON_AMIGA
#define GLTRON_AMIGA 1
#endif

#ifdef __GNUC__
void Amiga_Exit(int rc) __attribute__((noreturn));
#else
void Amiga_Exit(int rc);
#endif

#ifndef GLTRON_AMIGA_REAL_EXIT
#define exit(rc) Amiga_Exit(rc)
#endif

/* GLTron writes its log lines to stdout and stderr alike; on the Amiga they
 * are one stream, in order, that one redirection (or the console) gets. */
#include <stdio.h>
#undef stderr
#define stderr stdout

/* SDL_Delay */
void Amiga_Delay(unsigned int ms);

/* Test aid (amiga/system_amiga.c): with the variable GLTronLoadTimes set,
 * each loading step prints its time since the program started */
void Amiga_LoadTime(const char *step);

/* the loading screen (src/video/loadscreen.c): its own millisecond clock
   (the game's SystemGetElapsedTime stays untouched) and a present that is
   not one of the game's frames (GLTronShot counts only those) */
unsigned int Amiga_LoadClock(void);
void Amiga_SwapLoadingFrame(void);
/* is the variable set (test aids)? */
int Amiga_VarSet(const char *name);

/* the GL context is up (amiga/video_amiga.c) */
int Amiga_VideoOpen(void);
/* close the GL context and minigl.library, if open (exit paths) */
void Amiga_VideoShutdown(void);
/* stop AHI, free samples (exit paths) */
void Amiga_AudioShutdown(void);
/* joystick ports back to the mouse (exit paths) */
void Amiga_InputShutdown(void);

/* with the variable GLTronProfile=<file>: sample the program counter from
 * here to Amiga_ProfStop (the timedemo), RadeonGL's tools/profile.py
 * reads the file (amiga/prof_amiga.c) */
void Amiga_ProfStart(void);
void Amiga_ProfStop(void);
/* GLTronProfileMixer=1: the sound process instead (amiga/audio_amiga.c) */
void Amiga_ProfMixerStart(void);
void Amiga_ProfMixerStop(void);

/* -B: the play benchmark instead of the timedemo (src/game/timedemo.c) */
extern int amiga_playbench;
/* -T (and -B): the time demo only -- display sync off for it
   (amiga/video_amiga.c) */
extern int amiga_timedemo_only;
/* a screen restart would open the same screen again (amiga/video_amiga.c;
   src/game/scripting_interface.c keeps the screen then) */
int Amiga_VideoUnchanged(void);
/* test aid GLTronAt="N lua": the Lua line to run after the time demo's
   frame N, else NULL (amiga/video_amiga.c) */
const char *Amiga_FrameAction(int frame);

#endif /* GLTRON_AMIGA_PORT_H */
