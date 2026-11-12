/*
 * video_amiga.c -- GLTron for AmigaOS: nebu's video layer on minigl.library.
 *
 * Replaces nebu/video/video_system.c (SDL). A GL context is a MiniGL
 * context: a screen of its own (fullscreen) or a window on the Workbench
 * (windowMode). minigl.library is opened with the first context and stays
 * open until the program ends, so "restart video" (a new resolution from
 * the menu) only deletes and recreates the context.
 *
 * No stencil buffer: SystemCreateWindow refuses one, and GLTron's own
 * fallback in src/video/video.c then turns use_stencil off.
 *
 * A fullscreen mode the library cannot open falls back to 640 x 480, then
 * 320 x 240, and the settings follow, so GLTron's viewport matches.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "video/nebu_video_system.h"
#include "configuration/configuration.h"

#include "SDL_opengl.h"
#include "amiga_video.h"

#include <exec/types.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int video_initialized;

static int vid_w = 640, vid_h = 480;
static int vid_flags;
static int vid_full;
static int mgl_open;
static int ctx_open;
static int ptr_hidden;
static int delta_on;
static int rgl_static;      /* the library names GL_RGL_static_arrays */
static int rgl_dynamic;     /* ... and GL_RGL_dynamic_arrays */
static int rgl_tag;         /* ... and GL_RGL_arrays_tag */
unsigned long amiga_gl_generation;  /* counts the contexts opened */
int amiga_gl_no_normalize;  /* gl_compat.h: capabilities the library refuses */
int amiga_gl_no_line_smooth;

/* does the library take this capability? (glEnable + glDisable, each
 * checked: GL_INVALID_ENUM = no) */
static int Refused(GLenum cap)
{
	int refused = 0;

	while (glGetError() != GL_NO_ERROR)
		;
	MGLD_glEnable(cap);
	if (glGetError() == GL_INVALID_ENUM)
		refused = 1;
	MGLD_glDisable(cap);
	if (glGetError() == GL_INVALID_ENUM)
		refused = 1;
	return refused;
}
static struct Window *in_win;

#define GLTRON_IDCMP (IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_CLOSEWINDOW)

int Amiga_Tune(int letter)
{
	static char tune[32];
	static int read;

	if (!read) {
		read = 1;
		if (GetVar((CONST_STRPTR) "GLTronTune", (STRPTR) tune, sizeof(tune), 0) <= 0)
			tune[0] = 0;
		else
			fprintf(stderr, "[video] GLTronTune=%s\n", tune);
	}
	return strchr(tune, letter) != NULL;
}

int Amiga_GLDynamicArrays(void)
{
	return ctx_open && rgl_dynamic;
}

int Amiga_GLStaticArrays(void)
{
	return ctx_open && rgl_static;
}

int Amiga_GLArraysTag(void)
{
	return ctx_open && rgl_static && rgl_tag;
}

struct Window *Amiga_VideoInputWindow(void)
{
	return ctx_open ? in_win : NULL;
}

int Amiga_VideoOpen(void)
{
	return ctx_open;
}

static void SetIdcmp(void)
{
	ULONG idcmp;

	if (in_win == NULL)
		return;
	idcmp = GLTRON_IDCMP;
	if (delta_on)
		idcmp |= IDCMP_DELTAMOVE;
	ModifyIDCMP(in_win, idcmp);
}

void Amiga_VideoPointer(int visible)
{
	if (!ctx_open)
		return;
	if (!visible && !ptr_hidden) {
		mglSetPointer();        /* MiniGL's empty pointer */
		ptr_hidden = 1;
	} else if (visible && ptr_hidden) {
		mglClearPointer();
		ptr_hidden = 0;
	}
}

void Amiga_VideoDeltaMouse(int on)
{
	if (delta_on == on)
		return;
	delta_on = on;
	if (ctx_open)
		SetIdcmp();
}

/* Test aid: with the variable GLTronShot=N the Nth frame of the context is
 * read back before it is shown and written to PROGDIR:GLTronShot-N.bmp
 * (no AmiAgent screenshot needed while GL draws). Read once. */
static long shot_frame = -2;
static unsigned long swaps;

