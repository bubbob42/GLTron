/*
 * main_amiga.c -- GLTron for AmigaOS: the program's entry.
 *
 * - Refuses a machine without a 68040/68060 FPU: the build is 68060 code
 *   and holds some 2,000 FPU instructions a 68881/68882 does not have
 *   (fsmove, fsadd, fsmul ...; RadeonGL's tools/check_fpu881.py) -- the
 *   first would be a Guru 8000000B on a 68020/68030 with an FPU.
 * - Runs the game (src/gltron.c's main, compiled as gltron_main) on a
 *   stack of its own: libnix ignores __stack, and Lua plus GLTron's
 *   recursion need far more than a shell's default 4 KB. The pattern is
 *   GLQuake for R200's (RadeonGL-GLQuake sys_amiga.c): every way out goes
 *   through Amiga_Exit(), which closes the GL context and minigl.library
 *   and then longjmps back to the big stack's base; the stack is swapped
 *   back there and freed, and libnix's exit runs from main's return.
 * - Turns off libnix's Ctrl-C check inside read()/write(): it would end
 *   the program in the middle of a printf without closing the GL screen.
 *   The main loop (system_amiga.c) handles Ctrl-C itself.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#define GLTRON_AMIGA_REAL_EXIT
#include "amiga_port.h"
#include "gltron_version.h"

#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/tasks.h>
#include <proto/exec.h>

#include <locale.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#define GLTRON_STACK 0x80000UL      /* 512 KB */

#ifndef AFF_FPU40
#define AFF_FPU40 (1L << 6)
#endif

extern struct ExecBase *SysBase;

const char gltron_verstag[] = "$VER: GLTron " GLTRON_AMIGA_VERSION " (" GLTRON_AMIGA_DATE ") "
                              "GLTron 0.70 for minigl.library 29.1";

int gltron_main(int argc, char *argv[]);

static struct StackSwapStruct sw_sss;
static APTR sw_mem;
static int sw_argc;
static char **sw_argv;
static int sw_rc;
static int sw_on;
static jmp_buf sw_quit;
static int shut_done;

/* libnix: read()/write() call __chkabort(), whose default raises SIGINT on
 * Ctrl-C and ends the program without GLTron's cleanup. */
void __chkabort(void)
{
}

/* libnix's decimal point (libnix.a __decimalpoint.o; strtod, scanf and
 * printf read it) */
extern const char *__decimalpoint;

/* Numbers in GLTron's scripts, models and saved settings are written with
 * a '.'. libnix's locale constructor (pulled in by Lua's os.setlocale)
 * takes the decimal separator from the user's locale -- a ',' on a German
 * system, where Lua then failed on "0.05" (MEASURED in FS-UAE, 2026-11-11).
 * Back to the C locale, and checked. */
static void CNumbers(void)
{
	setlocale(LC_ALL, "C");
	if (strtod("0.5", NULL) != 0.5)
		__decimalpoint = ".";
}

static void Shutdown(void)
{
	if (shut_done)
		return;
	shut_done = 1;
	Amiga_AudioShutdown();
	Amiga_InputShutdown();
	Amiga_VideoShutdown();
}

void Amiga_Exit(int rc)
{
	Shutdown();
	if (sw_on) {
		sw_rc = rc;
		longjmp(sw_quit, 1);
	}
	exit(rc);
}

/* No locals: between the two StackSwaps only statics are touched (with
 * -fomit-frame-pointer a local would be addressed through the swapped
 * stack pointer). */
static int __attribute__((noinline)) GameOnBigStack(void)
{
	StackSwap(&sw_sss);
	sw_on = 1;
	if (setjmp(sw_quit) == 0)
		sw_rc = gltron_main(sw_argc, sw_argv);
	sw_on = 0;
	Shutdown();
	StackSwap(&sw_sss);
	return sw_rc;
}

int main(int argc, char *argv[])
{
	struct Task *me;
	int rc;

	if (!(SysBase->AttnFlags & AFF_FPU40)) {
		printf("GLTron needs a 68040 or 68060 with an FPU.\n");
		return 20;
	}
	CNumbers();
	Amiga_LoadTime("start");

	me = FindTask(NULL);
	if ((ULONG) me->tc_SPUpper - (ULONG) me->tc_SPLower >= GLTRON_STACK) {
		rc = gltron_main(argc, argv);
		Shutdown();
		return rc;
	}
	sw_mem = AllocVec(GLTRON_STACK, MEMF_ANY);
	if (sw_mem == NULL) {
		printf("GLTron: no memory for a %lu byte stack.\n", GLTRON_STACK);
		return 20;
	}
	sw_sss.stk_Lower = sw_mem;
	sw_sss.stk_Upper = (ULONG) sw_mem + GLTRON_STACK;
	sw_sss.stk_Pointer = (APTR) sw_sss.stk_Upper;
	sw_argc = argc;
	sw_argv = argv;
	rc = GameOnBigStack();
	FreeVec(sw_mem);
	return rc;
}
