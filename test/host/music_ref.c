/* music_ref.c -- the song rendered on the host by the same libxmp-lite as
 * GLTron for AmigaOS (amiga/thirdparty/libxmp-lite), the way its mixer
 * renders it (amiga/audio_amiga.c: nearest-sample, buffers of 1,024 stereo
 * frames, 16-bit), written big-endian like the Amiga's GLTronMusicDump --
 * the two must be the same bytes.
 *
 *   cc -O2 -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC -DLIBXMP_NO_DEPACKERS \
 *      -Iamiga/thirdparty/libxmp-lite/include -Iamiga/thirdparty/libxmp-lite/src \
 *      test/host/music_ref.c amiga/thirdparty/libxmp-lite/src/*.c \
 *      amiga/thirdparty/libxmp-lite/src/loaders/*.c -lm -o build/music_ref
 *   build/music_ref music/song_revenge_of_cats.it <rate> <buffers> <out>
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */
#include <stdio.h>
#include <stdlib.h>
#include "xmp.h"

#define FRAMES 1024

int main(int argc, char **argv)
{
	xmp_context c;
	short buf[FRAMES * 2];
	unsigned char be[FRAMES * 4];
	int rate, n, i, k;
	FILE *f;

	if (argc != 5) {
		fprintf(stderr, "usage: music_ref <module> <rate> <buffers> <out>\n");
		return 2;
	}
	rate = atoi(argv[2]);
	n = atoi(argv[3]);
	c = xmp_create_context();
	if (xmp_load_module(c, argv[1]) != 0 || xmp_start_player(c, rate, 0) != 0) {
		fprintf(stderr, "music_ref: can't play %s\n", argv[1]);
		return 1;
	}
	xmp_set_player(c, XMP_PLAYER_INTERP, XMP_INTERP_NEAREST);
	f = fopen(argv[4], "wb");
	if (f == NULL)
		return 1;
	for (k = 0; k < n; k++) {
		xmp_play_buffer(c, buf, sizeof(buf), 0);
		for (i = 0; i < FRAMES * 2; i++) {
			be[i * 2] = (unsigned char) ((unsigned short) buf[i] >> 8);
			be[i * 2 + 1] = (unsigned char) buf[i];
		}
		fwrite(be, 1, sizeof(be), f);
	}
	fclose(f);
	xmp_end_player(c);
	xmp_free_context(c);
	return 0;
}
