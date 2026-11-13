/*
 * audio_amiga.c -- GLTron for AmigaOS: the game's sound, through Paula or
 * AHI.
 *
 * Replaces nebu's C++ sound system (the .cpp files in nebu/audio/) and
 * src/audio/sound_glue.cpp with the same behaviour:
 *
 * - each light cycle's engine is a looping voice placed in 3D: louder the
 *   nearer it is to the camera, panned by its angle to the view, pitched by
 *   the Doppler effect; the first player's engine also follows its speed
 *   and the booster;
 * - the recognizer hums in 3D the same way;
 * - a crash is a one-shot sample at full width;
 * - fx volume, and the menu's switches for effects and music.
 *
 * How: a process of its own ("GLTron sound", priority 10) mixes 16-bit
 * stereo at ~22 kHz in buffers of 1,024 frames. Audio > Sound Output picks
 * where they go (settings.soundOutput, -P / -A for one run):
 *
 * - Paula (the default): Frank Wille's Paula driver from the Amiga port of
 *   Quake (snd_paula.c) loops a chip-RAM ring on two channels; the mixer
 *   wakes every 20 ms and writes 8-bit buffers up to two ahead of the play
 *   position (22,168 Hz on PAL, 22,096 on NTSC: the clock over Paula's
 *   period). AHI's own software mixing and conversion cost the A4000D
 *   4.6% of the timedemo (MEASURED 2026-11-12); this way costs only
 *   GLTron's own mix.
 * - AHI: ahi.device (default unit) gets two requests in turn (ahir_Link,
 *   no gap), 16-bit stereo at 22050 Hz. Paula's channels taken by another
 *   program: AHI instead, said once.
 *
 * The game task computes every voice's volume,
 * pan and pitch once a frame (Audio_Idle, floating point) and hands them
 * over as integers under a semaphore; the mixer's inner loop is integer
 * only (16.16 positions, linear interpolation). No FPU in the mixer, and
 * nothing runs in an interrupt.
 *
 * Music: the song (music/, an Impulse Tracker module) is rendered by
 * libxmp-lite (amiga/thirdparty/libxmp-lite, MIT) in the mixer process, a
 * buffer at a time at the output's own rate, nearest-sample (no
 * interpolation: the user's choice, 2026-11-13; Paula plays 8 bits anyway),
 * and added to the effects scaled by the music volume. Audio > Music,
 * Music Volume and Song work as upstream; the song loops. The game task
 * loads a song into a context of its own and swaps it in under music_sem,
 * so the mixer never waits for the file. libxmp's frame step uses the FPU
 * (the mixer's own loops do not).
 *
 * Without either the game runs silent and says so once.
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include "audio/sound_glue.h"
#include "game/game.h"
#include "video/video.h"
#include "video/recognizer.h"
#include "configuration/settings.h"
#include "snd_paula.h"
#include "xmp.h"

#include <exec/types.h>
#include <exec/memory.h>
#include <exec/semaphores.h>
#include <exec/io.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <devices/ahi.h>
#include <proto/exec.h>
#include <devices/timer.h>
#include <proto/timer.h>
#include <proto/dos.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIX_RATE     22050
#define MIX_FRAMES   1024           /* a buffer: 46 ms */
#define MIX_BYTES    (MIX_FRAMES * 4)
#define CRASH_VOICES 4
#define VOL_ONE      256            /* integer volume of 1.0 */

#define USOUND        50.0f         /* nebu's speed of sound */
#define VOL_THRESHOLD 0.1f
#define VOLSCALE_BASE 1000.0f
#define TURNLENGTH    250.0f

/* a sample: 16-bit stereo, big-endian, interleaved */
struct Sample {
	WORD *data;
	ULONG frames;
	ULONG rate;
};

enum { SMP_ENGINE, SMP_CRASH, SMP_RECOGNIZER, SMP_COUNT };

/* what the game hands the mixer, per looping voice */
struct VoiceParm {
	int on;
	LONG lvol, rvol;    /* 0..VOL_ONE */
	ULONG step;         /* 16.16 source frames per output frame */
};

/* the mixer's own state of a voice */
struct Voice {
	ULONG pos;          /* 16.16 */
	int active;
};

static struct Sample samples[SMP_COUNT];

static struct SignalSemaphore parm_sem;
static struct VoiceParm parm_engine[PLAYERS];
static struct VoiceParm parm_rec;
static LONG parm_crash_vol;
static int parm_crash_pending;
static int parm_fx_on;

static struct Voice v_engine[PLAYERS];
static struct Voice v_rec;
static struct Voice v_crash[CRASH_VOICES];

/* game side */
static int audio_ok;            /* the mixer runs */
static int audio_said;          /* "no sound" said once */
static int engine_group;        /* sample_engine->Start/Stop */
static int rec_group;           /* sample_recognizer->Start/Stop */
static int engine_started[PLAYERS];
static float fx_volume = 1.0f;
static float music_volume = 1.0f;

