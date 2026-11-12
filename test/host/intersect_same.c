/* intersect_same.c: host check of segment2_IntersectNonParallel
 * (nebu/base/vector.c, GLTRON_AMIGA: the vec3Cross calls written out).
 *
 * Claim: the written-out version returns the same floats, bit for bit, as
 * GLTron's original (copied below unchanged, with its vec3Cross): the same
 * single-precision operations in the same order, minus products with 1,
 * which are exact.  Random segments from the AI's world (axis rays and
 * diagonals, axis walls, tilted walls, any direction, zero length, values
 * from 1e-6 to the arena's size and beyond) through both, compared with
 * memcmp.  Compiled like ai_prefilter.c, in single precision without fused
 * multiply-adds (the 68060 build uses fsmul/fssub/fsdiv):
 *
 *   cc -std=gnu99 -O0 -ffp-contract=off -DGLTRON_AMIGA -Inebu/include \
 *      test/host/intersect_same.c nebu/base/vector.c -lm -o build/intersect_same
 *   build/intersect_same [cases] [seed]
 */
#include "base/nebu_vector.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* vector.c's, not in nebu_vector.h */
vec2* segment2_IntersectNonParallel(vec2 *pOut, float *t1, float *t2,
												 const segment2 *s1, const segment2 *s2);

/* GLTron 0.70's own, unchanged */
static vec3* orig_vec3Cross(vec3 *pOut, const vec3 *pV1, const vec3 *pV2) {
  vec3 tmp;
  tmp.v[0] = pV1->v[1] * pV2->v[2] - pV1->v[2] * pV2->v[1];
  tmp.v[1] = pV1->v[2] * pV2->v[0] - pV1->v[0] * pV2->v[2];
  tmp.v[2] = pV1->v[0] * pV2->v[1] - pV1->v[1] * pV2->v[0];
  memcpy(pOut, &tmp, sizeof(vec3));
  return pOut;
}

static vec2* orig_IntersectNonParallel(vec2 *pOut, float *t1, float *t2,
												 const segment2 *s1, const segment2 *s2) {
	vec3 v1, v2;
	vec3 tmp1, tmp2;
	vec3 vIntersection;

	// compute the homogenous line coordinates
	tmp1.v[0] = s1->vStart.v[0];
	tmp1.v[1] = s1->vStart.v[1];
	tmp1.v[2] = 1;
	tmp2.v[0] = s1->vStart.v[0] + s1->vDirection.v[0];
	tmp2.v[1] = s1->vStart.v[1] + s1->vDirection.v[1];
	tmp2.v[2] = 1;
	orig_vec3Cross(&v1, &tmp1, &tmp2);

	tmp1.v[0] = s2->vStart.v[0];
	tmp1.v[1] = s2->vStart.v[1];
	tmp1.v[2] = 1;
	tmp2.v[0] = s2->vStart.v[0] + s2->vDirection.v[0];
	tmp2.v[1] = s2->vStart.v[1] + s2->vDirection.v[1];
	tmp2.v[2] = 1;
	orig_vec3Cross(&v2, &tmp1, &tmp2);

	// compute the intersection in homogenous coordinates and
	// project back to 2d
	orig_vec3Cross(&vIntersection, &v1, &v2);
	pOut->v[0] = vIntersection.v[0] / vIntersection.v[2];
	pOut->v[1] = vIntersection.v[1] / vIntersection.v[2];

	// compute t1, t2
	if(fabs(s1->vDirection.v[0]) > fabs(s1->vDirection.v[1]))
		*t1 = (pOut->v[0] - s1->vStart.v[0]) / s1->vDirection.v[0];
	else
		*t1 = (pOut->v[1] - s1->vStart.v[1]) / s1->vDirection.v[1];
	if(fabs(s2->vDirection.v[0]) > fabs(s2->vDirection.v[1]))
		*t2 = (pOut->v[0] - s2->vStart.v[0]) / s2->vDirection.v[0];
	else
		*t2 = (pOut->v[1] - s2->vStart.v[1]) / s2->vDirection.v[1];

	return pOut;
}

static unsigned long long rng_state;

