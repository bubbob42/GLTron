/* crash_prefilter.c: host check of segment2_MoveMisses (nebu/base/vector.c),
 * the crash test's prefilter (src/game/event.c crashTestPlayers).
 *
 * Claim: when segment2_MoveMisses(box, wall) says 1, box being the
 * movement's box grown by margin = R^2 / 2^18 * (1 / L + 1) + 1
 * (segment2_MoveBox; R the arena size + 1, L the movement's length; walls
 * under 1 unit are never skipped), the crash test itself
 * (segment2_Intersect(movement, wall) && 0 <= t1 <= 1 && 0 <= t2 <= 1)
 * fails too, so skipping the wall changes nothing.  The real vector.c is
 * compiled on the host in single precision without fused multiply-adds (the
 * 68060 build uses fsmul/fssub/fsdiv), and random plus adversarial walls are
 * thrown at it: anywhere, short, zero length, tilted (a crash leaves its
 * segment slightly off its axis), collinear, long and perpendicular, ends
 * right at the margin, movements from 0.01 to 8 units (slow speeds, boost).
 * It reports how far apart the two boxes were at worst while a crash was
 * still reported (the error the margin has to cover).
 *
 *   cc -std=gnu99 -O0 -ffp-contract=off -DGLTRON_AMIGA -Inebu/include \
 *      test/host/crash_prefilter.c nebu/base/vector.c -lm -o build/crash_prefilter
 *   build/crash_prefilter [cases] [seed]
 */
#include "base/nebu_vector.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int dirsX[] = { 0, -1, 0, 1 };
static int dirsY[] = { -1, 0, 1, 0 };

static unsigned long long rng_state;

static double urand(void)
{
	rng_state = rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
	return (double)(rng_state >> 11) / 9007199254740992.0;
}

static float frange(double lo, double hi)
{
	return (float)(lo + (hi - lo) * urand());
}

/* how far apart the movement's exact box and the wall's lie (0: they touch) */
static double gap(const segment2 *m, const segment2 *w)
{
	double mx0 = m->vStart.v[0], mx1 = mx0 + m->vDirection.v[0];
	double my0 = m->vStart.v[1], my1 = my0 + m->vDirection.v[1];
	double wx0 = w->vStart.v[0], wx1 = wx0 + w->vDirection.v[0];
	double wy0 = w->vStart.v[1], wy1 = wy0 + w->vDirection.v[1];
	double t, g = 0;
	if(mx0 > mx1) { t = mx0; mx0 = mx1; mx1 = t; }
	if(my0 > my1) { t = my0; my0 = my1; my1 = t; }
	if(wx0 > wx1) { t = wx0; wx0 = wx1; wx1 = t; }
	if(wy0 > wy1) { t = wy0; wy0 = wy1; wy1 = t; }
	if(wx0 - mx1 > g) g = wx0 - mx1;
	if(mx0 - wx1 > g) g = mx0 - wx1;
	if(wy0 - my1 > g) g = wy0 - my1;
	if(my0 - wy1 > g) g = my0 - wy1;
	return g;
}