/* the music (MixBuffer renders it): the context swapped under music_sem */
static struct SignalSemaphore music_sem;
static xmp_context music_ctx;           /* NULL: no song */
static ULONG music_rate;                /* the rate its player runs at */
static char *music_name;                /* remembered for a late open */
static int music_play;                  /* Audio_PlayMusic .. Audio_StopMusic */
static LONG parm_music_vol;             /* 0 silent .. VOL_ONE (under parm_sem) */
static WORD *mus_buf;                   /* MIX_FRAMES stereo frames */
static void MusicFree(xmp_context c);
/* test aid GLTronMusicDump=<file>: the first MUS_DUMP_BUFS music buffers
   as rendered (before the volume), written at the end -- compared with the
   same song rendered on the host (tools/music_ref.c) */
#define MUS_DUMP_BUFS 64
static char mus_dump_name[128];
static WORD *mus_dump;
static int mus_dumped;                  /* buffers in mus_dump (the mixer's) */
/* what a music buffer costs the mixer (E-clock ticks), printed at the end */
extern struct Device *TimerBase;        /* system_amiga.c */
static ULONG mus_ticks_sum, mus_ticks_max, mus_bufs, mus_eclock;

/* the mixer process */
static struct Process *mix_proc;
static struct Task *mix_parent;
static BYTE mix_done_sig = -1;
static volatile int mix_opened;     /* 1 = ahi.device open, -1 = failed */
static WORD *mix_buf[2];
static LONG *mix_acc;
static int mix_mute;            /* GLTronTune=V: mix, then send silence */

/* the output: settings.soundOutput 0 Paula, 1 AHI */
#define SOUND_PAULA 0
#define SOUND_AHI   1
#define PAULA_CHUNKS (PAULA_FRAMES / MIX_FRAMES)
#define PAULA_LEAD   2              /* buffers mixed ahead of Paula */
static int mix_want;                /* what the mixer is asked for */
static volatile int mix_out;        /* what it plays through */
static volatile ULONG mix_rate = MIX_RATE;  /* the output's real rate */
static int sound_override = -1;     /* -P / -A: this run only */
static int sound_seen;              /* the setting the mixer was started for */
static int sound_flip;              /* GLTronTune=W done */
extern unsigned long amiga_trail_frame;     /* drawGame's frame count */

/* ------------------------------------------------------------------ */
/* loading a WAV file into a Sample */

static ULONG WavLE32(const UBYTE *p)
{
	return (ULONG) p[0] | ((ULONG) p[1] << 8) | ((ULONG) p[2] << 16) | ((ULONG) p[3] << 24);
}

static UWORD WavLE16(const UBYTE *p)
{
	return (UWORD) (p[0] | (p[1] << 8));
}

static int LoadWav(const char *name, struct Sample *s)
{
	FILE *f;
	UBYTE hdr[12], ck[8], fmt[16];
	ULONG size, n, i;
	UWORD channels = 0, bits = 0;
	ULONG rate = 0;
	UBYTE *raw;
	int have_fmt = 0;

	memset(s, 0, sizeof(*s));
	f = fopen(name, "rb");
	if (f == NULL)
		return 0;
	if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4))
		goto bad;
	for (;;) {
		if (fread(ck, 1, 8, f) != 8)
			goto bad;
		size = WavLE32(ck + 4);
		if (!memcmp(ck, "fmt ", 4)) {
			if (size < 16 || fread(fmt, 1, 16, f) != 16)
				goto bad;
			if (WavLE16(fmt) != 1)             /* PCM only */
				goto bad;
			channels = WavLE16(fmt + 2);
			rate = WavLE32(fmt + 4);
			bits = WavLE16(fmt + 14);
			have_fmt = 1;
			if (size > 16)
				fseek(f, (long) ((size - 16 + 1) & ~1UL), SEEK_CUR);
		} else if (!memcmp(ck, "data", 4)) {
			break;
		} else {
			fseek(f, (long) ((size + 1) & ~1UL), SEEK_CUR);
		}
	}
	if (!have_fmt || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) || rate == 0)
		goto bad;
	raw = AllocVec(size, MEMF_ANY);
	if (raw == NULL)
		goto bad;
	size = fread(raw, 1, size, f);
	fclose(f);
	n = size / (channels * (bits / 8));
	s->data = AllocVec(n * 4 + 8, MEMF_ANY | MEMF_CLEAR);   /* +1 frame for interpolation */
	if (s->data == NULL) {
		FreeVec(raw);
		return 0;
	}
	for (i = 0; i < n; i++) {
		WORD l, r;
		if (bits == 16) {
			const UBYTE *p = raw + i * channels * 2;
			l = (WORD) WavLE16(p);
			r = (channels == 2) ? (WORD) WavLE16(p + 2) : l;
		} else {
			const UBYTE *p = raw + i * channels;
			l = (WORD) ((p[0] - 128) << 8);
			r = (channels == 2) ? (WORD) ((p[1] - 128) << 8) : l;
		}
		s->data[i * 2] = l;
		s->data[i * 2 + 1] = r;
	}
	/* the extra frame repeats the first: looping voices interpolate across
	 * the end */
	s->data[n * 2] = s->data[0];
	s->data[n * 2 + 1] = s->data[1];
	s->frames = n;
	s->rate = rate;
	FreeVec(raw);
	return 1;
bad:
	fclose(f);
	return 0;
}

static void FreeSample(struct Sample *s)
{
	if (s->data != NULL)
		FreeVec(s->data);
	memset(s, 0, sizeof(*s));
}

/* ------------------------------------------------------------------ */
/* the mixer (its own process; integer only) */