static double urand(void)
{
	rng_state = rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
	return (double)(rng_state >> 11) / 9007199254740992.0;
}

static float any_value(void)
{
	double r = urand();
	double m;
	if(r < 0.05)
		return 0.0f;
	if(r < 0.6)
		m = 720.0 * urand();                       /* the arena */
	else
		m = pow(10, -6 + 9 * urand());             /* 1e-6 .. 1e3 */
	return (float)(urand() < 0.5 ? -m : m);
}

static void random_segment(segment2 *s)
{
	int kind = (int)(urand() * 4);
	s->vStart.v[0] = urand() < 0.8 ? (float)(720.0 * urand()) : any_value();
	s->vStart.v[1] = urand() < 0.8 ? (float)(720.0 * urand()) : any_value();
	switch(kind) {
	case 0: /* along an axis */
		if(urand() < 0.5) {
			s->vDirection.v[0] = any_value();
			s->vDirection.v[1] = 0;
		} else {
			s->vDirection.v[0] = 0;
			s->vDirection.v[1] = any_value();
		}
		break;
	case 1: /* a unit axis or diagonal ray */
	{
		static const float d[8][2] = {
			{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
			{ 0.70710677f, 0.70710677f }, { -0.70710677f, 0.70710677f },
			{ 0.70710677f, -0.70710677f }, { -0.70710677f, -0.70710677f }
		};
		int k = (int)(urand() * 8);
		s->vDirection.v[0] = d[k][0];
		s->vDirection.v[1] = d[k][1];
		break;
	}
	case 2: /* an axis, tilted by rounding or a little more */
		if(urand() < 0.5) {
			s->vDirection.v[0] = any_value();
			s->vDirection.v[1] = (float)((urand() * 2 - 1) * 0.01);
		} else {
			s->vDirection.v[0] = (float)((urand() * 2 - 1) * 0.01);
			s->vDirection.v[1] = any_value();
		}
		break;
	default: /* anything */
		s->vDirection.v[0] = any_value();
		s->vDirection.v[1] = any_value();
		break;
	}
}

int main(int argc, char **argv)
{
	long cases = argc > 1 ? atol(argv[1]) : 20000000L;
	unsigned long long seed = argc > 2 ? strtoull(argv[2], NULL, 0) : 1;
	long n, bad = 0, finite = 0;

	rng_state = seed;
	for(n = 0; n < cases; n++) {
		segment2 s1, s2;
		vec2 pa, pb;
		float ta1, ta2, tb1, tb2;

		random_segment(&s1);
		random_segment(&s2);
		memset(&pa, 0x55, sizeof(pa));
		memset(&pb, 0x55, sizeof(pb));
		ta1 = ta2 = tb1 = tb2 = 0;
		orig_IntersectNonParallel(&pa, &ta1, &ta2, &s1, &s2);
		segment2_IntersectNonParallel(&pb, &tb1, &tb2, &s1, &s2);
		if(isfinite(pa.v[0]) && isfinite(pa.v[1]) && isfinite(ta1) && isfinite(ta2))
			finite++;
		if(memcmp(&pa, &pb, sizeof(pa)) || memcmp(&ta1, &tb1, sizeof(float)) ||
		   memcmp(&ta2, &tb2, sizeof(float))) {
			/* two NaNs of different bit patterns would still count: none
			   expected, the operations are the same */
			bad++;
			if(bad <= 10)
				printf("DIFFERENT: (%.9g %.9g)+(%.9g %.9g) x (%.9g %.9g)+(%.9g %.9g): "
				       "(%.9g %.9g) %.9g %.9g vs (%.9g %.9g) %.9g %.9g\n",
				       s1.vStart.v[0], s1.vStart.v[1], s1.vDirection.v[0], s1.vDirection.v[1],
				       s2.vStart.v[0], s2.vStart.v[1], s2.vDirection.v[0], s2.vDirection.v[1],
				       pa.v[0], pa.v[1], ta1, ta2, pb.v[0], pb.v[1], tb1, tb2);
		}
	}
	printf("%ld cases (%ld all finite): %ld different\n", cases, finite, bad);
	return bad != 0;
}
