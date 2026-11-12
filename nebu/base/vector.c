#include "base/nebu_vector.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>

vec4* vec4Add(vec4 *pOut, const vec4 *pV1, const vec4 *pV2) {
  pOut->v[0] = pV1->v[0] + pV2->v[0];
  pOut->v[1] = pV1->v[1] + pV2->v[1];
  pOut->v[2] = pV1->v[2] + pV2->v[2];
  pOut->v[3] = pV1->v[3] + pV2->v[3];
  return pOut;
}

vec4* vec4Sub(vec4 *pOut, const vec4 *pV1, const vec4 *pV2) {
  pOut->v[0] = pV1->v[0] - pV2->v[0];
  pOut->v[1] = pV1->v[1] - pV2->v[1];
  pOut->v[2] = pV1->v[2] - pV2->v[2];
  pOut->v[3] = pV1->v[3] - pV2->v[3];
  return pOut;
}

vec3* vec3Add(vec3 *pOut, const vec3 *pV1, const vec3 *pV2) {
  pOut->v[0] = pV1->v[0] + pV2->v[0];
  pOut->v[1] = pV1->v[1] + pV2->v[1];
  pOut->v[2] = pV1->v[2] + pV2->v[2];
  return pOut;
}

vec3* vec3Sub(vec3 *pOut, const vec3 *pV1, const vec3 *pV2) {
  pOut->v[0] = pV1->v[0] - pV2->v[0];
  pOut->v[1] = pV1->v[1] - pV2->v[1];
  pOut->v[2] = pV1->v[2] - pV2->v[2];
  return pOut;
}

vec3* vec3Cross(vec3 *pOut, const vec3 *pV1, const vec3 *pV2) {
  vec3 tmp;
  tmp.v[0] = pV1->v[1] * pV2->v[2] - pV1->v[2] * pV2->v[1];
  tmp.v[1] = pV1->v[2] * pV2->v[0] - pV1->v[0] * pV2->v[2];
  tmp.v[2] = pV1->v[0] * pV2->v[1] - pV1->v[1] * pV2->v[0];
  memcpy(pOut, &tmp, sizeof(vec3));
  return pOut;
}

float vec3Dot(const vec3 *pV1, const vec3 *pV2) {
  return pV1->v[0] * pV2->v[0] + 
    pV1->v[1] * pV2->v[1] + pV1->v[2] * pV2->v[2];
}

float vec4Dot(const vec4 *pV1, const vec4 *pV2) {
  return 
    pV1->v[0] * pV2->v[0] + pV1->v[1] * pV2->v[1] + 
    pV1->v[2] * pV2->v[2] + pV1->v[3] * pV2->v[3];
}

float vec3Length(const vec3 *pV) {
  return (float) sqrt( pV->v[0] * pV->v[0] + 
	       pV->v[1] * pV->v[1] + pV->v[2] * pV->v[2] );
}

float vec3LengthSqr(const vec3 *pV) {
  return pV->v[0] * pV->v[0] + 
    pV->v[1] * pV->v[1] + pV->v[2] * pV->v[2];
}
    
vec3* vec3Normalize(vec3 *pOut, const vec3 *pV) {
  float fLength = vec3Length(pV);
  if(fLength != 0) {
    pOut->v[0] = pV->v[0] / fLength;
    pOut->v[1] = pV->v[1] / fLength;
    pOut->v[2] = pV->v[2] / fLength;
  }
  return pOut;
}

void vec4Print(const vec4 *v) {
  int i;
  printf("[ ");
  for(i = 0; i < 4; i++) {
    printf("%.3f ", v->v[i]);
  }
  printf(" ]\n");
}

void vec3Print(const vec3 *v) {
  int i;
  printf("[ ");
  for(i = 0; i < 3; i++) {
    printf("%.3f ", v->v[i]);
  }
  printf(" ]\n");
}

