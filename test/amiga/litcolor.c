/*
 * litcolor.c -- GLTron for AmigaOS: does minigl.library colour LIT
 * geometry the way GLTron asks for it?
 *
 * On the A4000D (RadeonGL 0.11) GLTron's light cycles and trails came out
 * grey/white instead of the player's colour (2026-11-11). Both are lit:
 * the cycles by glMaterialfv(GL_FRONT, GL_DIFFUSE, colour) with two-sided
 * lighting on, the trails by glColorMaterial(GL_FRONT_AND_BACK,
 * GL_AMBIENT_AND_DIFFUSE) from a GL_UNSIGNED_BYTE colour array. This draws
 * one quad per case, reads its middle back (glReadPixels) and prints what
 * GL's lighting equation gives and what the library drew.
 *
 * Light: GL_LIGHT0 directional, straight at the viewer, diffuse white, no
 * ambient anywhere, no specular. A quad facing the viewer with normal
 * (0,0,1) is lit fully: its colour = the material's diffuse.
 *
 *   LitColor [WINDOW]     (a 320 x 240 screen, or a window)
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include <proto/minigl.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include <stdio.h>
#include <string.h>

#define W 320
#define H 240

static const GLfloat red[4] = { 1, 0, 0, 1 };
static const GLfloat black[4] = { 0, 0, 0, 1 };
static const GLfloat white[4] = { 1, 1, 1, 1 };
static const GLfloat toviewer[4] = { 0, 0, 1, 0 };

/* a 32 x 32 quad at cell (cx, cy), wound counter-clockwise (front) or
 * clockwise (back), normal (0,0,1) */
static GLfloat qv[4 * 3];
static const GLfloat qn[4 * 3] = { 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1 };
static const GLubyte qc[4 * 4] = { 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255 };
static const GLfloat qt[4 * 2] = { 0, 0, 1, 0, 1, 1, 0, 1 };
static const GLushort qi[6] = { 0, 1, 2, 0, 2, 3 };

static void Place(int cell, int front)
{
	float x = 8 + (cell % 6) * 52, y = 8 + (cell / 6) * 52;

	qv[0] = x;      qv[1] = y;      qv[2] = 0;
	if (front) {
		qv[3] = x + 32; qv[4] = y;      qv[5] = 0;
		qv[6] = x + 32; qv[7] = y + 32; qv[8] = 0;
		qv[9] = x;      qv[10] = y + 32; qv[11] = 0;
	} else {
		qv[3] = x;      qv[4] = y + 32; qv[5] = 0;
		qv[6] = x + 32; qv[7] = y + 32; qv[8] = 0;
		qv[9] = x + 32; qv[10] = y;      qv[11] = 0;
	}
}

static void Immediate(void)
{
	int i;

	glBegin(GL_QUADS);
	for (i = 0; i < 4; i++) {
		glNormal3f(qn[i * 3], qn[i * 3 + 1], qn[i * 3 + 2]);
		glVertex3f(qv[i * 3], qv[i * 3 + 1], qv[i * 3 + 2]);
	}
	glEnd();
}

static void Elements(int colours, int texcoords)
{
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_NORMAL_ARRAY);
	glVertexPointer(3, GL_FLOAT, 0, qv);
	glNormalPointer(GL_FLOAT, 0, (GLfloat *) qn);
	if (colours) {
		glEnableClientState(GL_COLOR_ARRAY);
		glColorPointer(4, GL_UNSIGNED_BYTE, 0, (GLubyte *) qc);
	}
	if (texcoords) {
		glEnableClientState(GL_TEXTURE_COORD_ARRAY);
		glTexCoordPointer(2, GL_FLOAT, 0, (GLfloat *) qt);
	}
	glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (GLushort *) qi);
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
}

static void Material(GLenum face, const GLfloat *diffuse)
{
	glMaterialfv(face, GL_AMBIENT, (GLfloat *) black);
	glMaterialfv(face, GL_DIFFUSE, (GLfloat *) diffuse);
	glMaterialfv(face, GL_SPECULAR, (GLfloat *) black);
}

/* the default material: GL's own (ambient 0.2, diffuse 0.8 grey) */
static void DefaultMaterial(void)
{
	static const GLfloat a[4] = { 0.2f, 0.2f, 0.2f, 1 };
	static const GLfloat d[4] = { 0.8f, 0.8f, 0.8f, 1 };

	glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, (GLfloat *) a);
	glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, (GLfloat *) d);
	glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, (GLfloat *) black);
}

