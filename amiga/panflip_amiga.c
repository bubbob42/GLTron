/*
 * panflip_amiga.c -- GLTron for AmigaOS: frames without tearing on
 * PiStorm3D when the library cannot flip in sync itself. Taken over from
 * Doom 64 for AmigaOS (its amiga/panflip_amiga.c, 2026-11-13), where it was
 * worked out and measured; only the names and the switches are GLTron's.
 *
 * PiStorm3D 30 flips buffers in sync only on VideoCore.card 2.0 or newer
 * (a card with a vertical blank interrupt); on 1.5, the newest there is
 * (2026-11), it keeps a single buffer -- the GPU draws straight into the
 * screen on display and the picture tears. What the PiStorm offers instead,
 * MEASURED 2026-11-13 (test/amiga/vblank.c, flipprobe.c, panprobe.c):
 *
 *   WaitTOF            the chipset's 50 Hz, not the HDMI output: no use
 *   ChangeScreenBuffer 34 ms a switch (two refreshes), spinning the CPU
 *   ScrollVPort        one refresh (17.9 ms mean at 60 Hz), spinning the CPU
 *   BltBitMap 640x480  1.0 ms
 *
 * So the program presents by itself here: its own screen, twice as tall as the
 * display (BGRA32, the format V3D writes), a bitmap of its own that the GL
 * context draws into (mglCreateContextFromBitMap), and per frame: the
 * finished frame copied into the half not on display, then the display
 * panned onto it (RasInfo RyOffset + ScrollVPort, which waits for the
 * blank). The rate follows the refresh (60 fps on the user's HDMI output;
 * PiStorm3D draws GLTron at ~110); the wait spins the CPU, but within a
 * refresh the game's own work is done by then.
 *
 * Used only on PiStorm3D (the library's id string), only full screen, only
 * with display sync on (settings.display_sync 1 to 3: amiga/video_amiga.c),
 * and not when a VideoCore.card 2+ is in the library list (then the
 * library's own flip serves). Display sync off keeps the library's own
 * screen (it may tear; the time demo runs so).
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "SDL_opengl.h"
#include "amiga_video.h"

#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <graphics/modeid.h>
#include <graphics/gfx.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <cybergraphx/cybergraphics.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/cybergraphics.h>
#include <devices/timer.h>
#include <proto/timer.h>

#include <stdio.h>
#include <string.h>

struct Library *CyberGfxBase;
extern struct Device *TimerBase;        /* system_amiga.c */

static struct Screen *pf_scr;
static struct Window *pf_win;
static struct BitMap *pf_off;
static UWORD *pf_blank;         /* an empty sprite in chip RAM: no pointer */
static int pf_w, pf_h;
static int pf_shown;            /* the half on display: 0 top, 1 bottom */
static unsigned long pf_frames, pf_tear_frames;

/* The user, 2026-11-13: "a slight stutter about every 50-90 degrees" of the
 * tour's turn (54 degrees a second): 58.8 fps on a 60 Hz output, about one
 * refresh a second shown twice. Per frame: the game's work and the render
 * wait since the last pan (work), the copy, the pan's wait for the blank;
 * a frame-to-frame time over 1.5 refreshes is a missed refresh, counted as
 * LATE when work + copy already took more than a refresh, else as a MISSED
 * BLANK (the pan spins on the line counter; the blank of the HDMI output
 * is short, and a task switch or interrupt then costs a whole refresh).
 * MEASURED on the PiStorm, -tour 600 tics: plain 31 refreshes missed (26
 * missed blanks), the pan at priority 20 10 (8), in Forbid() 9 (6); the
 * few late frames are the tour's jumps (textures load). So the pan runs at
 * priority 15 there -- but its spin (~11 ms of every 16.7 ms frame) then
 * starved every task below it (AmiAgent did not answer for minutes) and
 * the user: "priority is dangerous". So here the pan runs at the game's
 * own priority, always (Doom 64 is testing a timer.device sleep until just
 * before the blank instead, 2026-11-13). */
#define PF_REFRESH_US 16667UL
static struct timeval pf_last;
static int pf_have_last;
static unsigned long pf_late, pf_missed, pf_work_max, pf_wait_max;
static double pf_work_sum, pf_wait_sum, pf_blit_sum;