vec4* vec4fromVec3(vec4 *pOut, const vec3 *pV) {
  memcpy(pOut, pV, sizeof(vec3));
  pOut->v[3] = 1;
  return pOut;
}

vec3* vec3fromVec4(vec3 *pOut, const vec4 *pV) {
  if(pV->v[3] != 0) {
    pOut->v[0] = pV->v[0] / pV->v[3];
    pOut->v[1] = pV->v[1] / pV->v[3];
    pOut->v[2] = pV->v[2] / pV->v[3];
    return pOut;
  } else {
    memset(pOut, 0, sizeof(vec3));
    return NULL;
  }
}

vec3* vec3Copy(vec3 *pOut, const vec3 *pV) {
	memcpy(pOut, pV, sizeof(vec3));
	return pOut;
}

vec3* vec3Scale(vec3 *pOut, const vec3 *pV, float f) {
	pOut->v[0] = f * pV->v[0];
	pOut->v[1] = f * pV->v[1];
	pOut->v[2] = f * pV->v[2];
	return pOut;
}

unsigned int uintFromVec3(vec3 *pV) {
	return
		( ( (unsigned int)(pV->v[0] * 127.0f + 128.0f) ) << 16 ) +
		( ( (unsigned int)(pV->v[1] * 127.0f + 128.0f) ) << 8 ) +
		( ( (unsigned int)(pV->v[2] * 127.0f + 128.0f) ) << 0 );
}
		
vec3* vec3Zero(vec3 *pV) {
	memset(pV, 0, sizeof(vec3));
	return pV;
}

vec3* vec3TriNormalDirection(vec3* pOut, 
														 const vec3* pV1, 
														 const vec3* pV2, 
														 const vec3 *pV3) {
	vec3 v1, v2;
	vec3Sub(&v1, pV2, pV1);
	vec3Sub(&v2, pV3, pV1);
	vec3Cross(pOut, &v1, &v2);
	return pOut;
}

vec2* vec2Copy(vec2 *pOut, const vec2 *pV) {
	memcpy(pOut, pV, sizeof(vec2));
	return pOut;
}

vec2* vec2_Orthogonal(vec2 *pOut, const vec2 *pV) {
	pOut->v[0] = pV->v[1];
	pOut->v[1] = - pV->v[0];
	return pOut;
}

vec2* vec2Add(vec2 *pOut, const vec2 *pV1, const vec2 *pV2) {
	pOut->v[0] = pV1->v[0] + pV2->v[0];
	pOut->v[1] = pV1->v[1] + pV2->v[1];
	return pOut; 
}

vec2* vec2Sub(vec2 *pOut, const vec2 *pV1, const vec2 *pV2) { 
	pOut->v[0] = pV1->v[0] - pV2->v[0];
	pOut->v[1] = pV1->v[1] - pV2->v[1];
	return pOut; 
}

vec2* vec2Scale(vec2 *pOut, const vec2 *pV, float fScale) { 
	pOut->v[0] = pV->v[0] * fScale;
	pOut->v[1] = pV->v[1] * fScale;
	return pOut; 
}

vec2* vec2Normalize(vec2 *pOut, const vec2 *pV) {
	return vec2Scale(pOut, pV, 1 / vec2Length(pV));
}

float vec2Dot(const vec2 *pV1, const vec2 *pV2) {
	return pV1->v[0] * pV2->v[0] + pV1->v[1] * pV2->v[1];
}

float vec2Length(const vec2 *pV) {
	float fLength2 = (pV->v[0] * pV->v[0] + pV->v[1] * pV->v[1]);
	float l = sqrt(fLength2);
	return l;
}