struct Case {
	const char *what;
	int r, g, b;            /* expected, 0..255 */
};

static const struct Case cases[] = {
	{ "immediate, GL_FRONT red, one-sided", 255, 0, 0 },
	{ "immediate, GL_FRONT red, two-sided (glLightModelf)", 255, 0, 0 },
	{ "immediate, GL_FRONT red, two-sided (glLightModelfv)", 255, 0, 0 },
	{ "DrawElements, GL_FRONT red, one-sided (GLTron's cycle, no 2-side)", 255, 0, 0 },
	{ "DrawElements, GL_FRONT red, two-sided (GLTron's cycle)", 255, 0, 0 },
	{ "DrawElements, back face, two-sided, back = default: dark", 0, 0, 0 },
	{ "DrawElements, ColorMaterial F+B A+D, ubyte green array, one-sided", 0, 255, 0 },
	{ "DrawElements, ColorMaterial F+B A+D, ubyte green array, two-sided", 0, 255, 0 },
	{ "as above + texture DECAL (alpha 0 texels): the lit colour (GLTron's trail)", 0, 255, 0 },
	{ "control: unlit glColor3f red", 255, 0, 0 },
	{ "GL_CULL_FACE (back), two-sided, GL_FRONT red, front quad", 255, 0, 0 },
	/* lit at the corners (+-2, +-2, -4) from the eye: N.L = 4/sqrt(24) = 0.816 -> 208 */
	{ "perspective, positional light AT THE EYE (GLTron's cycles), red", 208, 0, 0 },
	{ "as above + GL_NORMALIZE + glScalef(0.5) model", 208, 0, 0 },
	{ "GLTron's cycle state: persp, eye light, 2-side, cull, normalize", 208, 0, 0 },
	{ NULL, 0, 0, 0 }
};

/* cells 11..13: a 3D view. The quad sits 4 units in front of the eye at
 * the cell's place; the light at the eye shines straight at it. */
static void Persp(int cell)
{
	float cx = 8 + (cell % 6) * 52 + 16, cy = 8 + (cell / 6) * 52 + 16;

	/* put the cell's centre on the view axis: a frustum shifted so that
	 * window (cx, cy) is its centre, 1 unit = 8 px at distance 4 */
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glFrustum((0 - cx) / 32.0, (W - cx) / 32.0, (0 - cy) / 32.0, (H - cy) / 32.0, 1, 100);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
}

static void EyeLight(void)
{
	static const GLfloat ateye[4] = { 0, 0, 0, 1 };

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	glLightfv(GL_LIGHT0, GL_POSITION, (GLfloat *) ateye);
	glPopMatrix();
}

/* a 4 x 4 quad (32 px) at z = -4, facing the eye, counter-clockwise */
static void PerspQuad(float scale)
{
	float s = 2.0f / scale;

	qv[0] = -s; qv[1] = -s; qv[2] = 0;
	qv[3] = s;  qv[4] = -s; qv[5] = 0;
	qv[6] = s;  qv[7] = s;  qv[8] = 0;
	qv[9] = -s; qv[10] = s; qv[11] = 0;
	glPushMatrix();
	glTranslatef(0, 0, -4);
	glScalef(scale, scale, scale);
	Elements(0, 0);
	glPopMatrix();
}