static unsigned long UsSince(const struct timeval *a, const struct timeval *b)
{
	return (unsigned long) ((b->tv_secs - a->tv_secs) * 1000000UL + b->tv_micro - a->tv_micro);
}

/* PiStorm3D without a synced flip of its own? */
int PanFlip_Wanted(void)
{
	struct Library *card;
	LONG ver = -1;
	const char *id;

	if (MiniGLBase == NULL)
		return 0;
	id = (const char *) MiniGLBase->lib_IdString;
	if (id == NULL || strstr(id, "PiStorm3D") == NULL)
		return 0;
	Forbid();
	card = (struct Library *) FindName(&SysBase->LibList, (CONST_STRPTR) "VideoCore.card");
	if (card != NULL)
		ver = card->lib_Version;
	Permit();
	return ver < 2;
}

/* the display onto half i */
static void Pan(int i)
{
	struct ViewPort *vp = &pf_scr->ViewPort;

	vp->RasInfo->RxOffset = 0;
	vp->RasInfo->RyOffset = (WORD) (i * pf_h);
	ScrollVPort(vp);
	pf_shown = i;
}

void PanFlip_Close(void)
{
	if (pf_frames > 0) {
		unsigned long n = pf_frames - pf_tear_frames;

		fprintf(stderr, "[video] own present: %lu frames, %lu of them without sync\n", pf_frames,
			 pf_tear_frames);
		if (n > 1)
			fprintf(stderr, "[video] own present: refreshes missed %lu (late frames %lu, missed blanks %lu); "
				 "work mean %lu us max %lu, copy mean %lu us, pan wait mean %lu us max %lu\n",
				 pf_late + pf_missed, pf_late, pf_missed, (unsigned long) (pf_work_sum / (n - 1)),
				 pf_work_max, (unsigned long) (pf_blit_sum / n), (unsigned long) (pf_wait_sum / n),
				 pf_wait_max);
	}
	pf_frames = pf_tear_frames = 0;
	pf_late = pf_missed = pf_work_max = pf_wait_max = 0;
	pf_work_sum = pf_wait_sum = pf_blit_sum = 0.0;
	pf_have_last = 0;
	if (pf_win != NULL) {
		ClearPointer(pf_win);
		CloseWindow(pf_win);
		pf_win = NULL;
	}
	if (pf_off != NULL) {
		FreeBitMap(pf_off);
		pf_off = NULL;
	}
	if (pf_scr != NULL) {
		CloseScreen(pf_scr);
		pf_scr = NULL;
	}
	if (pf_blank != NULL) {
		FreeVec(pf_blank);
		pf_blank = NULL;
	}
	if (CyberGfxBase != NULL) {
		CloseLibrary(CyberGfxBase);
		CyberGfxBase = NULL;
	}
}

/* The screen, the bitmap and the context drawing into it. 1: the context is
 * open (and current); 0: nothing is left open, the caller opens the
 * library's own screen instead. */
