/* loadscreen.c -- GLTron for AmigaOS: the loading screen.

   The menu's own picture (drawGuiBackground, drawGuiLogo) with a light-cycle
   trail in player 1's orange as the progress bar, drawn after each file the
   start loads (docs/Concept-LoadingScreen-2026-11.md, decided 2026-11-28).

   Each group of files has its share of the bar, MEASURED on an A4000D
   (68060/50, Radeon 9200, 2026-11-28): the textures 1.91 s, the fonts
   3.63 s, the models 3.80 s, the sound effects 1.69 s, the song 2.12 s. So
   the bar moves evenly there; a faster machine only runs through it faster.
   Within a group the loader gives each item its weight (the models: their
   size in bytes; the rest: one each).

   A frame is drawn at most every LS_FRAME_MS (and when the bar is full), so
   the picture costs little of the load. The frames do not count as the
   game's frames: GLTronShot=N still means the game's Nth frame. */

#include "game/gltron.h"
#include "video/loadscreen.h"

#define LS_FRAME_MS 80

#ifndef GL_TEXTURE_BINDING_2D
#define GL_TEXTURE_BINDING_2D 0x8069
#endif

static const float ls_share_ms[LS_GROUPS] = {
  1910.0f, 3630.0f, 3800.0f, 1690.0f, 2120.0f
};

static int ls_active;
static int ls_shown;
static float ls_share[LS_GROUPS];   /* this load's shares, ms */
static float ls_all;                /* their sum */
static float ls_done;               /* ms of the groups already finished */
static int ls_group = -1;           /* the group loading now */
static float ls_total, ls_part;     /* its items' weights: all, loaded */
static unsigned int ls_last;        /* when the last frame was drawn */
static int ls_frames;               /* frames drawn in this load */
static unsigned int ls_draw_ms;     /* the time they took */

static unsigned int lsClock(void)
{
#ifdef GLTRON_AMIGA
  return Amiga_LoadClock();
#else
  return SystemGetElapsedTime();
#endif
}

static float lsProgress(void)
{
  float p;

  if (ls_all <= 0)
    return 0;
  p = ls_done;
  if (ls_group >= 0 && ls_total > 0)
    p += ls_share[ls_group] * (ls_part < ls_total ? ls_part / ls_total : 1.0f);
  p /= ls_all;
  return p > 1.0f ? 1.0f : p;
}

static void lsQuad(float x0, float y0, float x1, float y1)
{
  glVertex2f(x0, y0);
  glVertex2f(x1, y0);
  glVertex2f(x1, y1);
  glVertex2f(x0, y1);
}

/* the trail, in the menu's 512 x 384 units: along the bottom, 40 units in
   from each side, 28 up, 8 high (rasonly: y grows upwards) */
static void lsTrail(float p)
{
  float sx = gScreen->vp_w / 512.0f;
  float sy = gScreen->vp_h / 384.0f;
  float x0 = 40 * sx, x1 = gScreen->vp_w - 40 * sx;
  float yc = 28 * sy, h = 8 * sy;
  float xp = x0 + (x1 - x0) * p;
  float r = 6 * sy;

  glDisable(GL_TEXTURE_2D);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBegin(GL_QUADS);
  /* the track still to go: a faint line */
  glColor4f(1.0f, 1.0f, 1.0f, 0.22f);
  lsQuad(x0, yc - 0.5f * sy, x1, yc + 0.5f * sy);
  if (p > 0) {
    /* the glow around the wall */
    glColor4f(1.0f, 0.55f, 0.14f, 0.25f);
    lsQuad(x0, yc - h, xp, yc + h);
    /* the wall: orange and see-through at its foot, white-hot at its top */
    glColor4f(1.0f, 0.55f, 0.14f, 0.35f);
    glVertex2f(x0, yc - h / 2);
    glVertex2f(xp, yc - h / 2);
    glColor4f(1.0f, 0.96f, 0.84f, 1.0f);
    glVertex2f(xp, yc + h / 2);
    glVertex2f(x0, yc + h / 2);
    /* the head */
    glColor4f(1.0f, 0.82f, 0.60f, 0.45f);
    lsQuad(xp - r, yc - r, xp + r, yc + r);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    lsQuad(xp - 0.4f * r, yc - 0.4f * r, xp + 0.4f * r, yc + 0.4f * r);
  }
  glEnd();
  glDisable(GL_BLEND);
  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

/* GL's own defaults back for everything a loading frame changes, and the
   texture that was bound before it: the time demo starts drawing without a
   menu before it, and its pictures must stay exactly what they were
   without a loading screen */
static void lsDefaults(GLint bound)
{
  glDisable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ZERO);
  glDisable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, (GLuint) bound);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
}

static void lsDraw(void)
{
  unsigned int t0 = lsClock();
  GLint bound = 0;

  /* the texture the loaders bound last stays bound: the game may draw
     with it before binding one of its own */
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
  drawGuiBackground();
  drawGuiLogo();
  lsTrail(lsProgress());
#ifdef GLTRON_AMIGA
  Amiga_SwapLoadingFrame();
#else
  SystemSwapBuffers();
#endif
  lsDefaults(bound);
  ls_last = lsClock();
  ls_draw_ms += ls_last - t0;
  ls_frames++;
}

void loadScreenBegin(int restart, int sound)
{
  int i;

  ls_all = 0;
  for (i = 0; i < LS_GROUPS; i++) {
    ls_share[i] = ls_share_ms[i];
    if (restart && i != LS_TEXTURES && i != LS_FONTS)
      ls_share[i] = 0;
    if (!sound && (i == LS_EFFECTS || i == LS_SONG))
      ls_share[i] = 0;
    ls_all += ls_share[i];
  }
  ls_done = 0;
  ls_group = -1;
  ls_total = ls_part = 0;
  ls_shown = 0;
  ls_frames = 0;
  ls_draw_ms = 0;
  ls_active = 1;
#ifdef GLTRON_AMIGA
  /* test aid: GLTronNoLoadScreen keeps the order but draws no frame */
  if (Amiga_VarSet("GLTronNoLoadScreen"))
    ls_active = 0;
#endif
}

int loadScreenActive(void)
{
  return ls_active;
}

void loadScreenGroup(int group, float total)
{
  if (!ls_active || group < 0 || group >= LS_GROUPS)
    return;
  if (ls_group >= 0)
    ls_done += ls_share[ls_group];
  ls_group = group;
  ls_total = total;
  ls_part = 0;
}

void loadScreenItem(int group, float weight)
{
  float p;

  if (!ls_active || group != ls_group)
    return;
  ls_part += weight;
  if (!ls_shown)
    return;
  p = lsProgress();
  if (p >= 0.999f || lsClock() - ls_last >= LS_FRAME_MS)
    lsDraw();
}

void loadScreenShow(void)
{
  if (!ls_active)
    return;
  ls_shown = 1;
#ifdef GLTRON_AMIGA
  Amiga_LoadTime("loading picture shown");
#endif
  lsDraw();
}

void loadScreenEnd(void)
{
#ifdef GLTRON_AMIGA
  char msg[64];

  sprintf(msg, "loading screen done: %d frames, %u ms drawing them", ls_frames, ls_draw_ms);
  Amiga_LoadTime(msg);
#endif
  ls_active = 0;
  ls_shown = 0;
  ls_group = -1;
}