int segment2_findT(float *t, const segment2 *s, const vec2 *v) {
	float epsilon = 0.001;
	if( fabs(s->vDirection.v[0]) > fabs(s->vDirection.v[1]) ) {
		*t = (v->v[0] - s->vStart.v[0]) / s->vDirection.v[0];
		if( fabs(v->v[1] - (s->vStart.v[1] + *t * s->vDirection.v[1])) >
				epsilon ) {
			return 1;
		}
	} else {
		*t = (v->v[1] - s->vStart.v[1]) / s->vDirection.v[1];
		if( fabs(v->v[0] - (s->vStart.v[0] + *t * s->vDirection.v[0])) >
				epsilon ) {
			return 1;
		}
	}
	return 0;
}

vec2* segment2_IntersectParallel(vec2 *pOut, float *t1, float *t2,
												 const segment2 *s1, const segment2 *s2) {
	// if the lines don't overlap, return NULL
	// else find t2 for t1 == 0
	// if t2 in [0,1] return t2, t1 = 0
	// else find t1 for t2 == 0 and t2 == 1
	// if t1 < 0 return NULL (no intersection)
	// else return the smaller t1 and the corresponding t2

	vec2 v; float t;

	// if the lines don't overlap, return NULL
	// else find t2 for t1 == 0
	vec2Copy(&v, &s1->vStart);
	if(segment2_findT(t2, s2, &v)) {
		// printf("[vector] are not collinear\n");
		return NULL;
	}
	
	// if t2 in [0,1] return t2, t1 = 0
	if(*t2 >= 0 && *t2 <= 1) {
		vec2Copy(pOut, &s1->vStart);
		*t1 = 0;
		return pOut;
	}
	// else find t1 for t2 == 0 and t2 == 1
	vec2Copy(&v, &s2->vStart);
	if(segment2_findT(t1, s1, &v))
		return NULL;
	// if t1 < 0 return NULL (no intersection)
	if(*t1 < 0) return NULL;
	vec2Add(&v, &s2->vStart, &s2->vDirection);
	if(segment2_findT(&t, s1, &v))
		return NULL;
	assert(t >= 0);
	
	if(*t1 > 1 && t > 1)
		return NULL;
	// else return the smaller t1 and the corresponding t2
	if(t < *t1) {
		*t1 = t;
		*t2 = 1;
		vec2Copy(pOut, &v);
	} else {
		*t2 = 0;
		vec2Copy(pOut, &s2->vStart);
	}
	return pOut;
}

