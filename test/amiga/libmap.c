/*
 * libmap.c -- which library or device owns a code address? (read-only)
 *
 * For every library, device and resource in exec's lists: its base and the
 * lowest/highest address its jump table jumps to -- where its code lives.
 * With an address argument (hex), only the modules whose code range holds
 * it. Used to name the "outside" samples of a PC profile (GLTron,
 * 2026-11-11). Reads under Forbid, prints after.
 *
 *   LibMap [hexaddress]       modules whose code range holds it
 *   LibMap hexlow hexhigh     every jump-table entry (library, LVO) that
 *                             jumps into [low, high] -- patched functions
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/libraries.h>
#include <proto/exec.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern struct ExecBase *SysBase;

#define MAXMOD 160

struct Mod {
	char name[40];
	ULONG base, lo, hi;
	int kind;
};

static struct Mod mods[MAXMOD];
static int nmods;

#define MAXHIT 1200
static struct { char name[40]; int lvo; ULONG target; } hits[MAXHIT];
static int nhits;
static ULONG hit_lo, hit_hi;

static void Scan(struct List *list, int kind)
{
	struct Node *n;

	for (n = list->lh_Head; n->ln_Succ != NULL && nmods < MAXMOD; n = n->ln_Succ) {
		struct Library *lib = (struct Library *) n;
		struct Mod *m = &mods[nmods];
		ULONG lo = 0xFFFFFFFFUL, hi = 0;
		int v, nv;

		strncpy(m->name, n->ln_Name ? n->ln_Name : "?", sizeof(m->name) - 1);
		m->base = (ULONG) lib;
		m->kind = kind;
		nv = (kind == 2) ? 0 : lib->lib_NegSize / 6;
		if (nv > 400)
			nv = 400;
		for (v = 1; v <= nv; v++) {
			UBYTE *e = (UBYTE *) lib - v * 6;
			if (e[0] == 0x4E && e[1] == 0xF9) {     /* jmp abs.l */
				ULONG t = ((ULONG) e[2] << 24) | ((ULONG) e[3] << 16) |
					  ((ULONG) e[4] << 8) | e[5];
				if (hit_hi != 0 && t >= hit_lo && t <= hit_hi && nhits < MAXHIT) {
					strncpy(hits[nhits].name, m->name, 39);
					hits[nhits].lvo = -6 * v;
					hits[nhits].target = t;
					nhits++;
				}
				if (t < lo)
					lo = t;
				if (t > hi)
					hi = t;
			}
		}
		m->lo = lo;
		m->hi = hi;
		nmods++;
	}
}

int main(int argc, char *argv[])
{
	ULONG addr = 0;
	int i, want;
	static const char *kinds[] = { "lib", "dev", "res" };

	want = (argc == 2);
	if (want)
		addr = strtoul(argv[1], NULL, 16);
	if (argc == 3) {
		hit_lo = strtoul(argv[1], NULL, 16);
		hit_hi = strtoul(argv[2], NULL, 16);
	}
	Forbid();
	Scan(&SysBase->LibList, 0);
	Scan(&SysBase->DeviceList, 1);
	Scan(&SysBase->ResourceList, 2);
	Permit();
	if (argc == 3) {
		for (i = 0; i < nhits; i++)
			printf("%-32s LVO %5d -> $%08lx\n", hits[i].name, hits[i].lvo,
			       (unsigned long) hits[i].target);
		printf("%d entries jump into $%08lx-$%08lx\n", nhits, (unsigned long) hit_lo,
		       (unsigned long) hit_hi);
		return 0;
	}
	for (i = 0; i < nmods; i++) {
		struct Mod *m = &mods[i];
		if (want && !(m->hi != 0 && addr >= m->lo - 0x10000 && addr <= m->hi + 0x10000))
			continue;
		if (m->hi == 0)
			printf("%s %-32s base $%08lx\n", kinds[m->kind], m->name, (unsigned long) m->base);
		else
			printf("%s %-32s base $%08lx code $%08lx-$%08lx\n", kinds[m->kind], m->name,
			       (unsigned long) m->base, (unsigned long) m->lo, (unsigned long) m->hi);
	}
	return 0;
}
