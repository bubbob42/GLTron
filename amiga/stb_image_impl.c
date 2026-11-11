/*
 * stb_image_impl.c -- GLTron for AmigaOS: the PNG decoder.
 *
 * stb_image (amiga/thirdparty/stb_image.h, public domain / MIT, commit in
 * stb_image.commit) replaces libpng: PNG only, its own inflate, no zlib.
 * nebu/video/png_texture.c calls it.
 */

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x) ((void)0)
#include "thirdparty/stb_image.h"