/* add one voice into acc (frames x 2 LONGs); returns 0 when a one-shot
 * voice reached its end */
static int MixVoice(LONG *acc, const struct Sample *s, struct Voice *v, LONG lvol, LONG rvol,
		    ULONG step, int loop)
{
	ULONG pos, end, idx, frac;
	const WORD *d;
	LONG a, b;
	int i;

	if (s->data == NULL || s->frames == 0)
		return 0;
	d = s->data;
	pos = v->pos;
	end = s->frames << 16;
	for (i = 0; i < MIX_FRAMES; i++) {
		if (pos >= end) {
			if (!loop) {
				v->pos = 0;
				return 0;
			}
			pos -= end;
			if (pos >= end)
				pos = 0;
		}
		idx = (pos >> 16) * 2;
		frac = (pos >> 8) & 0xFF;
		a = d[idx];
		b = d[idx + 2];
		acc[i * 2] += ((a + (((b - a) * (LONG) frac) >> 8)) * lvol) >> 8;
		a = d[idx + 1];
		b = d[idx + 3];
		acc[i * 2 + 1] += ((a + (((b - a) * (LONG) frac) >> 8)) * rvol) >> 8;
		pos += step;
	}
	v->pos = pos;
	return 1;
}

static void MixBuffer(WORD *out)
{
	struct VoiceParm eng[PLAYERS], rec;
	LONG crash_vol, music_vol;
	int crash_new, fx_on, i;
	ULONG crash_step;
	LONG x;

	ObtainSemaphore(&parm_sem);
	memcpy(eng, parm_engine, sizeof(eng));
	rec = parm_rec;
	crash_vol = parm_crash_vol;
	crash_new = parm_crash_pending;
	parm_crash_pending = 0;
	fx_on = parm_fx_on;
	music_vol = parm_music_vol;
	ReleaseSemaphore(&parm_sem);

	/* new crashes take free voices (the oldest if none is free) */
	for (; crash_new > 0; crash_new--) {
		for (i = 0; i < CRASH_VOICES && v_crash[i].active; i++)
			;
		if (i == CRASH_VOICES)
			i = 0;
		v_crash[i].active = 1;
		v_crash[i].pos = 0;
	}

	/* nothing audible: silence without mixing */
	{
		int any = 0;
		if (fx_on) {
			for (i = 0; i < PLAYERS; i++)
				any |= eng[i].on;
			any |= rec.on;
			for (i = 0; i < CRASH_VOICES; i++)
				any |= v_crash[i].active;
		}
		if (!any && music_vol == 0) {
			for (i = 0; i < CRASH_VOICES; i++)
				v_crash[i].active = 0;
			memset(out, 0, MIX_BYTES);
			return;
		}
	}
	memset(mix_acc, 0, MIX_FRAMES * 2 * sizeof(LONG));

	if (fx_on) {
		for (i = 0; i < PLAYERS; i++)
			if (eng[i].on)
				MixVoice(mix_acc, &samples[SMP_ENGINE], &v_engine[i], eng[i].lvol,
					 eng[i].rvol, eng[i].step, 1);
		if (rec.on)
			MixVoice(mix_acc, &samples[SMP_RECOGNIZER], &v_rec, rec.lvol, rec.rvol,
				 rec.step, 1);
		crash_step = (samples[SMP_CRASH].rate << 16) / mix_rate;
		for (i = 0; i < CRASH_VOICES; i++)
			if (v_crash[i].active)
				v_crash[i].active = MixVoice(mix_acc, &samples[SMP_CRASH], &v_crash[i],
							     crash_vol, crash_vol, crash_step, 0);
	} else {
		for (i = 0; i < CRASH_VOICES; i++)
			v_crash[i].active = 0;
	}

	/* the music: a buffer from libxmp (16-bit stereo, the mixer's rate),
	   scaled and added; the song loops (loop count 0) */
	if (music_vol > 0) {
		ObtainSemaphore(&music_sem);
		struct EClockVal t0, t1;
		ULONG dt;

		if (TimerBase != NULL)
			mus_eclock = ReadEClock(&t0);
		if (music_ctx != NULL && xmp_play_buffer(music_ctx, mus_buf, MIX_BYTES, 0) == 0) {
			for (i = 0; i < MIX_FRAMES * 2; i++)
				mix_acc[i] += ((LONG) mus_buf[i] * music_vol) >> 8;
			if (mus_dump != NULL && mus_dumped < MUS_DUMP_BUFS)
				memcpy(mus_dump + (size_t) mus_dumped++ * MIX_FRAMES * 2, mus_buf, MIX_BYTES);
		}
		ReleaseSemaphore(&music_sem);
		if (TimerBase != NULL) {
			ReadEClock(&t1);
			dt = t1.ev_lo - t0.ev_lo;
			mus_ticks_sum += dt;
			if (dt > mus_ticks_max)
				mus_ticks_max = dt;
			mus_bufs++;
		}
	}

	for (i = 0; i < MIX_FRAMES * 2; i++) {
		x = mix_acc[i];
		if (x > 32767)
			x = 32767;
		else if (x < -32768)
			x = -32768;
		out[i] = (WORD) x;
	}
	/* measuring aid: the whole mix, nothing heard (what mixing costs,
	   without sound in the room) */
	if (mix_mute)
		memset(out, 0, MIX_BYTES);
}

