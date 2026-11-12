/*
 * gl_compat.h -- GLTron for AmigaOS: the GL calls GLTron makes that the
 * minigl.library 29.1 ABI does not have.
 *
 * - glColor3d: GLTron's HUD uses it; MiniGL takes floats.
 * - glStencilOp/glStencilFunc/glClearStencil: only reached with the
 *   setting use_stencil on (shadows drawn once per pixel). The Amiga layer
 *   refuses a stencil buffer (SystemCreateWindow returns -1 when asked for
 *   one), and GLTron's own fallback in src/video/video.c then switches
 *   use_stencil off, so these never run; they only have to compile.
 * - glRasterPos2i: named only in a comment-out in graphics_hud.c.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_GL_COMPAT_H
#define GLTRON_AMIGA_GL_COMPAT_H

#define glColor3d(r, g, b) glColor3f((GLfloat)(r), (GLfloat)(g), (GLfloat)(b))

/* aliases the 29.1 SDK's dispatch header does not spell (it has the float
 * entry points they map onto) */
#ifndef glVertex2i
#define glVertex2i(x, y) glVertex2f((GLfloat)(x), (GLfloat)(y))
#endif
#ifndef glLightModeli
#define glLightModeli(pname, param) glLightModelf((pname), (GLfloat)(param))
#endif

/* RadeonGL's own extensions (RadeonGL README "Static arrays"): arrays and
 * 16-bit index lists that never change, known by address. Used only when
 * the extension string names GL_RGL_static_arrays (Amiga_GLStaticArrays). */
#define GL_RGL_STATIC_ARRAYS_HINT  0x52474C01
#define GL_RGL_STATIC_INDICES_HINT 0x52474C02
#define GL_RGL_DYNAMIC_ARRAYS_HINT 0x52474C03
/* GL_RGL_arrays_tag: the mode is a 32-bit tag in the static key -- a
 * program that writes new bytes where it drew static arrays from changes
 * it (RadeonGL 0.11) */
#define GL_RGL_ARRAYS_TAG_HINT     0x52474C04
/* the 29.1 SDK names it GL_TEXTURE_2D_BINDING (0x8069) */
#ifndef GL_TEXTURE_BINDING_2D
#define GL_TEXTURE_BINDING_2D 0x8069
#endif
int Amiga_GLStaticArrays(void);
int Amiga_GLDynamicArrays(void);    /* the library names GL_RGL_dynamic_arrays */
int Amiga_GLArraysTag(void);        /* ... static arrays and GL_RGL_arrays_tag */

/* measuring aid: the variable GLTronTune, letters read once --
 *   T  trails without glLockArraysEXT
 *   M  models without glLockArraysEXT and the static hints
 *   X  GLTron's original explosion code (a matrix push/pop per triangle)
 *   D  glDisable(GL_DITHER) at every new context (round, not dither)
 *   Y  trails without RadeonGL's dynamic arrays hint
 *   H  shadows from the full model arrays (drawModel), not the shadows'
 *      positions-only copy (drawModelShadow, model.c)
 *   V  sound: the mixer mixes every voice, then sends silence (what
 *      mixing costs, nothing heard; audio_amiga.c)
 *   A  the AI's ray tests against every trail segment (no
 *      segment2_RayMisses skip; computer_utilities.c)
 *   W  sound: Paula <-> AHI switched at frame 100, as from Audio > Sound
 *      Output (tests the live restart; audio_amiga.c)
 *   U  shadows untextured (not the black-texture layout RadeonGL 0.11
 *      keeps on the card; model.c drawModelShadow, and the trail shadows'
 *      kept part, trail_render.c)
 *   K  trails drawn whole under the dynamic hint (not their kept part
 *      under the static hint and its tag; trail_geometry.c, trail_render.c)
 *   C  the crash test against every trail segment (no segment2_MoveMisses
 *      skip; event.c crashTestPlayers)
 *   G  a trail's kept part kept on the card only from 64 vertices on (as
 *      0.3), not 16 (TRAIL_KEPT_MIN, trail_render.c)
 *   R  no trails drawn, Z no explosion fragments drawn, S no cycle shadows
 *      drawn (measuring the cost of each; a LOOK change, never for play)
 * (MEASURED 2026-11-11, A4000D, RadeonGL 0.11, 2 rounds: locked trails
 * 2% faster; explosion fragments as locked arrays 8% SLOWER -- removed;
 * low-detail fragments 25% faster. 2026-11-12: fragments as locked arrays
 * under GL_RGL_DYNAMIC_ARRAYS_HINT 11% SLOWER too -- immediate mode stays.
 * 2026-11-12 evening: a material's visible fragments through one UNLOCKED
 * glDrawArrays, which 0.11 draws as immediate mode inside the library,
 * pixel-identical, 7% SLOWER as well (17.59/17.70 s against 16.51/16.36
 * with the same binary) -- removed.
 * 2026-11-12 late, play benchmark: the AI's trail segments in boxes of 8
 * (a box no ray can reach passed over whole: 28% fewer segment tests,
 * same distances) measured NO gain on the 68060 (67.22/67.05 s against
 * 67.32/67.24 without) -- removed; the crash test's prefilter (C) -3.8%.)
 * Amiga_Tune('T') is 1 when the letter is set. */
