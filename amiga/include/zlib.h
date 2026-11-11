/*
 * zlib.h -- GLTron for AmigaOS: NOT zlib.
 *
 * GLTron reads its models and materials (src/video/model.c, material.c)
 * through zlib's gzopen/gzgets/gzclose, which read plain files as well as
 * gzip ones. GLTron ships them plain (the .obj and .mtl files in data/), so these
 * three names map onto stdio; a gzip-compressed file would not load.
 * PNG decoding does not need zlib (stb_image has its own inflate).
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_ZLIB_H
#define GLTRON_AMIGA_ZLIB_H

#include <stdio.h>

typedef FILE *gzFile;

#define gzopen(path, mode)    fopen((path), "r")
#define gzgets(f, buf, len)   fgets((buf), (len), (f))
#define gzclose(f)            fclose(f)

#endif /* GLTRON_AMIGA_ZLIB_H */