static void SendBuffer(struct AHIRequest *req, WORD *buf, struct AHIRequest *link)
{
	req->ahir_Std.io_Command = CMD_WRITE;
	req->ahir_Std.io_Data = buf;
	req->ahir_Std.io_Length = MIX_BYTES;
	req->ahir_Std.io_Offset = 0;
	req->ahir_Type = AHIST_S16S;
	req->ahir_Frequency = MIX_RATE;
	req->ahir_Volume = 0x10000;
	req->ahir_Position = 0x8000;
	req->ahir_Link = link;
	SendIO((struct IORequest *) req);
}

/* AHI: two requests in turn; returns when told to quit (or if ahi.device
   did not open: mix_opened -1) */
static void AhiLoop(void)
{
	struct MsgPort *port;
	struct AHIRequest *req[2] = { NULL, NULL };
	int opened = 0, sent[2] = { 0, 0 }, cur, quit = 0;
	ULONG sigs;

	port = CreateMsgPort();
	if (port != NULL)
		req[0] = (struct AHIRequest *) CreateIORequest(port, sizeof(struct AHIRequest));
	if (req[0] != NULL) {
		req[0]->ahir_Version = 4;
		if (OpenDevice((CONST_STRPTR) AHINAME, AHI_DEFAULT_UNIT, (struct IORequest *) req[0], 0) == 0)
			opened = 1;
	}
	if (opened) {
		req[1] = (struct AHIRequest *) CreateIORequest(port, sizeof(struct AHIRequest));
		if (req[1] != NULL) {
			CopyMem(req[0], req[1], sizeof(struct AHIRequest));
			req[1]->ahir_Std.io_Message.mn_ReplyPort = port;
		}
	}
	mix_rate = MIX_RATE;
	mix_out = SOUND_AHI;
	mix_opened = (opened && req[1] != NULL) ? 1 : -1;
	Signal(mix_parent, 1UL << mix_done_sig);    /* "started": the answer is in mix_opened */

	if (mix_opened == 1) {
		MixBuffer(mix_buf[0]);
		SendBuffer(req[0], mix_buf[0], NULL);
		sent[0] = 1;
		MixBuffer(mix_buf[1]);
		SendBuffer(req[1], mix_buf[1], req[0]);
		sent[1] = 1;
		cur = 0;
		while (!quit) {
			sigs = Wait((1UL << port->mp_SigBit) | SIGBREAKF_CTRL_C);
			if (sigs & SIGBREAKF_CTRL_C)
				quit = 1;
			while (!quit && CheckIO((struct IORequest *) req[cur])) {
				WaitIO((struct IORequest *) req[cur]);
				MixBuffer(mix_buf[cur]);
				SendBuffer(req[cur], mix_buf[cur], req[cur ^ 1]);
				cur ^= 1;
			}
		}
		for (cur = 0; cur < 2; cur++) {
			if (sent[cur]) {
				if (!CheckIO((struct IORequest *) req[cur]))
					AbortIO((struct IORequest *) req[cur]);
				WaitIO((struct IORequest *) req[cur]);
			}
		}
	}
	if (req[1] != NULL)
		DeleteIORequest((struct IORequest *) req[1]);
	if (opened)
		CloseDevice((struct IORequest *) req[0]);
	if (req[0] != NULL)
		DeleteIORequest((struct IORequest *) req[0]);
	if (port != NULL)
		DeleteMsgPort(port);
}

/* Paula: every 20 ms, the buffers up to PAULA_LEAD ahead of the one Paula
   plays (46 to 93 ms of sound); behind (the mixer starved), it starts again
   one buffer ahead */
static void PaulaLoop(void)
{
	int next = -1, p, d;

	while (!(SetSignal(0, 0) & SIGBREAKF_CTRL_C)) {
		p = (int) (Paula_Position() / MIX_FRAMES);
		d = (next - p) & (PAULA_CHUNKS - 1);
		if (next < 0 || d == 0 || d > PAULA_LEAD + 1)
			next = (p + 1) & (PAULA_CHUNKS - 1);
		while (((next - p) & (PAULA_CHUNKS - 1)) <= PAULA_LEAD) {
			MixBuffer(mix_buf[0]);
			Paula_Store((ULONG) next * MIX_FRAMES, mix_buf[0], MIX_FRAMES);
			next = (next + 1) & (PAULA_CHUNKS - 1);
		}
		Delay(1);
	}
}

static void MixerProc(void)
{
	ULONG rate;

	Amiga_ProfMixerStart();     /* GLTronProfileMixer: this process sampled */
	if (mix_want == SOUND_PAULA && Paula_Open(&rate)) {
		mix_rate = rate;
		mix_out = SOUND_PAULA;
		mix_opened = 1;
		Signal(mix_parent, 1UL << mix_done_sig);    /* "started" */
		PaulaLoop();
		Paula_Close();
	} else {
		AhiLoop();      /* also when Paula's channels are taken */
	}
	Amiga_ProfMixerStop();

	/* gone before the parent runs on: our code is in its seglist */
	Forbid();
	Signal(mix_parent, 1UL << mix_done_sig);
}

/* ------------------------------------------------------------------ */
/* 3D: volume, pan and pitch of a source (nebu's Source3D model) */

struct V3 {
	float x, y, z;
};

