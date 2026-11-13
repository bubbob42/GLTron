/*
 * libgcc64.c -- GLTron for AmigaOS: the 64-bit multiply GCC calls under
 * -m68060, which this toolchain's libgcc lacks (its libgcc.a is empty).
 *
 * The 68060 has no 32x32->64 MULS.L/MULU.L in hardware (68060.library
 * emulates it through a trap), so GCC builds 64-bit products from a call to
 * __muldi3. Only libxmp-lite asks for it (its IT filter and two cold spots;
 * amiga/thirdparty/libxmp-lite). Taken from Doom 64 for AmigaOS's
 * amiga/libgcc64.c (the same author).
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

typedef unsigned long long u64;
typedef unsigned long u32;

u64 __muldi3(u64 a, u64 b);

/* 32x32 -> 64 from four 16x16 products (mulu.w-sized, all in hardware) */
static u64 MulU32(u32 a, u32 b)
{
	u32 al = a & 0xffff, ah = a >> 16, bl = b & 0xffff, bh = b >> 16;
	u32 lo = al * bl, m1 = ah * bl, m2 = al * bh, hi = ah * bh;
	u32 mid = m1 + m2;
	u32 midc = (mid < m1) ? 0x10000UL : 0;
	u32 plo = lo + (mid << 16);
	u32 phi = hi + (mid >> 16) + midc + ((plo < lo) ? 1 : 0);

	return ((u64) phi << 32) | plo;
}

u64 __muldi3(u64 a, u64 b)
{
	u32 alo = (u32) a, ahi = (u32) (a >> 32), blo = (u32) b, bhi = (u32) (b >> 32);
	u64 p = MulU32(alo, blo);

	return p + ((u64) (ahi * blo + alo * bhi) << 32);
}