static void MaybeShot(void)
{
	char buf[16], name[48];
	unsigned char *pix;

	if (shot_frame == -2) {
		shot_frame = -1;
		if (GetVar((CONST_STRPTR) "GLTronShot", (STRPTR) buf, sizeof(buf), 0) > 0)
			shot_frame = atol(buf);
	}
	swaps++;
	if (shot_frame <= 0 || swaps != (unsigned long) shot_frame)
		return;
	pix = malloc((size_t) vid_w * vid_h * 3);
	if (pix == NULL)
		return;
	glReadPixels(0, 0, vid_w, vid_h, GL_RGB, GL_UNSIGNED_BYTE, pix);
	sprintf(name, "PROGDIR:GLTronShot-%ld.bmp", shot_frame);
	if (SystemWriteBMP(name, vid_w, vid_h, pix) == 0)
		fprintf(stderr, "[video] frame %ld written to %s\n", shot_frame, name);
	free(pix);
}

void SystemSwapBuffers(void)
{
	if (!ctx_open)
		return;
	MaybeShot();
	mglSwitchDisplay();
}

void SystemInitWindow(int x, int y, int w, int h)
{
	(void) x;
	(void) y;
	vid_w = w;
	vid_h = h;
}

void SystemInitDisplayMode(int f, unsigned char full)
{
	vid_flags = f;
	vid_full = full;
	video_initialized = 1;
}

void SystemSetGamma(float red, float green, float blue)
{
	(void) red;
	(void) green;
	(void) blue;
}

static int TryContext(int w, int h)
{
	if (vid_full & SYSTEM_FULLSCREEN) {
		mglChooseWindowMode(GL_FALSE);
		mglChoosePixelDepth((vid_flags & SYSTEM_32_BIT) ? 32 : 16);
	} else {
		mglChooseWindowMode(GL_TRUE);
	}
	/* MiniGL's vertex buffer: a trail is drawn with up to 1,000 vertices
	 * in one glDrawElements (src/video/trail.c); PiStorm3D 30.0 answered
	 * GLTron's trails with GL_OUT_OF_MEMORY at its default (2026-11-11).
	 * 4096 as GLQuake asks for. */
	mglChooseVertexBufferSize(4096);
	if (!mglCreateContext(0, 0, w, h))
		return 0;
	if ((w != vid_w || h != vid_h)) {
		fprintf(stderr, "[video] %d x %d did not open, using %d x %d\n", vid_w, vid_h, w, h);
		vid_w = w;
		vid_h = h;
		setSettingi("width", w);
		setSettingi("height", h);
	}
	return 1;
}

int SystemCreateWindow(char *name)
{
	(void) name;

	if (vid_flags & SYSTEM_STENCIL)
		return -1;
	if (ctx_open)
		SystemDestroyWindow(0);
	if (!mgl_open) {
		if (!MiniGLOpen()) {
			fprintf(stderr, "[video] minigl.library 29.1 did not open\n");
			return -1;
		}
		mgl_open = 1;
	}
	if (!TryContext(vid_w, vid_h)) {
		int ok = 0;

		if (vid_full & SYSTEM_FULLSCREEN) {
			if (vid_w != 640 || vid_h != 480)
				ok = TryContext(640, 480);
			if (!ok && (vid_w != 320 || vid_h != 240))
				ok = TryContext(320, 240);
		}
		if (!ok) {
			fprintf(stderr, "[video] minigl.library gave no %s context of %d x %d\n",
				(vid_full & SYSTEM_FULLSCREEN) ? "screen" : "window", vid_w, vid_h);
			return -1;
		}
	}
	ctx_open = 1;
	amiga_gl_generation++;      /* texture objects of the old context are gone */
	ptr_hidden = 0;
	{
		const char *ext = (const char *) glGetString(GL_EXTENSIONS);
		rgl_static = (ext != NULL && strstr(ext, "GL_RGL_static_arrays") != NULL);
		rgl_dynamic = (ext != NULL && strstr(ext, "GL_RGL_dynamic_arrays") != NULL);
		rgl_tag = (ext != NULL && strstr(ext, "GL_RGL_arrays_tag") != NULL);
	}
	if (Amiga_Tune('D'))
		glDisable(GL_DITHER);   /* measuring aid: round instead of dither */
	amiga_gl_no_normalize = Refused(GL_NORMALIZE);
	amiga_gl_no_line_smooth = Refused(GL_LINE_SMOOTH);
	if (amiga_gl_no_normalize || amiga_gl_no_line_smooth)
		fprintf(stderr, "[video] the library refuses%s%s: skipped\n",
			amiga_gl_no_normalize ? " GL_NORMALIZE" : "",
			amiga_gl_no_line_smooth ? " GL_LINE_SMOOTH" : "");
	fprintf(stderr, "[video] %s, %d x %d %s\n", (const char *) glGetString(GL_RENDERER),
		vid_w, vid_h, (vid_full & SYSTEM_FULLSCREEN) ? "screen" : "window");

	/* The library opens its window without IDCMP; it is the input. */
	in_win = (struct Window *) mglGetInputWindowHandle();
	if (in_win == NULL)
		in_win = (struct Window *) mglGetWindowHandle();
	if (in_win != NULL) {
		SetIdcmp();
		ReportMouse(TRUE, in_win);
		/* the right button is GLTron's, not Intuition's menus */
		Forbid();
		in_win->Flags |= WFLG_RMBTRAP;
		Permit();
		if (!(vid_full & SYSTEM_FULLSCREEN))
			SetWindowTitles(in_win, (CONST_STRPTR) "GLTron", (CONST_STRPTR) ~0);
	} else {
		fprintf(stderr, "[video] the GL context has no window: no keyboard input\n");
	}

	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT);
	mglSwitchDisplay();
	return 1;
}