static float Dot(struct V3 a, struct V3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static float Len(struct V3 a)
{
	return (float) sqrt(Dot(a, a));
}

static struct V3 Norm(struct V3 a)
{
	float l = Len(a);
	if (l > 0) {
		a.x /= l;
		a.y /= l;
		a.z /= l;
	}
	return a;
}

static struct V3 Cross(struct V3 a, struct V3 b)
{
	struct V3 c;
	c.x = a.y * b.z - a.z * b.y;
	c.y = a.z * b.x - a.x * b.z;
	c.z = a.x * b.y - a.y * b.x;
	return c;
}

struct Listener {
	struct V3 loc, dir, vel;
};

/* d^1.8 (nebu's distance falloff) from a table: libnix's pow() costs
 * ~0.5 ms on a 68060/50 (MEASURED: 1.7% of a frame for five calls).
 * Beyond d = 256 the voice is far below VOL_THRESHOLD (silent past 167). */
#define FALLOFF_MAX 256
static float falloff_tab[FALLOFF_MAX + 1];
static int falloff_ready;

static float Falloff(float d)
{
	int i;
	float f;

	if (!falloff_ready) {
		for (i = 0; i <= FALLOFF_MAX; i++)
			falloff_tab[i] = (float) pow((double) i, 1.8);
		falloff_ready = 1;
	}
	if (d >= FALLOFF_MAX)
		return falloff_tab[FALLOFF_MAX] * 1000.0f;
	i = (int) d;
	f = d - (float) i;
	return falloff_tab[i] + (falloff_tab[i + 1] - falloff_tab[i]) * f;
}

static void Modifiers(const struct Listener *li, struct V3 loc, struct V3 vel,
		      float *pan, float *vol, float *shift)
{
	struct V3 t, dir, left, up, planar;
	float d, along_left, along_dir, cosphi, falloff;

	t.x = loc.x - li->loc.x;
	t.y = loc.y - li->loc.y;
	t.z = loc.z - li->loc.z;
	d = Len(t);
	if (d < 0.1f) {
		*pan = 0;
		*vol = 1;
		*shift = 1;
		return;
	}
	/* the source in the listener's horizontal plane: its angle to the
	 * view decides the pan, its side (left or right) the sign */
	up.x = 0;
	up.y = 0;
	up.z = 1;
	dir = Norm(li->dir);
	left = Norm(Cross(dir, up));
	along_left = Dot(t, left);
	along_dir = Dot(t, dir);
	planar.x = left.x * along_left + dir.x * along_dir;
	planar.y = left.y * along_left + dir.y * along_dir;
	planar.z = left.z * along_left + dir.z * along_dir;
	cosphi = Dot(Norm(planar), dir);
	*pan = 1 - (float) fabs(cosphi);
	if (along_left < 0)
		*pan = -*pan;

	falloff = Falloff(d);
	*vol = (falloff > VOLSCALE_BASE) ? VOLSCALE_BASE / falloff : 1.0f;

	*shift = (USOUND + Dot(li->vel, t) / d) / (USOUND + Dot(vel, t) / d);
	if (*shift < 0.5f)
		*shift = 0.5f;
	if (*shift > 1.5f)
		*shift = 1.5f;
}

/* pan -1 (left) .. 1 (right), vol 0..1, gain = the fx volume */
static void ToParm(struct VoiceParm *p, int on, float pan, float vol, float shift, float gain,
		   const struct Sample *s)
{
	float l, r;

	p->on = on && vol > VOL_THRESHOLD;
	l = vol * (1.0f - pan) / 2.0f * gain;
	r = vol * (1.0f + pan) / 2.0f * gain;
	if (l > 1.0f) l = 1.0f;
	if (r > 1.0f) r = 1.0f;
	p->lvol = (LONG) (l * VOL_ONE);
	p->rvol = (LONG) (r * VOL_ONE);
	if (p->lvol == 0 && p->rvol == 0)
		p->on = 0;      /* would add only zeros */
	p->step = (ULONG) ((float) s->rate / (float) mix_rate * shift * 65536.0f);
}

/* ------------------------------------------------------------------ */
/* GLTron's interface (src/include/audio/sound_glue.h) */

/* AHI is opened only while sound is wanted: with effects and music both off
 * (the menu, or -s) GLTron never touches ahi.device -- a continuous AHI
 * stream of silence ran through every unattended test until 2026-11-11, and
 * the A4000D's network (USB, Deneb PIO) died after four of them (suspected,
 * not proven). Switched on later from the menu, Audio_Idle opens it then and
 * loads the samples Audio_LoadSample remembered. */
static char *sample_names[SMP_COUNT];
static int audio_deferred;

/* the output wanted now: -P / -A for this run, else the setting */
static int SoundWanted(void)
{
	if (sound_override >= 0)
		return sound_override;
	return gSettingsCache.sound_output == SOUND_AHI ? SOUND_AHI : SOUND_PAULA;
}

/* the mixer process on the wanted output (Paula falls back to AHI); 0 if
   neither plays */
static int StartMixer(void)
{
	sound_seen = gSettingsCache.sound_output;
	mix_want = SoundWanted();
	mix_opened = 0;
	SetSignal(0, 1UL << mix_done_sig);
	mix_proc = CreateNewProcTags(NP_Entry, (ULONG) MixerProc,
				     NP_Name, (ULONG) "GLTron sound",
				     NP_Priority, 10,
				     NP_StackSize, 16384,  /* libxmp's frame step */
				     TAG_DONE);
	if (mix_proc == NULL) {
		fprintf(stderr, "[sound] the mixer process did not start: no sound\n");
		return 0;
	}
	Wait(1UL << mix_done_sig);
	if (mix_opened != 1) {
		/* it has ended (or is ending) by itself */
		Wait(1UL << mix_done_sig);
		mix_proc = NULL;
		fprintf(stderr, "[sound] %sahi.device (unit 0) did not open: no sound\n",
			mix_want == SOUND_PAULA ? "Paula's channels taken and " : "");
		return 0;
	}
	if (mix_out == SOUND_PAULA)
		fprintf(stderr, "[sound] Paula, %lu Hz 8-bit stereo (Frank Wille's driver)\n",
			(unsigned long) mix_rate);
	else
		fprintf(stderr, "[sound] %sAHI, %d Hz 16-bit stereo\n",
			mix_want == SOUND_PAULA ? "Paula's channels taken: " : "", MIX_RATE);
	return 1;
}

/* Audio > Sound Output changed: the mixer again on the other output, the
   samples kept */
static void RestartMixer(void)
{
	if (mix_proc != NULL) {
		Signal((struct Task *) mix_proc, SIGBREAKF_CTRL_C);
		Wait(1UL << mix_done_sig);
		mix_proc = NULL;
	}
	if (!StartMixer())
		audio_ok = 0;
}

/* -P / -A (src/input/input.c): the output for this run, not saved */
void Amiga_SoundOutput(int paula)
{
	sound_override = paula ? SOUND_PAULA : SOUND_AHI;
}

static int AudioOpen(void)
{
	if (audio_ok || mix_proc != NULL)
		return audio_ok;
	InitSemaphore(&parm_sem);
	InitSemaphore(&music_sem);
	mix_mute = Amiga_Tune('V');     /* read here, by the game's task */
	mix_buf[0] = AllocVec(MIX_BYTES, MEMF_ANY | MEMF_CLEAR);
	mix_buf[1] = AllocVec(MIX_BYTES, MEMF_ANY | MEMF_CLEAR);
	mix_acc = AllocVec(MIX_FRAMES * 2 * sizeof(LONG), MEMF_ANY);
	mus_buf = AllocVec(MIX_BYTES, MEMF_ANY | MEMF_CLEAR);
	if (GetVar((CONST_STRPTR) "GLTronMusicDump", (STRPTR) mus_dump_name, sizeof(mus_dump_name), 0) > 0)
		mus_dump = AllocVec((ULONG) MUS_DUMP_BUFS * MIX_BYTES, MEMF_ANY | MEMF_CLEAR);
	mix_done_sig = AllocSignal(-1);
	if (mix_buf[0] == NULL || mix_buf[1] == NULL || mix_acc == NULL || mus_buf == NULL
	    || mix_done_sig == -1) {
		fprintf(stderr, "[sound] no memory for the mixer: no sound\n");
		Amiga_AudioShutdown();
		return 0;
	}
	parm_fx_on = 0;     /* the mixer stays quiet until Audio_Start */
	mix_parent = FindTask(NULL);
	if (!StartMixer()) {
		Amiga_AudioShutdown();
		return 0;
	}
	audio_ok = 1;
	return 1;
}

void Audio_Init(void)
{
	if (gSettingsCache.playEffects || gSettingsCache.playMusic) {
		AudioOpen();
	} else {
		audio_deferred = 1;
		fprintf(stderr, "[sound] off: neither Paula nor AHI opened\n");
	}
}

/* sound switched on later: open AHI now, load the remembered samples */
static void AudioOpenLate(void)
{
	int i;

	audio_deferred = 0;
	if (!AudioOpen())
		return;
	for (i = 0; i < SMP_COUNT; i++)
		if (sample_names[i] != NULL)
			Audio_LoadSample(sample_names[i], i);
	if (music_name != NULL)
		Audio_LoadMusic(music_name);
	ObtainSemaphore(&parm_sem);
	parm_fx_on = gSettingsCache.playEffects;
	ReleaseSemaphore(&parm_sem);
}

void Audio_Start(void)
{
	if (!audio_ok)
		return;
	ObtainSemaphore(&parm_sem);
	parm_fx_on = gSettingsCache.playEffects;
	ReleaseSemaphore(&parm_sem);
}

void Audio_Quit(void)
{
	Amiga_AudioShutdown();
}

void Amiga_AudioShutdown(void)
{
	int i;

	if (mix_proc != NULL) {
		Signal((struct Task *) mix_proc, SIGBREAKF_CTRL_C);
		Wait(1UL << mix_done_sig);
		mix_proc = NULL;
	}
	audio_ok = 0;
	if (mix_done_sig != -1) {
		FreeSignal(mix_done_sig);
		mix_done_sig = -1;
	}
	for (i = 0; i < 2; i++) {
		if (mix_buf[i] != NULL)
			FreeVec(mix_buf[i]);
		mix_buf[i] = NULL;
	}
	if (mix_acc != NULL)
		FreeVec(mix_acc);
	mix_acc = NULL;
	/* the mixer has ended: the music needs no lock now */
	MusicFree(music_ctx);
	music_ctx = NULL;
	if (mus_bufs > 0 && mus_eclock > 0)
		fprintf(stderr, "[sound] music: %lu buffers of %d frames, %lu us mean, %lu us max "
			"(a buffer plays %lu us)\n", (unsigned long) mus_bufs, MIX_FRAMES,
			(unsigned long) ((double) mus_ticks_sum / mus_bufs * 1e6 / mus_eclock),
			(unsigned long) ((double) mus_ticks_max * 1e6 / mus_eclock),
			(unsigned long) ((double) MIX_FRAMES * 1e6 / music_rate));
	if (mus_dump != NULL) {
		BPTR fh = Open((CONST_STRPTR) mus_dump_name, MODE_NEWFILE);
		if (fh != 0) {
			Write(fh, mus_dump, (LONG) mus_dumped * MIX_BYTES);
			Close(fh);
			fprintf(stderr, "[sound] %d music buffers (%lu Hz) written to %s\n",
				mus_dumped, (unsigned long) music_rate, mus_dump_name);
		}
		FreeVec(mus_dump);
		mus_dump = NULL;
	}
	if (mus_buf != NULL)
		FreeVec(mus_buf);
	mus_buf = NULL;
	for (i = 0; i < SMP_COUNT; i++) {
		FreeSample(&samples[i]);
		free(sample_names[i]);
		sample_names[i] = NULL;
	}
	audio_deferred = 0;
}

void Audio_LoadSample(char *name, int number)
{
	if (number < 0 || number >= SMP_COUNT) {
		fprintf(stderr, "[error] unknown sample %d: '%s'\n", number, name);
		return;
	}
	if (sample_names[number] == NULL || strcmp(sample_names[number], name) != 0) {
		free(sample_names[number]);
		sample_names[number] = malloc(strlen(name) + 1);
		if (sample_names[number] != NULL)
			strcpy(sample_names[number], name);
	}
	if (!audio_ok)
		return;
	ObtainSemaphore(&parm_sem);     /* the mixer must not read it half-made */
	FreeSample(&samples[number]);
	if (!LoadWav(name, &samples[number]))
		fprintf(stderr, "[sound] can't load %s\n", name);
	ReleaseSemaphore(&parm_sem);
}

void Audio_LoadPlayers(void)
{
	int i;

	for (i = 0; i < PLAYERS; i++)
		engine_started[i] = 0;
	memset(v_engine, 0, sizeof(v_engine));
}

void Audio_EnableEngine(void)
{
	int i;

	for (i = 0; i < game->players; i++)
		if (game->player[i].data->speed > 0)
			Audio_StartEngine(i);
	engine_group = 1;
	rec_group = gSettingsCache.show_recognizer ? 1 : 0;
}

void Audio_DisableEngine(void)
{
	engine_group = 0;
	rec_group = 0;
	if (!audio_ok)
		return;
	ObtainSemaphore(&parm_sem);
	{
		int i;
		for (i = 0; i < PLAYERS; i++)
			parm_engine[i].on = 0;
		parm_rec.on = 0;
	}
	ReleaseSemaphore(&parm_sem);
}

void Audio_StartEngine(int player)
{
	if (player >= 0 && player < PLAYERS)
		engine_started[player] = 1;
}

void Audio_StopEngine(int player)
{
	if (player >= 0 && player < PLAYERS)
		engine_started[player] = 0;
}

void Audio_CrashPlayer(int player)
{
	(void) player;
	if (!audio_ok)
		return;
	ObtainSemaphore(&parm_sem);
	if (parm_crash_pending < CRASH_VOICES)
		parm_crash_pending++;
	ReleaseSemaphore(&parm_sem);
}

void Audio_SetFxVolume(float volume)
{
	fx_volume = volume;
}

void Audio_SetMusicVolume(float volume)
{
	music_volume = volume;
}

/* a song's player started at the mixer's rate, nearest-sample */
static int MusicStart(xmp_context c)
{
	if (xmp_start_player(c, (int) mix_rate, 0) != 0)
		return 0;
	xmp_set_player(c, XMP_PLAYER_INTERP, XMP_INTERP_NEAREST);
	return 1;
}

static void MusicFree(xmp_context c)
{
	if (c == NULL)
		return;
	xmp_end_player(c);
	xmp_free_context(c);    /* releases the module too */
}

/* the mixer restarted on another output (Audio > Sound Output): the player
   again at its rate, from the same pattern position */
static void MusicRate(void)
{
	struct xmp_frame_info fi;

	if (music_ctx == NULL || music_rate == mix_rate)
		return;
	ObtainSemaphore(&music_sem);
	xmp_get_frame_info(music_ctx, &fi);
	xmp_end_player(music_ctx);
	if (MusicStart(music_ctx)) {
		xmp_set_position(music_ctx, fi.pos);
		music_rate = mix_rate;
	}
	ReleaseSemaphore(&music_sem);
}

void Audio_LoadMusic(char *name)
{
	xmp_context c, old;
	struct xmp_module_info mi;

	if (music_name == NULL || strcmp(music_name, name) != 0) {
		char *copy = malloc(strlen(name) + 1);
		if (copy != NULL)
			strcpy(copy, name);
		free(music_name);
		music_name = copy;
		name = copy;
	}
	if (!audio_ok || name == NULL)
		return;
	/* loaded into a context of its own: the mixer keeps playing the old
	   song meanwhile */
	c = xmp_create_context();
	if (c == NULL) {
		fprintf(stderr, "[sound] no memory for the music\n");
		return;
	}
	if (xmp_load_module(c, name) != 0) {
		fprintf(stderr, "[sound] can't load the song %s\n", name);
		xmp_free_context(c);
		return;
	}
	if (!MusicStart(c)) {
		fprintf(stderr, "[sound] can't play the song %s\n", name);
		xmp_free_context(c);
		return;
	}
	xmp_get_module_info(c, &mi);
	fprintf(stderr, "[sound] music: '%s' (%s, %d channels), %lu Hz, no interpolation\n",
		mi.mod->name, mi.mod->type, mi.mod->chn, (unsigned long) mix_rate);
	ObtainSemaphore(&music_sem);
	old = music_ctx;
	music_ctx = c;
	music_rate = mix_rate;
	ReleaseSemaphore(&music_sem);
	MusicFree(old);
}

void Audio_PlayMusic(void)
{
	music_play = 1;
}

void Audio_StopMusic(void)
{
	music_play = 0;
}

/* once a frame from the game: every voice's volume, pan and pitch */
void Audio_Idle(void)
{
	struct VoiceParm eng[PLAYERS], rec;
	struct Listener li;
	float pan, vol, shift, x, y, rec_gain;
	int i;

	if (!audio_ok && audio_deferred
	    && (gSettingsCache.playEffects || gSettingsCache.playMusic))
		AudioOpenLate();
	if (!audio_ok)
		return;
	/* measuring aid GLTronTune=W: the output switched at frame 100, as from
	   the menu (tests the live restart without anybody at the keyboard) */
	if (amiga_trail_frame == 100 && sound_flip == 0 && Amiga_Tune('W')) {
		sound_flip = 1;
		gSettingsCache.sound_output ^= 1;
	}
	if (gSettingsCache.sound_output != sound_seen) {
		sound_override = -1;    /* the menu decides from now on */
		RestartMixer();
		if (!audio_ok)
			return;
		MusicRate();
	}

	memset(eng, 0, sizeof(eng));
	memset(&rec, 0, sizeof(rec));

	/* effects off (menu or -s): nothing to place */
	if (engine_group && gSettingsCache.playEffects) {
		li.loc.x = game->player[0].camera->cam[0];
		li.loc.y = game->player[0].camera->cam[1];
		li.loc.z = game->player[0].camera->cam[2];
		li.dir.x = game->player[0].camera->target[0] - li.loc.x;
		li.dir.y = game->player[0].camera->target[1] - li.loc.y;
		li.dir.z = game->player[0].camera->target[2] - li.loc.z;
		li.vel.x = li.vel.y = li.vel.z = 0;

		for (i = 0; i < PLAYERS && i < game->players; i++) {
			Player *p = game->player + i;
			struct V3 loc, vel;
			float V = p->data->speed;
			int dt = game2->time.current - p->data->turn_time;

			getPositionFromIndex(&x, &y, i);
			loc.x = x;
			loc.y = y;
			loc.z = 0;
			if (dt < TURN_LENGTH) {
				float t = (float) dt / TURNLENGTH;
				vel.x = V * ((1 - t) * dirsX[p->data->last_dir] + t * dirsX[p->data->dir]);
				vel.y = V * ((1 - t) * dirsY[p->data->last_dir] + t * dirsY[p->data->dir]);
			} else {
				vel.x = V * dirsX[p->data->dir];
				vel.y = V * dirsY[p->data->dir];
			}
			vel.z = 0;
			if (i == 0)
				li.vel = vel;
			Modifiers(&li, loc, vel, &pan, &vol, &shift);
			if (i == 0) {
				/* the player's own engine: booster louder, pitch by speed */
				vol *= p->data->boost_enabled ? 1.2f : 1.0f;
				shift *= p->data->speed / getSettingf("speed");
			}
			ToParm(&eng[i], engine_started[i], pan, vol, shift, fx_volume,
			       &samples[SMP_ENGINE]);
		}

		if (rec_group && gSettingsCache.show_recognizer) {
			vec2 rp, rv;
			struct V3 loc, vel;

			getRecognizerPositionVelocity(&rp, &rv);
			loc.x = rp.v[0];
			loc.y = rp.v[1];
			loc.z = 10.0f;
			vel.x = rv.v[0];
			vel.y = rv.v[1];
			vel.z = 0;
			Modifiers(&li, loc, vel, &pan, &vol, &shift);
			rec_gain = (fx_volume > 0.8f) ? fx_volume : fx_volume * 1.25f;
			ToParm(&rec, 1, pan, vol, shift, rec_gain, &samples[SMP_RECOGNIZER]);
		}
	}

	ObtainSemaphore(&parm_sem);
	memcpy(parm_engine, eng, sizeof(eng));
	parm_rec = rec;
	parm_crash_vol = (LONG) (fx_volume * VOL_ONE);
	parm_fx_on = gSettingsCache.playEffects;
	/* the music: while a song plays and Audio > Music is on */
	parm_music_vol = (music_play && gSettingsCache.playMusic && music_ctx != NULL)
		? (LONG) (music_volume * VOL_ONE) : 0;
	ReleaseSemaphore(&parm_sem);
}