int Amiga_Tune(int letter);

#ifndef GL_STENCIL_BUFFER_BIT
#define GL_STENCIL_BUFFER_BIT 0x00000400
#endif
#define glStencilOp(fail, zfail, zpass) ((void)0)
#define glStencilFunc(func, ref, mask)  ((void)0)
#define glClearStencil(s)               ((void)0)

/* Capabilities a library refuses with GL_INVALID_ENUM: PiStorm3D 30.0
 * refuses GL_NORMALIZE and GL_LINE_SMOOTH (MEASURED 2026-11-11 with
 * GLTronCheck). video_amiga.c tries both once per context; refused ones are
 * skipped here, so GLTron's checkGLError does not print an error line
 * three times a frame. With a constant argument the test folds away for
 * every other capability. (GLTron's models are not scaled, so GL_NORMALIZE
 * changes nothing; GL_LINE_SMOOTH is only smoothing.) */
extern int amiga_gl_no_normalize;
extern int amiga_gl_no_line_smooth;
#define AMIGA_GL_REFUSED(c) (((c) == GL_NORMALIZE && amiga_gl_no_normalize) || \
                             ((c) == GL_LINE_SMOOTH && amiga_gl_no_line_smooth))
#ifndef GLTRON_GLCHECK
#undef glEnable
#define glEnable(c) do { if (!AMIGA_GL_REFUSED(c)) MGLD_glEnable(c); } while (0)
#undef glDisable
#define glDisable(c) do { if (!AMIGA_GL_REFUSED(c)) MGLD_glDisable(c); } while (0)
#endif

/* GLTRON_GLCHECK (gmake glcheck): every call below reads glGetError right
 * after itself and names the first error at each source line (with its
 * enum argument) -- for finding which call a library refuses. Never inside
 * glBegin/glEnd, where glGetError is itself an error: glEnd checks after. */
