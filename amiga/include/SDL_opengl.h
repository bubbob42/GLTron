/*
 * SDL_opengl.h -- GLTron for AmigaOS: GL comes from minigl.library.
 *
 * Every gl* call goes through minigl.library's ABI-5 dispatch table
 * (MiniGL 29.1 client SDK), so one binary runs on any minigl.library:
 * RadeonGL on a Radeon 9200/R200, PiStorm3D on a PiStorm's VideoCore.
 * amiga/gl_compat.h adds the handful of GL 1.1 calls the 29.1 ABI lacks.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_SDL_OPENGL_H
#define GLTRON_AMIGA_SDL_OPENGL_H

#include <proto/minigl.h>
#include "gl_compat.h"

#endif /* GLTRON_AMIGA_SDL_OPENGL_H */