int main(int argc, char **argv)
{
	long cases = argc > 1 ? atol(argv[1]) : 20000000L;
	unsigned long long seed = argc > 2 ? strtoull(argv[2], NULL, 0) : 1;
	float gs = 720.0f;
	float R = gs + 1.0f;
	long n, skipped = 0, crashes = 0, bad = 0;
	long kind_count[10] = { 0 }, kind_crash[10] = { 0 };
	double worst = 0, worst_ratio = 0;

	rng_state = seed;
	printf("arena %.0f, margin R^2 / 2^18 * (1 / L + 1) + 1: %.2f units at L 1.7, %.2f at L 0.2, %.2f at L 8\n",
	       gs, R * R / 262144.0f * (1 / 1.7f + 1) + 1.0f, R * R / 262144.0f * (1 / 0.2f + 1) + 1.0f,
	       R * R / 262144.0f * (1 / 8.0f + 1) + 1.0f);

	for(n = 0; n < cases; n++) {
		segment2 mv, wall;
		vec2 v;
		float t1 = 0, t2 = 0, L, margin, box[4], off, len;
		int d = (int)(urand() * 4), wd, kind, skip, crash;
		double g;

		/* the movement: GLTron's, axis-aligned from the bike's position */
		L = urand() < 0.1 ? frange(0.01, 0.2) : frange(0.2, 8.0);
		mv.vStart.v[0] = frange(0, gs);
		mv.vStart.v[1] = frange(0, gs);
		if(urand() < 0.05) {             /* at the arena's edge */
			mv.vStart.v[0] = urand() < 0.5 ? frange(0, 0.5) : frange(gs - 0.5, gs);
		}
		mv.vDirection.v[0] = L * dirsX[d];
		mv.vDirection.v[1] = L * dirsY[d];
		margin = R * R / 262144.0f * (1.0f / L + 1.0f) + 1.0f;
		segment2_MoveBox(box, &mv, margin);

		/* the wall */
		kind = (int)(urand() * 10);
		kind_count[kind]++;
		wd = (int)(urand() * 4);
		len = 0;
		switch(kind) {
		case 0:                           /* anywhere, any length */
			wall.vStart.v[0] = frange(0, gs);
			wall.vStart.v[1] = frange(0, gs);
			len = frange(0, gs);
			break;
		case 1:                           /* short, near */
		case 2:                           /* zero length, near */
		case 3:                           /* tilted, near */
			wall.vStart.v[0] = mv.vStart.v[0] + frange(-margin - 4, margin + 4);
			wall.vStart.v[1] = mv.vStart.v[1] + frange(-margin - 4, margin + 4);
			len = kind == 2 ? 0 : frange(0, 3);
			break;
		case 4:                           /* an end right at the margin, x or y */
		case 5:
			off = margin + frange(-0.5, 0.5);
			wall.vStart.v[0] = mv.vStart.v[0] + (kind == 4 ? (urand() < 0.5 ? -off : off + L) : frange(-2, 2));
			wall.vStart.v[1] = mv.vStart.v[1] + (kind == 5 ? (urand() < 0.5 ? -off : off + L) : frange(-2, 2));
			len = frange(0, 40);
			break;
		case 6:                           /* collinear: on the movement's line */
			wall.vStart.v[0] = mv.vStart.v[0] + (dirsX[d] ? frange(-margin - 4, margin + 4) : frange(-0.002, 0.002));
			wall.vStart.v[1] = mv.vStart.v[1] + (dirsY[d] ? frange(-margin - 4, margin + 4) : frange(-0.002, 0.002));
			wd = urand() < 0.5 ? d : (d + 2) % 4;
			len = frange(0, 20);
			break;
		case 7:                           /* long, perpendicular, crossing near */
			wd = (d + 1 + 2 * (int)(urand() * 2)) % 4;
			wall.vStart.v[0] = mv.vStart.v[0] + frange(-margin - 4, margin + 4);
			wall.vStart.v[1] = mv.vStart.v[1] + frange(-margin - 4, margin + 4);
			wall.vStart.v[0] -= dirsX[wd] * frange(0, gs / 2);
			wall.vStart.v[1] -= dirsY[wd] * frange(0, gs / 2);
			len = frange(0, gs);
			break;
		case 9:                           /* tiny to 1.5 units, perpendicular, maybe tilted, at the margin */
			wd = (d + 1 + 2 * (int)(urand() * 2)) % 4;
			off = margin + frange(-1.5, 0.5);
			wall.vStart.v[0] = mv.vStart.v[0] + (urand() < 0.5 ? (urand() < 0.5 ? -off : off + L * dirsX[d]) : frange(-2, 2));
			wall.vStart.v[1] = mv.vStart.v[1] + (urand() < 0.5 ? (urand() < 0.5 ? -off : off + L * dirsY[d]) : frange(-2, 2));
			len = urand() < 0.5 ? frange(0, 0.1) : frange(0.9, 1.5);
			break;
		default:                          /* near, any length */
			wall.vStart.v[0] = mv.vStart.v[0] + frange(-3 * margin, 3 * margin);
			wall.vStart.v[1] = mv.vStart.v[1] + frange(-3 * margin, 3 * margin);
			len = frange(0, 100);
			break;
		}
		wall.vDirection.v[0] = len * dirsX[wd];
		wall.vDirection.v[1] = len * dirsY[wd];
		if(kind == 3 || (kind == 9 && urand() < 0.5)) {   /* off its axis by a little */
			float tilt = frange(-1e-2, 1e-2) * (urand() < 0.5 ? 1e-4f : 1.0f);
			if(dirsX[wd])
				wall.vDirection.v[1] = tilt;
			else
				wall.vDirection.v[0] = tilt;
		}

		skip = segment2_MoveMisses(box, &wall);
		crash = segment2_Intersect(&v, &t1, &t2, &mv, &wall) != NULL &&
		        t1 >= 0 && t1 <= 1 && t2 >= 0 && t2 <= 1;
		skipped += skip;
		if(crash) {
			crashes++;
			kind_crash[kind]++;
			g = gap(&mv, &wall);
			/* the error the margin covers: walls it may skip (1 unit and up) */
			if(fabsf(wall.vDirection.v[0]) < 1.0f && fabsf(wall.vDirection.v[1]) < 1.0f)
				g = 0;
			if(g > worst)
				worst = g;
			if(g / (margin - 1.0f + 1e-9) > worst_ratio) {
				worst_ratio = g / (margin - 1.0f + 1e-9);
				if(getenv("CRASH_VERBOSE"))
					printf("  worse: ratio %.4f gap %.4f margin %.3f L %.4f kind %d wall len %.4f t1 %g t2 %g\n",
					       worst_ratio, g, margin, L, kind, len, t1, t2);
			}
			if(skip) {
				bad++;
				if(bad <= 10)
					printf("WRONG SKIP: kind %d move (%.4f %.4f)+(%.4f %.4f) wall (%.4f %.4f)+(%.6f %.6f) t1 %g t2 %g margin %.3f\n",
					       kind, mv.vStart.v[0], mv.vStart.v[1], mv.vDirection.v[0], mv.vDirection.v[1],
					       wall.vStart.v[0], wall.vStart.v[1], wall.vDirection.v[0], wall.vDirection.v[1],
					       t1, t2, margin);
			}
		}
	}
	printf("%ld cases: %ld skipped (%.1f%%), %ld crashes, %ld WRONG SKIPS\n",
	       cases, skipped, 100.0 * skipped / cases, crashes, bad);
	for(n = 0; n < 10; n++)
		printf("  kind %ld: %ld cases, %ld crashes\n", n, kind_count[n], kind_crash[n]);
	printf("largest box gap with a crash reported, walls of 1 unit and more: %.6f units (%.4f of the margin's error term)\n",
	       worst, worst_ratio);
	return bad != 0;
}