#ifdef GLTRON_GLCHECK
void Amiga_GLCheck(const char *call, long arg, const char *file, int line);
#undef glEnable
#define glEnable(a) do { MGLD_glEnable(a); Amiga_GLCheck("glEnable", (long) (a), __FILE__, __LINE__); } while (0)
#undef glDisable
#define glDisable(a) do { MGLD_glDisable(a); Amiga_GLCheck("glDisable", (long) (a), __FILE__, __LINE__); } while (0)
#undef glLightModelf
#define glLightModelf(a,b) do { MGLD_glLightModelf(a,b); Amiga_GLCheck("glLightModelf", (long) (a), __FILE__, __LINE__); } while (0)
#undef glLightModelfv
#define glLightModelfv(a,b) do { MGLD_glLightModelfv(a,b); Amiga_GLCheck("glLightModelfv", (long) (a), __FILE__, __LINE__); } while (0)
#undef glLightfv
#define glLightfv(a,b,c) do { MGLD_glLightfv(a,b,c); Amiga_GLCheck("glLightfv", (long) (b), __FILE__, __LINE__); } while (0)
#undef glMaterialfv
#define glMaterialfv(a,b,c) do { MGLD_glMaterialfv(a,b,c); Amiga_GLCheck("glMaterialfv", (long) (b), __FILE__, __LINE__); } while (0)
#undef glMaterialf
#define glMaterialf(a,b,c) do { MGLD_glMaterialf(a,b,c); Amiga_GLCheck("glMaterialf", (long) (b), __FILE__, __LINE__); } while (0)
#undef glFogi
#define glFogi(a,b) do { MGLD_glFogi(a,b); Amiga_GLCheck("glFogi", (long) (a), __FILE__, __LINE__); } while (0)
#undef glFogfv
#define glFogfv(a,b) do { MGLD_glFogfv(a,b); Amiga_GLCheck("glFogfv", (long) (a), __FILE__, __LINE__); } while (0)
#undef glFogf
#define glFogf(a,b) do { MGLD_glFogf(a,b); Amiga_GLCheck("glFogf", (long) (a), __FILE__, __LINE__); } while (0)
#undef glTexEnvi
#define glTexEnvi(a,b,c) do { MGLD_glTexEnvi(a,b,c); Amiga_GLCheck("glTexEnvi", (long) (c), __FILE__, __LINE__); } while (0)
#undef glTexParameteri
#define glTexParameteri(a,b,c) do { MGLD_glTexParameteri(a,b,c); Amiga_GLCheck("glTexParameteri", (long) (b), __FILE__, __LINE__); } while (0)
#undef glTexParameterf
#define glTexParameterf(a,b,c) do { MGLD_glTexParameterf(a,b,c); Amiga_GLCheck("glTexParameterf", (long) (b), __FILE__, __LINE__); } while (0)
#undef glBlendFunc
#define glBlendFunc(a,b) do { MGLD_glBlendFunc(a,b); Amiga_GLCheck("glBlendFunc", (long) (a), __FILE__, __LINE__); } while (0)
#undef glColorMaterial
#define glColorMaterial(a,b) do { MGLD_glColorMaterial(a,b); Amiga_GLCheck("glColorMaterial", (long) (b), __FILE__, __LINE__); } while (0)
#undef glPolygonMode
#define glPolygonMode(a,b) do { MGLD_glPolygonMode(a,b); Amiga_GLCheck("glPolygonMode", (long) (b), __FILE__, __LINE__); } while (0)
#undef glShadeModel
#define glShadeModel(a) do { MGLD_glShadeModel(a); Amiga_GLCheck("glShadeModel", (long) (a), __FILE__, __LINE__); } while (0)
#undef glDepthMask
#define glDepthMask(a) do { MGLD_glDepthMask(a); Amiga_GLCheck("glDepthMask", (long) (a), __FILE__, __LINE__); } while (0)
#undef glEnableClientState
#define glEnableClientState(a) do { MGLD_glEnableClientState(a); Amiga_GLCheck("glEnableClientState", (long) (a), __FILE__, __LINE__); } while (0)
#undef glDisableClientState
#define glDisableClientState(a) do { MGLD_glDisableClientState(a); Amiga_GLCheck("glDisableClientState", (long) (a), __FILE__, __LINE__); } while (0)
#undef glColorPointer
#define glColorPointer(a,b,c,d) do { MGLD_glColorPointer(a,b,c,d); Amiga_GLCheck("glColorPointer", (long) (b), __FILE__, __LINE__); } while (0)
#undef glTexCoordPointer
#define glTexCoordPointer(a,b,c,d) do { MGLD_glTexCoordPointer(a,b,c,d); Amiga_GLCheck("glTexCoordPointer", (long) (b), __FILE__, __LINE__); } while (0)
#undef glNormalPointer
#define glNormalPointer(a,b,c) do { MGLD_glNormalPointer(a,b,c); Amiga_GLCheck("glNormalPointer", (long) (a), __FILE__, __LINE__); } while (0)
#undef glVertexPointer
#define glVertexPointer(a,b,c,d) do { MGLD_glVertexPointer(a,b,c,d); Amiga_GLCheck("glVertexPointer", (long) (b), __FILE__, __LINE__); } while (0)
#undef glDrawElements
#define glDrawElements(a,b,c,d) do { MGLD_glDrawElements(a,b,c,d); Amiga_GLCheck("glDrawElements", (long) (b), __FILE__, __LINE__); } while (0)
#undef glPolygonOffset
#define glPolygonOffset(a,b) do { MGLD_glPolygonOffset(a,b); Amiga_GLCheck("glPolygonOffset", (long) (0), __FILE__, __LINE__); } while (0)
#undef glPointSize
#define glPointSize(a) do { MGLD_glPointSize(a); Amiga_GLCheck("glPointSize", (long) (0), __FILE__, __LINE__); } while (0)
#undef glCullFace
#define glCullFace(a) do { MGLD_glCullFace(a); Amiga_GLCheck("glCullFace", (long) (a), __FILE__, __LINE__); } while (0)
#undef glPixelStorei
#define glPixelStorei(a,b) do { MGLD_glPixelStorei(a,b); Amiga_GLCheck("glPixelStorei", (long) (a), __FILE__, __LINE__); } while (0)
#undef glMatrixMode
#define glMatrixMode(a) do { MGLD_glMatrixMode(a); Amiga_GLCheck("glMatrixMode", (long) (a), __FILE__, __LINE__); } while (0)
#undef glGetIntegerv
#define glGetIntegerv(a,b) do { MGLD_glGetIntegerv(a,b); Amiga_GLCheck("glGetIntegerv", (long) (a), __FILE__, __LINE__); } while (0)
#undef glGetFloatv
#define glGetFloatv(a,b) do { MGLD_glGetFloatv(a,b); Amiga_GLCheck("glGetFloatv", (long) (a), __FILE__, __LINE__); } while (0)
#undef glTexImage2D
#define glTexImage2D(a,b,c,d,e,f,g,h,i) do { MGLD_glTexImage2D(a,b,c,d,e,f,g,h,i); Amiga_GLCheck("glTexImage2D", (long) (c), __FILE__, __LINE__); } while (0)
#undef glBindTexture
#define glBindTexture(a,b) do { MGLD_glBindTexture(a,b); Amiga_GLCheck("glBindTexture", (long) (b), __FILE__, __LINE__); } while (0)
#undef glGenTextures
#define glGenTextures(a,b) do { MGLD_glGenTextures(a,b); Amiga_GLCheck("glGenTextures", (long) (a), __FILE__, __LINE__); } while (0)
#undef glDeleteTextures
#define glDeleteTextures(a,b) do { MGLD_glDeleteTextures(a,b); Amiga_GLCheck("glDeleteTextures", (long) (a), __FILE__, __LINE__); } while (0)
#undef glLoadMatrixf
#define glLoadMatrixf(a) do { MGLD_glLoadMatrixf(a); Amiga_GLCheck("glLoadMatrixf", (long) (0), __FILE__, __LINE__); } while (0)
#undef glMultMatrixf
#define glMultMatrixf(a) do { MGLD_glMultMatrixf(a); Amiga_GLCheck("glMultMatrixf", (long) (0), __FILE__, __LINE__); } while (0)
#undef glReadPixels
#define glReadPixels(a,b,c,d,e,f,g) do { MGLD_glReadPixels(a,b,c,d,e,f,g); Amiga_GLCheck("glReadPixels", (long) (e), __FILE__, __LINE__); } while (0)
#undef glOrtho
#define glOrtho(a,b,c,d,e,f) do { MGLD_glOrtho(a,b,c,d,e,f); Amiga_GLCheck("glOrtho", (long) (0), __FILE__, __LINE__); } while (0)
#undef glFrustum
#define glFrustum(a,b,c,d,e,f) do { MGLD_glFrustum(a,b,c,d,e,f); Amiga_GLCheck("glFrustum", (long) (0), __FILE__, __LINE__); } while (0)
#undef glViewport
#define glViewport(a,b,c,d) do { MGLD_glViewport(a,b,c,d); Amiga_GLCheck("glViewport", (long) (c), __FILE__, __LINE__); } while (0)
#undef glClear
#define glClear(a) do { MGLD_glClear(a); Amiga_GLCheck("glClear", (long) (a), __FILE__, __LINE__); } while (0)
#undef glClearColor
#define glClearColor(a,b,c,d) do { MGLD_glClearColor(a,b,c,d); Amiga_GLCheck("glClearColor", (long) (0), __FILE__, __LINE__); } while (0)
#undef glLoadIdentity
#define glLoadIdentity() do { MGLD_glLoadIdentity(); Amiga_GLCheck("glLoadIdentity", (long) (0), __FILE__, __LINE__); } while (0)
#undef glPushMatrix
#define glPushMatrix() do { MGLD_glPushMatrix(); Amiga_GLCheck("glPushMatrix", (long) (0), __FILE__, __LINE__); } while (0)
#undef glPopMatrix
#define glPopMatrix() do { MGLD_glPopMatrix(); Amiga_GLCheck("glPopMatrix", (long) (0), __FILE__, __LINE__); } while (0)
#undef glEnd
#define glEnd() do { MGLD_glEnd(); Amiga_GLCheck("glEnd", (long) (0), __FILE__, __LINE__); } while (0)
#undef glHint
#define glHint(a,b) do { MGLD_glHint(a,b); Amiga_GLCheck("glHint", (long) (a), __FILE__, __LINE__); } while (0)
#undef glLockArraysEXT
#define glLockArraysEXT(a,b) do { MGLD_glLockArrays(a,b); Amiga_GLCheck("glLockArraysEXT", (long) (b), __FILE__, __LINE__); } while (0)
#undef glUnlockArraysEXT
#define glUnlockArraysEXT() do { MGLD_glUnlockArrays(); Amiga_GLCheck("glUnlockArraysEXT", 0L, __FILE__, __LINE__); } while (0)
#endif /* GLTRON_GLCHECK */

#endif /* GLTRON_AMIGA_GL_COMPAT_H */