void SystemDestroyWindow(int id)
{
	(void) id;

	if (!ctx_open)
		return;
	if (in_win != NULL)
		ModifyIDCMP(in_win, 0);
	in_win = NULL;
	if (ptr_hidden)
		mglClearPointer();
	ptr_hidden = 0;
	mglDeleteContext();
	ctx_open = 0;
}

void Amiga_VideoShutdown(void)
{
	SystemDestroyWindow(0);
	if (mgl_open) {
		MiniGLClose();
		mgl_open = 0;
	}
	video_initialized = 0;
}

void SystemReshapeFunc(void (*reshape)(int, int))
{
	(void) reshape;
}

static void PutLE32(unsigned char *p, unsigned long v)
{
	p[0] = (unsigned char) v;
	p[1] = (unsigned char) (v >> 8);
	p[2] = (unsigned char) (v >> 16);
	p[3] = (unsigned char) (v >> 24);
}

/* pixels: x * y RGB, bottom row first (glReadPixels) -- BMP's own order */
int SystemWriteBMP(char *filename, int x, int y, unsigned char *pixels)
{
	unsigned char hdr[54];
	unsigned char *row;
	unsigned long pitch, size;
	FILE *f;
	int i, j;

	pitch = ((unsigned long) x * 3 + 3) & ~3UL;
	size = pitch * (unsigned long) y;
	row = malloc(pitch);
	if (row == NULL)
		return -1;
	f = fopen(filename, "wb");
	if (f == NULL) {
		free(row);
		return -1;
	}
	memset(hdr, 0, sizeof(hdr));
	hdr[0] = 'B';
	hdr[1] = 'M';
	PutLE32(hdr + 2, 54 + size);
	PutLE32(hdr + 10, 54);
	PutLE32(hdr + 14, 40);
	PutLE32(hdr + 18, (unsigned long) x);
	PutLE32(hdr + 22, (unsigned long) y);
	hdr[26] = 1;
	hdr[28] = 24;
	PutLE32(hdr + 34, size);
	fwrite(hdr, 1, sizeof(hdr), f);
	memset(row, 0, pitch);
	for (i = 0; i < y; i++) {
		const unsigned char *src = pixels + (unsigned long) i * x * 3;
		for (j = 0; j < x; j++) {
			row[j * 3 + 0] = src[j * 3 + 2];
			row[j * 3 + 1] = src[j * 3 + 1];
			row[j * 3 + 2] = src[j * 3 + 0];
		}
		fwrite(row, 1, pitch, f);
	}
	fclose(f);
	free(row);
	return 0;
}

#ifdef GLTRON_GLCHECK
/* gl_compat.h's check build: the first GL error after each call site, once
 * per site, at most 64 sites */
void Amiga_GLCheck(const char *call, long arg, const char *file, int line)
{
	static const char *seen_file[64];
	static int seen_line[64];
	static int seen;
	GLenum e;
	int i;

	e = glGetError();
	if (e == GL_NO_ERROR)
		return;
	for (i = 0; i < seen; i++)
		if (seen_line[i] == line && seen_file[i] == file)
			return;
	if (seen < 64) {
		seen_file[seen] = file;
		seen_line[seen] = line;
		seen++;
	}
	fprintf(stderr, "[glcheck] 0x%04x after %s(0x%lx) at %s:%d\n", (unsigned) e, call,
		(unsigned long) arg, file, line);
}
#endif
