/* ai_prefilter.c: host check of segment2_RayMisses (nebu/base/vector.c).
 *
 * Claim: when segment2_RayMisses(ray, wall, tmax, margin) says 1, the AI's
 * own test (segment2_Intersect && t1 > 0 && t1 < tmax && 0 <= t2 <= 1)
 * fails too, so skipping the wall changes nothing.  The real vector.c is
 * compiled on the host in single precision without fused multiply-adds
 * (the 68060 build uses fsmul/fssub/fsdiv: single-precision results), and
 * random plus adversarial walls are thrown at it: short ones, zero length,
 * tilted (a crash leaves a segment slightly off its axis), long and nearly
 * parallel, ends right at the margin.  It also reports the largest error
 * seen: how far beyond the true geometry an accepted hit lay.  And
 * segment2_RaysMayHit (four rays from one point, the AI's) must answer
 * as RayMisses does for each ray.
 *
 *   cc -std=gnu99 -O0 -ffp-contract=off -DGLTRON_AMIGA -Inebu/include \
 *      test/host/ai_prefilter.c nebu/base/vector.c -lm -o build/ai_prefilter
 *   build/ai_prefilter [cases] [seed]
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

int main(int argc, char **argv)
{
	long cases = argc > 1 ? atol(argv[1]) : 20000000L;
	unsigned long long seed = argc > 2 ? strtoull(argv[2], NULL, 0) : 1;
	float gs = 720.0f;
	float R = gs + 1.0f;
	float margin = R * R / 16384.0f;
	long n, skipped = 0, accepted = 0, bad = 0, mask_bad = 0;
	double worst = 0;
	int kind_count[8] = { 0 };

	rng_state = seed;
	printf("margin %.2f units (R %.0f)\n", margin, R);

	for(n = 0; n < cases; n++) {
		segment2 ray, wall;
		vec2 v;
		float t1 = 0, t2 = 0, tmax;
		int d = (int)(urand() * 4), kind, skip, hit, axis;
		float len, ex, ey;
		double a, b, u, w, need;

		/* the ray: the AI's front/left/right (axis) or backleft (diagonal) */
		ray.vStart.v[0] = frange(0, gs);
		ray.vStart.v[1] = frange(0, gs);
		if(urand() < 0.25) {
			int l = (d + 3) % 4;
			ray.vDirection.v[0] = dirsX[l] - dirsX[d];
			ray.vDirection.v[1] = dirsY[l] - dirsY[d];
			vec2Normalize(&ray.vDirection, &ray.vDirection);
		} else {
			ray.vDirection.v[0] = dirsX[d];
			ray.vDirection.v[1] = dirsY[d];
		}
		tmax = urand() < 0.5 ? FLT_MAX : frange(0, gs);

		/* the wall */
		kind = (int)(urand() * 8);
		kind_count[kind]++;
		axis = urand() < 0.5;
		switch(kind) {
		case 0: /* anywhere */
			wall.vStart.v[0] = frange(0, gs);
			wall.vStart.v[1] = frange(0, gs);
			break;
		default: /* near the ray's line or its start, ends near the margin */
		{
			double along = (urand() * 2 - 1) * (kind == 1 ? 60 : gs);
			double across = (urand() < 0.5 ? -1 : 1) *
				(margin + (urand() * 2 - 1) * (kind == 2 ? 0.5 : margin));
			if(kind == 5)
				across = (urand() * 2 - 1) * 3; /* right at the line */
			wall.vStart.v[0] = (float)(ray.vStart.v[0] +
				along * ray.vDirection.v[0] - across * ray.vDirection.v[1]);
			wall.vStart.v[1] = (float)(ray.vStart.v[1] +
				along * ray.vDirection.v[1] + across * ray.vDirection.v[0]);
			break;
		}
		}
		if(wall.vStart.v[0] < 0) wall.vStart.v[0] = 0;
		if(wall.vStart.v[0] > gs) wall.vStart.v[0] = gs;
		if(wall.vStart.v[1] < 0) wall.vStart.v[1] = 0;
		if(wall.vStart.v[1] > gs) wall.vStart.v[1] = gs;

		/* length: zero, tiny, short or long (log-uniform) */
		{
			double r = urand();
			if(r < 0.05) len = 0;
			else if(r < 0.15) len = (float)pow(10, -5 + 4 * urand());
			else len = (float)pow(10, -1 + 3.9 * urand());
			if(urand() < 0.5) len = -len;
		}
		ex = axis ? len : 0;
		ey = axis ? 0 : len;
		/* tilt: a crash sets vDirection = point - start, the point off the
		   axis by its rounding; also the long nearly parallel case */
		if(urand() < 0.3) {
			float tilt = (float)((urand() * 2 - 1) * (urand() < 0.5 ? 0.01 : 1.0));
			if(axis) ey = tilt; else ex = tilt;
		}
		if(wall.vStart.v[0] + ex < 0) ex = -wall.vStart.v[0];
		if(wall.vStart.v[0] + ex > gs) ex = gs - wall.vStart.v[0];
		if(wall.vStart.v[1] + ey < 0) ey = -wall.vStart.v[1];
		if(wall.vStart.v[1] + ey > gs) ey = gs - wall.vStart.v[1];
		wall.vDirection.v[0] = ex;
		wall.vDirection.v[1] = ey;

		if(kind == 6) {
			/* long and nearly parallel to the ray, just past segment2_
			   Intersect's parallel test (|d1 x d2| >= 0.1), crossing the
			   ray's line near one of its ends: the intersection's error
			   grows with 1/sin */
			double L = 10 + 690 * urand(), h = (0.1 + 0.3 * urand()) / L * L;
			double a0 = (urand() * 2 - 1) * 2 * h;
			double along = (urand() * 2 - 1) * gs;
			double sxx = ray.vStart.v[0] + along * ray.vDirection.v[0] -
				a0 * ray.vDirection.v[1];
			double syy = ray.vStart.v[1] + along * ray.vDirection.v[1] +
				a0 * ray.vDirection.v[0];
			wall.vStart.v[0] = (float)sxx;
			wall.vStart.v[1] = (float)syy;
			wall.vDirection.v[0] = (float)(L * ray.vDirection.v[0] -
				h * ray.vDirection.v[1]);
			wall.vDirection.v[1] = (float)(L * ray.vDirection.v[1] +
				h * ray.vDirection.v[0]);
		} else if(kind == 7) {
			/* short (just over the parallel test's 0.1), far from the
			   origin (the products' rounding grows with R^2), crossing the
			   ray's line near an end */
			double L = (0.1 + 0.1 * urand()) * (urand() < 0.5 ? -1 : 1);
			ray.vStart.v[0] = frange(gs - 40, gs);
			ray.vStart.v[1] = frange(gs - 40, gs);
			wall.vStart.v[0] = frange(gs - 60, gs);
			wall.vStart.v[1] = frange(gs - 60, gs);
			if(ray.vDirection.v[0] == 0) {
				wall.vDirection.v[0] = (float)L;
				wall.vDirection.v[1] = 0;
				wall.vStart.v[0] = (float)(ray.vStart.v[0] - L * urand() +
					(urand() * 2 - 1) * 0.05);
			} else {
				wall.vDirection.v[0] = 0;
				wall.vDirection.v[1] = (float)L;
				wall.vStart.v[1] = (float)(ray.vStart.v[1] - L * urand() +
					(urand() * 2 - 1) * 0.05);
			}
		}

		/* segment2_RaysMayHit (the AI's four rays from one point at once)
		   must give RayMisses' answer for each of them */
		{
			segment2 rays[4];
			float best[4], *pbest[4];
			int k, may, l = (d + 3) % 4, r = (d + 1) % 4;
			for(k = 0; k < 4; k++) {
				rays[k].vStart = ray.vStart;
				best[k] = urand() < 0.3 ? FLT_MAX : frange(0, gs);
				pbest[k] = best + k;
			}
			rays[0].vDirection.v[0] = dirsX[d]; rays[0].vDirection.v[1] = dirsY[d];
			rays[1].vDirection.v[0] = dirsX[l]; rays[1].vDirection.v[1] = dirsY[l];
			rays[2].vDirection.v[0] = dirsX[r]; rays[2].vDirection.v[1] = dirsY[r];
			rays[3].vDirection.v[0] = dirsX[l] - dirsX[d];
			rays[3].vDirection.v[1] = dirsY[l] - dirsY[d];
			vec2Normalize(&rays[3].vDirection, &rays[3].vDirection);
			may = segment2_RaysMayHit(rays, 4, &wall, pbest, margin);
			for(k = 0; k < 4; k++)
				if(!(may & (1 << k)) != !!segment2_RayMisses(rays + k, &wall, best[k], margin)) {
					mask_bad++;
					if(mask_bad <= 10)
						printf("RAYSMAYHIT DIFFERS: ray %d\n", k);
				}
		}
		skip = segment2_RayMisses(&ray, &wall, tmax, margin);
		hit = segment2_Intersect(&v, &t1, &t2, &ray, &wall) &&
			t1 > 0 && t1 < tmax && t2 >= 0 && t2 <= 1;
		if(skip) skipped++;
		if(!hit)
			continue;
		accepted++;

		/* how far outside the true geometry the accepted hit lies (exact
		   arithmetic in double on the float inputs) */
		{
			double dx = ray.vDirection.v[0], dy = ray.vDirection.v[1];
			double sx = (double)wall.vStart.v[0] - ray.vStart.v[0];
			double sy = (double)wall.vStart.v[1] - ray.vStart.v[1];
			double exx = sx + wall.vDirection.v[0];
			double eyy = sy + wall.vDirection.v[1];
			a = sy * dx - sx * dy;
			b = eyy * dx - exx * dy;
			u = sx * dx + sy * dy;
			w = exx * dx + eyy * dy;
			need = fmin(a, b);                 /* both to one side */
			if(-fmax(a, b) > need) need = -fmax(a, b);
			if(-fmax(u, w) > need) need = -fmax(u, w);       /* behind */
			if(tmax < FLT_MAX && fmin(u, w) - tmax > need)
				need = fmin(u, w) - tmax;                  /* beyond tmax */
			if(need > worst) {
				worst = need;
				printf("worst so far %.4f: ray (%.6g %.6g)+(%.6g %.6g) wall "
				       "(%.6g %.6g)+(%.6g %.6g) tmax %g t1 %.6g t2 %.6g\n",
				       worst, ray.vStart.v[0], ray.vStart.v[1],
				       ray.vDirection.v[0], ray.vDirection.v[1],
				       wall.vStart.v[0], wall.vStart.v[1],
				       wall.vDirection.v[0], wall.vDirection.v[1],
				       tmax, t1, t2);
			}
		}
		if(skip) {
			bad++;
			if(bad <= 10)
				printf("WRONG SKIP: ray (%.9g %.9g)+(%.9g %.9g) wall (%.9g %.9g)"
				       "+(%.9g %.9g) tmax %g t1 %.9g t2 %.9g\n",
				       ray.vStart.v[0], ray.vStart.v[1],
				       ray.vDirection.v[0], ray.vDirection.v[1],
				       wall.vStart.v[0], wall.vStart.v[1],
				       wall.vDirection.v[0], wall.vDirection.v[1],
				       tmax, t1, t2);
		}
	}
	printf("%ld cases (kinds %d %d %d %d %d %d %d %d): %ld skipped, %ld hits, "
	       "largest error %.4f units, wrong skips %ld\n",
	       cases, kind_count[0], kind_count[1], kind_count[2], kind_count[3],
	       kind_count[4], kind_count[5], kind_count[6], kind_count[7],
	       skipped, accepted, worst, bad);
	printf("segment2_RaysMayHit: %ld answers different from RayMisses\n", mask_bad);
	return bad != 0 || mask_bad != 0;
}