int main(int argc, char *argv[])
{
	static GLubyte tex[4 * 4 * 4];  /* 4 x 4 RGBA, white, alpha 0 */
	static GLubyte px[3];
	GLuint texid;
	int window, i, fails, d;
	float one = 1.0f;

	window = (argc > 1 && !strcmp(argv[1], "WINDOW"));
	if (!MiniGLOpen()) {
		printf("LitColor: minigl.library 29.1 did not open\n");
		return 20;
	}
	if (window)
		mglChooseWindowMode(GL_TRUE);
	else
		mglChoosePixelDepth(16);
	if (!mglCreateContext(0, 0, W, H)) {
		printf("LitColor: no context\n");
		MiniGLClose();
		return 20;
	}
	printf("GL_RENDERER: %s\nGL_VERSION: %s\n", (char *) glGetString(GL_RENDERER),
	       (char *) glGetString(GL_VERSION));

	for (i = 0; i < 4 * 4; i++) {
		tex[i * 4] = tex[i * 4 + 1] = tex[i * 4 + 2] = 255;
		tex[i * 4 + 3] = 0;
	}
	glGenTextures(1, &texid);
	glBindTexture(GL_TEXTURE_2D, texid);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex);

	glViewport(0, 0, W, H);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, W, 0, H, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glShadeModel(GL_SMOOTH);
	glClearColor(0.0f, 0.0f, 0.5f, 1.0f);   /* a blue that no case gives */
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	glLightModelfv(GL_LIGHT_MODEL_AMBIENT, (GLfloat *) black);
	glLightfv(GL_LIGHT0, GL_POSITION, (GLfloat *) toviewer);
	glLightfv(GL_LIGHT0, GL_AMBIENT, (GLfloat *) black);
	glLightfv(GL_LIGHT0, GL_DIFFUSE, (GLfloat *) white);
	glLightfv(GL_LIGHT0, GL_SPECULAR, (GLfloat *) black);
	glEnable(GL_LIGHT0);
	glEnable(GL_LIGHTING);
	DefaultMaterial();

	/* 0 */
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 0);
	Material(GL_FRONT, red); Place(0, 1); Immediate();
	/* 1 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	Material(GL_FRONT, red); Place(1, 1); Immediate();
	/* 2 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 0);
	glLightModelfv(GL_LIGHT_MODEL_TWO_SIDE, &one);
	Material(GL_FRONT, red); Place(2, 1); Immediate();
	/* 3 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 0);
	Material(GL_FRONT, red); Place(3, 1); Elements(0, 0);
	/* 4 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	Material(GL_FRONT, red); Place(4, 1); Elements(0, 0);
	/* 5 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	Material(GL_FRONT, red); Place(5, 0); Elements(0, 0);
	/* 6 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 0);
	glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glEnable(GL_COLOR_MATERIAL);
	Place(6, 1); Elements(1, 0);
	glDisable(GL_COLOR_MATERIAL);
	/* 7 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glEnable(GL_COLOR_MATERIAL);
	Place(7, 1); Elements(1, 0);
	glDisable(GL_COLOR_MATERIAL);
	/* 8 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glEnable(GL_COLOR_MATERIAL);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, texid);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_DECAL);
	Place(8, 1); Elements(1, 1);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_COLOR_MATERIAL);
	/* 9 */
	glDisable(GL_LIGHTING);
	glColor3f(1, 0, 0);
	Place(9, 1); Immediate();
	/* 10 */
	glEnable(GL_LIGHTING);
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	Material(GL_FRONT, red); Place(10, 1); Elements(0, 0);
	glDisable(GL_CULL_FACE);
	/* 11 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 0);
	Persp(11); EyeLight();
	Material(GL_FRONT, red); PerspQuad(1.0f);
	/* 12 */
	DefaultMaterial();
	Persp(12); EyeLight();
	glEnable(GL_NORMALIZE);
	Material(GL_FRONT, red); PerspQuad(0.5f);
	glDisable(GL_NORMALIZE);
	/* 13 */
	DefaultMaterial();
	glLightModelf(GL_LIGHT_MODEL_TWO_SIDE, 1);
	Persp(13); EyeLight();
	glEnable(GL_NORMALIZE);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glEnable(GL_DEPTH_TEST);
	Material(GL_FRONT, red); PerspQuad(1.0f);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_NORMALIZE);
	glDisable(GL_LIGHTING);

	glFinish();
	fails = 0;
	for (i = 0; cases[i].what != NULL; i++) {
		int x = 8 + (i % 6) * 52 + 16, y = 8 + (i / 6) * 52 + 16, ok;

		memset(px, 0, sizeof(px));
		glReadPixels(x, y, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, px);
		/* 16-bit screens keep 5/6 bits: allow 12 */
		ok = 1;
		d = px[0] - cases[i].r; if (d < -12 || d > 12) ok = 0;
		d = px[1] - cases[i].g; if (d < -12 || d > 12) ok = 0;
		d = px[2] - cases[i].b; if (d < -12 || d > 12) ok = 0;
		if (!ok)
			fails++;
		printf("%-4s %d: %3d %3d %3d (want %3d %3d %3d)  %s\n", ok ? "ok" : "FAIL", i,
		       px[0], px[1], px[2], cases[i].r, cases[i].g, cases[i].b, cases[i].what);
	}
	printf("GL error: 0x%x\n", (unsigned) glGetError());
	mglSwitchDisplay();
	Delay(100);
	glDeleteTextures(1, &texid);
	mglDeleteContext();
	MiniGLClose();
	printf("%d of %d cases wrong\n", fails, i);
	return fails ? 5 : 0;
}