vec2* segment2_IntersectNonParallel(vec2 *pOut, float *t1, float *t2,
												 const segment2 *s1, const segment2 *s2) {
	vec3 v1, v2;
	vec3 tmp1, tmp2;
	vec3 vIntersection;
	
#ifdef GLTRON_AMIGA
	/* GLTron for AmigaOS: the three vec3Cross calls written out, and in
	   the two lines the products with the 1s left out: x * 1 is exactly x,
	   so every value below is the same single-precision float as before
	   (test/host/intersect_same.c compares them bit for bit) -- the AI
	   calls this four times per trail segment it cannot rule out */
	{
		float x1 = s1->vStart.v[0], y1 = s1->vStart.v[1];
		float x2 = s1->vStart.v[0] + s1->vDirection.v[0];
		float y2 = s1->vStart.v[1] + s1->vDirection.v[1];
		float x3 = s2->vStart.v[0], y3 = s2->vStart.v[1];
		float x4 = s2->vStart.v[0] + s2->vDirection.v[0];
		float y4 = s2->vStart.v[1] + s2->vDirection.v[1];
		float a0, a1, a2, b0, b1, b2, w;

		/* the lines through them: (x1 y1 1) x (x2 y2 1), (x3 y3 1) x (x4 y4 1) */
		a0 = y1 - y2;
		a1 = x2 - x1;
		a2 = x1 * y2 - y1 * x2;
		b0 = y3 - y4;
		b1 = x4 - x3;
		b2 = x3 * y4 - y3 * x4;
		/* where they meet: a x b, projected back to 2d */
		w = a0 * b1 - a1 * b0;
		pOut->v[0] = (a1 * b2 - a2 * b1) / w;
		pOut->v[1] = (a2 * b0 - a0 * b2) / w;
	}
	(void) v1; (void) v2; (void) tmp1; (void) tmp2; (void) vIntersection;
#else
	// compute the homogenous line coordinates
	tmp1.v[0] = s1->vStart.v[0];
	tmp1.v[1] = s1->vStart.v[1];
	tmp1.v[2] = 1;
	tmp2.v[0] = s1->vStart.v[0] + s1->vDirection.v[0];
	tmp2.v[1] = s1->vStart.v[1] + s1->vDirection.v[1];
	tmp2.v[2] = 1;
	vec3Cross(&v1, &tmp1, &tmp2);

	tmp1.v[0] = s2->vStart.v[0];
	tmp1.v[1] = s2->vStart.v[1];
	tmp1.v[2] = 1;
	tmp2.v[0] = s2->vStart.v[0] + s2->vDirection.v[0];
	tmp2.v[1] = s2->vStart.v[1] + s2->vDirection.v[1];
	tmp2.v[2] = 1;
	vec3Cross(&v2, &tmp1, &tmp2);

	// compute the intersection in homogenous coordinates and
	// project back to 2d
	vec3Cross(&vIntersection, &v1, &v2);
	pOut->v[0] = vIntersection.v[0] / vIntersection.v[2];
	pOut->v[1] = vIntersection.v[1] / vIntersection.v[2];
#endif
	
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

vec2* segment2_Intersect(vec2 *pOut, float *t1, float *t2,
												 const segment2 *s1, const segment2 *s2) {
	// check if s1, s2 are parallel
	vec2 tmp;
	if( fabs(vec2Dot(&s1->vDirection, 
							vec2_Orthogonal(&tmp, & s2->vDirection) )) < 0.1) {
		// printf("[vector] lines are parallel\n");
		pOut = segment2_IntersectParallel(pOut, t1, t2, s1, s2);
		if(!pOut) {
			*t1 = 0;
			*t2 = 0;
		}
	}	else {
		pOut = segment2_IntersectNonParallel(pOut, t1, t2, s1, s2);
	}
	return pOut;
}

float segment2_Length(const segment2 *s) {
	return vec2Length(&s->vDirection);
}

#ifdef GLTRON_AMIGA
/* segment2_RayMisses: 1 when segment2_Intersect(ray, wall) cannot report
   the wall as a hit "t1 > 0 && t1 < tmax && 0 <= t2 <= 1" (the AI's ray
   test; ray->vDirection a unit vector): both of the wall's ends more than
   margin to one side of the ray's line, or both more than margin behind
   its start, or both more than margin beyond tmax along it.
   segment2_Intersect computes in single precision (fsmul on the 68060)
   from homogeneous coordinates; its point is off by at most about
   160 * 2^-24 * R^2 (R the largest coordinate: ~5 units in a 720 arena,
   for a short or nearly parallel wall), so the caller passes a margin
   well above that (test/host/ai_prefilter.c checks the claim). */
int segment2_RayMisses(const segment2 *ray, const segment2 *wall,
											 float tmax, float margin) {
	float dx = ray->vDirection.v[0], dy = ray->vDirection.v[1];
	float sx = wall->vStart.v[0] - ray->vStart.v[0];
	float sy = wall->vStart.v[1] - ray->vStart.v[1];
	float ex = sx + wall->vDirection.v[0];
	float ey = sy + wall->vDirection.v[1];
	float a, b;

	/* across the ray's line */
	a = sy * dx - sx * dy;
	b = ey * dx - ex * dy;
	if((a > margin && b > margin) || (a < -margin && b < -margin))
		return 1;
	/* along it */
	a = sx * dx + sy * dy;
	b = ex * dx + ey * dy;
	if(a < -margin && b < -margin)
		return 1;
	if(a > tmax + margin && b > tmax + margin)
		return 1;
	return 0;
}

/* segment2_RaysMayHit: segment2_RayMisses for n rays (at most 32) that
   start at the same point -- the AI's four -- against one wall: bit k is
   set when ray k may hit it (RayMisses would say 0). The differences to the
   wall's ends are made once; they are the same floats RayMisses makes for
   each ray, so every bit is its answer (test/host/ai_prefilter.c checks).
   tmax[k] points at ray k's nearest hit so far. */
int segment2_RaysMayHit(const segment2 *rays, int n, const segment2 *wall,
												float *const *tmax, float margin) {
	float sx = wall->vStart.v[0] - rays->vStart.v[0];
	float sy = wall->vStart.v[1] - rays->vStart.v[1];
	float ex = sx + wall->vDirection.v[0];
	float ey = sy + wall->vDirection.v[1];
	float a, b, dx, dy, far;
	int k, may = 0;

	for(k = 0; k < n; k++) {
		dx = rays[k].vDirection.v[0];
		dy = rays[k].vDirection.v[1];
		a = sy * dx - sx * dy;
		b = ey * dx - ex * dy;
		if((a > margin && b > margin) || (a < -margin && b < -margin))
			continue;
		a = sx * dx + sy * dy;
		b = ex * dx + ey * dy;
		if(a < -margin && b < -margin)
			continue;
		far = *tmax[k] + margin;
		if(a > far && b > far)
			continue;
		may |= 1 << k;
	}
	return may;
}

/* segment2_MoveBox / segment2_MoveMisses: the crash test's prefilter
   (event.c crashTestPlayers: segment2_Intersect(movement, wall) and
   0 <= t1 <= 1, 0 <= t2 <= 1 is a crash). A wall whose two ends both lie
   more than margin beyond one side of the movement's box cannot be
   reported. The parallel branch reports only walls that touch the movement
   (within findT's 0.001); the other branch computes the meeting point from
   products of coordinates: for GLTron's axis-aligned movements and walls
   it is off by about 3 * 2^-24 * R^2 * (1 / L + 1 / W) (R the largest
   coordinate, L the movement's length, W the wall's: the a2 / a1 and
   b2 / b0 of the two lines). Walls shorter than 1 unit along their axis
   (a crash cuts its segment anywhere) are never skipped, so W >= 1, and
   the caller passes R^2 / 2^18 * (1 / L + 1) + 1, some 20 times that
   (test/host/crash_prefilter.c checks the claim on tilted, short,
   zero-length and boundary walls). MoveBox: the movement's box grown by
   margin into box[0..3] (x0 x1 y0 y1). MoveMisses: 1 when the wall's ends
   both lie outside it on one side; its end is the same float sum
   segment2_Intersect makes. */
void segment2_MoveBox(float *box, const segment2 *movement, float margin) {
	float x1 = movement->vStart.v[0], y1 = movement->vStart.v[1];
	float x2 = x1 + movement->vDirection.v[0];
	float y2 = y1 + movement->vDirection.v[1];

	box[0] = (x1 < x2 ? x1 : x2) - margin;
	box[1] = (x1 < x2 ? x2 : x1) + margin;
	box[2] = (y1 < y2 ? y1 : y2) - margin;
	box[3] = (y1 < y2 ? y2 : y1) + margin;
}

int segment2_MoveMisses(const float *box, const segment2 *wall) {
	float x3 = wall->vStart.v[0], y3 = wall->vStart.v[1];
	float x4 = x3 + wall->vDirection.v[0];
	float y4 = y3 + wall->vDirection.v[1];

	/* a wall under 1 unit along its axis: always tested */
	if(fabsf(wall->vDirection.v[0]) < 1.0f && fabsf(wall->vDirection.v[1]) < 1.0f)
		return 0;
	if((x3 < box[0] && x4 < box[0]) || (x3 > box[1] && x4 > box[1]))
		return 1;
	if((y3 < box[2] && y4 < box[2]) || (y3 > box[3] && y4 > box[3]))
		return 1;
	return 0;
}
#endif