int PanFlip_Open(int w, int h)
{
	struct Rectangle clip;
	ULONG id;
	void *ctx;

	CyberGfxBase = OpenLibrary((CONST_STRPTR) "cybergraphics.library", 40);
	if (CyberGfxBase == NULL) {
		fprintf(stderr, "[video] own present: no cybergraphics.library\n");
		return 0;
	}
	id = BestModeID(BIDTAG_NominalWidth, w, BIDTAG_NominalHeight, h, BIDTAG_Depth, 24, TAG_DONE);
	if (id == INVALID_ID || !IsCyberModeID(id) || GetCyberIDAttr(CYBRIDATTR_PIXFMT, id) != PIXFMT_BGRA32 ||
	    GetCyberIDAttr(CYBRIDATTR_WIDTH, id) != (ULONG) w || GetCyberIDAttr(CYBRIDATTR_HEIGHT, id) != (ULONG) h) {
		fprintf(stderr, "[video] own present: no %d x %d BGRA32 mode ($%08lx)\n", w, h, (unsigned long) id);
		PanFlip_Close();
		return 0;
	}
	clip.MinX = 0;
	clip.MinY = 0;
	clip.MaxX = (WORD) (w - 1);
	clip.MaxY = (WORD) (h - 1);
	pf_scr = OpenScreenTags(NULL, SA_DisplayID, id, SA_Width, w, SA_Height, 2 * h,
				SA_DClip, (ULONG) &clip, SA_AutoScroll, FALSE, SA_Depth, 24,
				SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Type, CUSTOMSCREEN,
				SA_Title, (ULONG) "GLTron", TAG_DONE);
	if (pf_scr == NULL || pf_scr->RastPort.BitMap->Rows < (UWORD) (2 * h) ||
	    GetCyberMapAttr(pf_scr->RastPort.BitMap, CYBRMATTR_BPPIX) != 4) {
		fprintf(stderr, "[video] own present: the %d x %d screen did not open as it should\n", w, 2 * h);
		PanFlip_Close();
		return 0;
	}
	/* what the library allocates for itself (minigl gl.h,
	 * MGLCreateContextFromBitMap): 32 bits, displayable, the screen's friend */
	pf_off = AllocBitMap(w, h, 32, BMF_MINPLANES | BMF_DISPLAYABLE, pf_scr->RastPort.BitMap);
	pf_blank = (UWORD *) AllocVec(16, MEMF_CHIP | MEMF_CLEAR);
	/* the input window covers both halves: a click never lands outside it */
	pf_win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG) pf_scr, WA_Left, 0, WA_Top, 0,
				WA_Width, w, WA_Height, 2 * h, WA_Backdrop, TRUE, WA_Borderless, TRUE,
				WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SimpleRefresh, TRUE,
				WA_NoCareRefresh, TRUE, WA_BackFill, (ULONG) LAYERS_NOBACKFILL,
				WA_IDCMP, 0, TAG_DONE);
	if (pf_off == NULL || pf_blank == NULL || pf_win == NULL) {
		fprintf(stderr, "[video] own present: bitmap, pointer or window missing\n");
		PanFlip_Close();
		return 0;
	}
	ctx = mglCreateContextFromBitMap(pf_off);
	if (ctx == NULL) {
		fprintf(stderr, "[video] own present: the library gave no context for the bitmap\n");
		PanFlip_Close();
		return 0;
	}
	pf_w = w;
	pf_h = h;
	Pan(0);
	fprintf(stderr, "[video] own present: %d x %d screen, the display panned between its halves\n", w, 2 * h);
	return 1;
}

struct Window *PanFlip_Window(void)
{
	return pf_win;
}

int PanFlip_Active(void)
{
	return pf_scr != NULL;
}

/* after mglSwitchDisplay (which waits for the frame's render): the frame
 * into the half not on display, then the display onto it; without sync
 * into the half on display */
void PanFlip_Present(int sync)
{
	int target = sync ? !pf_shown : pf_shown;
	struct timeval t0, t1, t2;
	unsigned long work = 0, blit, wait, frame;

	GetSysTime(&t0);
	if (pf_have_last) {
		work = UsSince(&pf_last, &t0);
		pf_work_sum += (double) work;
		if (work > pf_work_max)
			pf_work_max = work;
	}
	BltBitMap(pf_off, 0, 0, pf_scr->RastPort.BitMap, 0, target * pf_h, pf_w, pf_h, 0xC0, 0xFF, NULL);
	WaitBlit();
	GetSysTime(&t1);
	blit = UsSince(&t0, &t1);
	pf_blit_sum += (double) blit;
	pf_frames++;
	if (!sync) {
		pf_tear_frames++;
		pf_last = t1;
		pf_have_last = 1;
		return;
	}
	Pan(target);                /* at the game's own priority (see above) */
	GetSysTime(&t2);
	wait = UsSince(&t1, &t2);
	pf_wait_sum += (double) wait;
	if (wait > pf_wait_max)
		pf_wait_max = wait;
	if (pf_have_last) {
		frame = UsSince(&pf_last, &t2);
		if (frame > PF_REFRESH_US * 3 / 2) {
			if (work + blit > PF_REFRESH_US)
				pf_late++;
			else
				pf_missed++;
		}
	}
	pf_last = t2;
	pf_have_last = 1;
}

/* the game's pointer: none while playing, Intuition's otherwise */
void PanFlip_Pointer(int hide)
{
	if (pf_win == NULL)
		return;
	if (hide)
		SetPointer(pf_win, pf_blank, 1, 16, 0, 0);
	else
		ClearPointer(pf_win);
}
