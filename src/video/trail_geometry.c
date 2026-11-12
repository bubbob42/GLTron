#include "video/trail_geometry.h"

#include <math.h>

enum {
	COLOR_TRAIL, COLOR_BRIGHT, COLOR_CYCLE
};

int cmpdir(segment2 *line1, segment2 *line2);
void storeColor(TrailMesh *pMesh, int offset, PlayerVisual *pV, int type);

void float2ubyte(unsigned char* pubColor, float *pfColor) {
	pubColor[0] = (unsigned char)(pfColor[0] * 255.0f);
	pubColor[1] = (unsigned char)(pfColor[1] * 255.0f);
	pubColor[2] = (unsigned char)(pfColor[2] * 255.0f);
	pubColor[3] = (unsigned char)(pfColor[3] * 255.0f);
}
		 
#ifdef GLTRON_AMIGA
/* the buffers of one trail mesh: room for every closed segment the trail
   array can hold (MAX_TRAIL) with four vertices and six indices each -- a
   turn starts new vertices -- plus the live end and the bow. GLTron's own
   1,000 shorts of indices ran out at about 154 segments and wrote past the
   buffer. 0 = no memory (nothing kept). */
static int trailMeshAlloc(TrailMesh *m) {
	memset(m, 0, sizeof(*m));
	m->pVertices = (vec3*) malloc(TRAIL_MESH_VERTICES * sizeof(vec3));
	m->pNormals = (vec3*) malloc(TRAIL_MESH_VERTICES * sizeof(vec3));
	m->pColors = (unsigned char*) malloc(TRAIL_MESH_VERTICES * 4);
	m->pTexCoords = (vec2*) malloc(TRAIL_MESH_VERTICES * sizeof(vec2));
	m->pIndices = (unsigned short*) malloc(TRAIL_MESH_INDICES * sizeof(unsigned short));
	if(m->pVertices == NULL || m->pNormals == NULL || m->pColors == NULL ||
	   m->pTexCoords == NULL || m->pIndices == NULL) {
		free(m->pVertices); free(m->pNormals); free(m->pColors);
		free(m->pTexCoords); free(m->pIndices);
		memset(m, 0, sizeof(*m));
		return 0;
	}
	return 1;
}

int trailMeshScratch(TrailMesh *pMesh) {
	static TrailMesh scratch;
	static int ready;
	if(!ready) {
		if(!trailMeshAlloc(&scratch))
			return 0;
		ready = 1;
	}
	*pMesh = scratch;
	pMesh->iUsed = 0;
	return 1;
}
#endif

#ifdef GLTRON_AMIGA
unsigned long amiga_trail_frame;

static void trailSegments(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh,
													int from, int to, int *pv, int *pi, float *pfTotal);
static void trailEnd(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh,
										 int *pv, int *pi, float fTotalLength);
static int trailClosed(Data *pData);
static void trailCheck(Player *pPlayer, PlayerVisual *pV, TrailMesh *pKept, int nv);

/* One player's trail mesh, kept from frame to frame. The closed segments
   (0 .. trailOffset - 1) never change once a turn has closed them, so they
   stay built and only new ones are added; the live end (the segment the
   cycle draws now, its bright tip) and the bow are built new every frame
   after them. Each closed segment is written by the same code with the
   same values as a whole new build would use (fTotalLength carried on), so
   the bytes are the same. The kept part is checked every frame: the
   segments it was built from (a copy), the trail's height (it sinks after
   a crash) and its colour bytes; any difference -- a new round, a sinking
   trail, other settings -- builds it again under a new tag. */
typedef struct {
	TrailMesh m;
	segment2 *pKept;        /* trails[0 .. nKept - 1] as built */
	int nKept;              /* closed segments kept */
	int vKept, iKept;       /* their vertices and indices */
	float fTotal;           /* fTotalLength after them */
	float fHeight;          /* the trail_height they were built at */
	unsigned char color[4]; /* their colour bytes */
	unsigned long stamp;
	int ready;
} TrailCache;

int trailMeshCached(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh) {
	static TrailCache cache[PLAYERS];
	static unsigned long tag = 0x54524c00UL;   /* "TRL": RadeonGL's arrays
	                                              tag for a kept part */
	int i = (int) (pPlayer - game->player);
	TrailCache *c;

	if(i < 0 || i >= PLAYERS) {
		/* not one of game->player: build it here, no reuse */
		int vOffset = 0, iOffset = 0;
		if(!trailMeshScratch(pMesh))
			return 0;
		trailGeometry(pPlayer, pV, pMesh, &vOffset, &iOffset);
		bowGeometry(pPlayer, pV, pMesh, &vOffset, &iOffset);
		return 1;
	}
	c = &cache[i];
	if(!c->ready) {
		if(!trailMeshAlloc(&c->m))
			return 0;
		c->pKept = (segment2*) malloc(MAX_TRAIL * sizeof(segment2));
		if(c->pKept == NULL) {
			free(c->m.pVertices); free(c->m.pNormals); free(c->m.pColors);
			free(c->m.pTexCoords); free(c->m.pIndices);
			memset(&c->m, 0, sizeof(c->m));
			return 0;
		}
		c->nKept = 0;
		c->vKept = c->iKept = 0;
		c->fTotal = 0;
		c->fHeight = -1;
		c->ready = 1;
		c->stamp = amiga_trail_frame - 1;
	}
	if(c->stamp != amiga_trail_frame) {
		Data *pData = pPlayer->data;
		int to = trailClosed(pData);
		int keep, v, ix;
		float tot;
		unsigned char col[8];
		TrailMesh probe;

		/* the colour bytes storeColor writes for a trail vertex */
		probe.pColors = col;
		storeColor(&probe, 0, pV, COLOR_TRAIL);
		keep = !Amiga_Tune('K') && c->nKept <= to &&
			c->fHeight == pData->trail_height && memcmp(c->color, col, 4) == 0 &&
			memcmp(c->pKept, pData->trails, c->nKept * sizeof(segment2)) == 0;
		if(!keep) {
			c->nKept = 0;
			c->vKept = c->iKept = 0;
			c->fTotal = 0;
			c->fHeight = pData->trail_height;
			memcpy(c->color, col, 4);
			c->m.ulTag = ++tag;
		}
		/* kept as it stood last frame: RadeonGL may keep it too */
		c->m.bKeptStatic = keep && c->nKept > 0;
		if(to > c->nKept) {
			v = c->vKept;
			ix = c->iKept;
			tot = c->fTotal;
			trailSegments(pPlayer, pV, &c->m, c->nKept, to, &v, &ix, &tot);
			memcpy(c->pKept + c->nKept, pData->trails + c->nKept,
						 (to - c->nKept) * sizeof(segment2));
			c->nKept = to;
			c->vKept = v;
			c->iKept = ix;
			c->fTotal = tot;
		}
		c->m.iKept = c->iKept;
		c->m.nKept = c->vKept;
		v = c->vKept;
		ix = c->iKept;
		trailEnd(pPlayer, pV, &c->m, &v, &ix, c->fTotal);
		c->m.iUsed = ix;
		bowGeometry(pPlayer, pV, &c->m, &v, &ix);
		c->stamp = amiga_trail_frame;
		/* GLTronTune=J (a check, slow): the kept mesh against a whole new
		   build of the same trail, byte for byte */
		if(Amiga_Tune('J'))
			trailCheck(pPlayer, pV, &c->m, v);
	}
	*pMesh = c->m;
	return 1;
}

static unsigned long trail_checked, trail_check_bad, trail_kept_static;
static unsigned long trail_kept_sum, trail_kept_max, trail_kept_long, trail_vert_sum;

/* the trail check (GLTronTune=J): the whole trail built into the scratch
   buffers as GLTron did, compared with the kept mesh (nv vertices) */
static void trailCheck(Player *pPlayer, PlayerVisual *pV, TrailMesh *pKept, int nv) {
	TrailMesh m;
	int vOffset = 0, iOffset = 0;

	if(!trailMeshScratch(&m))
		return;
	trailGeometry(pPlayer, pV, &m, &vOffset, &iOffset);
	bowGeometry(pPlayer, pV, &m, &vOffset, &iOffset);
	trail_checked++;
	trail_vert_sum += nv;
	if(pKept->bKeptStatic) {
		trail_kept_static++;
		trail_kept_sum += pKept->nKept;
		if(pKept->nKept > trail_kept_max)
			trail_kept_max = pKept->nKept;
		if(pKept->nKept >= 64)
			trail_kept_long++;
	}
	if(vOffset != nv || m.iUsed != pKept->iUsed ||
	   memcmp(m.pVertices, pKept->pVertices, nv * sizeof(vec3)) != 0 ||
	   memcmp(m.pNormals, pKept->pNormals, nv * sizeof(vec3)) != 0 ||
	   memcmp(m.pTexCoords, pKept->pTexCoords, nv * sizeof(vec2)) != 0 ||
	   memcmp(m.pColors, pKept->pColors, nv * 4) != 0 ||
	   memcmp(m.pIndices, pKept->pIndices, m.iUsed * sizeof(unsigned short)) != 0) {
		trail_check_bad++;
		if(trail_check_bad <= 5)
			fprintf(stderr, "[trail] frame %lu player %d: kept mesh differs\n",
							amiga_trail_frame, (int) (pPlayer - game->player));
	}
}

void Amiga_TrailStats(void) {
	if(trail_checked) {
		fprintf(stderr, "[trail] check: %lu meshes, %lu differ\n",
						trail_checked, trail_check_bad);
		fprintf(stderr, "[trail] %lu vertices a mesh; %lu kept unchanged from the frame "
						"before, %lu kept vertices on average, at most %lu, %lu of them with "
						"64 or more\n", trail_vert_sum / trail_checked, trail_kept_static,
						trail_kept_static ? trail_kept_sum / trail_kept_static : 0,
						trail_kept_max, trail_kept_long);
	}
}
#endif

void storeColor(TrailMesh *pMesh, int offset, PlayerVisual *pV, int type) {
  float color[] = { 0, 0, 0, 1 };
	float white[] = { 1, 1, 1, 1 };

	switch(type) {
	case COLOR_TRAIL:
		if(gSettingsCache.alpha_trails)
			memcpy(color, pV->pColorAlpha, 4 * sizeof(float));
		else
			memcpy(color, pV->pColorAlpha, 3 * sizeof(float));
		break;
	case COLOR_BRIGHT:
		memcpy(color, white, 3 * sizeof(float));
		break;
	case COLOR_CYCLE:
		memcpy(color, pV->pColorDiffuse, 3 * sizeof(float));
		break;
	}
	float2ubyte(pMesh->pColors + 4 * offset, color);
#ifdef GLTRON_AMIGA
	/* the second vertex takes the same bytes: converted once */
	memcpy(pMesh->pColors + 4 * (offset + 1), pMesh->pColors + 4 * offset, 4);
#else
	float2ubyte(pMesh->pColors + 4 * (offset + 1), color);
#endif
}
		
void storeVertex(TrailMesh *pMesh, int offset, 
								 segment2 *s, float t, /* 0: start, 1: end */
								 float fFloor, float fTop, 
								 float fSegLength, float fTotalLength) {
	vec3 *pVertices = pMesh->pVertices + offset;
	vec3 *pNormals = pMesh->pNormals + offset;
	vec2 *pTexCoords = pMesh->pTexCoords + offset;
	vec3 v;
	vec2 uv;
	float fUStart;
#ifdef GLTRON_AMIGA
	/* GLTron for AmigaOS: built once, not on the stack at every call; the
	   copies below are plain assignments (the same bytes as vec3Copy's
	   memcpy, without the calls) -- called for every trail vertex pair */
	static const vec3 pvNormals[] = {
#else
	vec3 pvNormals[] = {
#endif
		{ { 1, 0, 0 } },
		{ { -1, 0, 0 } },
		{ { 0, 1, 0 } },
		{ { 0, -1, 0 } }
	};
	
	
	int iNormal;
	if(s->vDirection.v[0] == 0)
		// iNormal = (line->sx <= line->ex) ? 0 : 1;
		iNormal = 0;
	else
		// iNormal = (line->sy <= line->sy) ? 2 : 3;
		iNormal = 2;

	fUStart = (fTotalLength / DECAL_WIDTH) - floorf(fTotalLength / DECAL_WIDTH);
	
	v.v[0] = s->vStart.v[0] + t * s->vDirection.v[0];
	v.v[1] = s->vStart.v[1] + t * s->vDirection.v[1];
	v.v[2] = fFloor;
	uv.v[0] = fUStart + t * fSegLength / DECAL_WIDTH;

	uv.v[1] = 0;
#ifdef GLTRON_AMIGA
	pVertices[0] = v;
	pNormals[0] = pvNormals[iNormal];
	pTexCoords[0] = uv;
#else
	vec3Copy(pVertices, &v);
	vec3Copy(pNormals, pvNormals + iNormal);
	vec2Copy(pTexCoords, &uv);
#endif
			
	v.v[2] = fTop;
	uv.v[1] = 1;
#ifdef GLTRON_AMIGA
	pVertices[1] = v;
	pNormals[1] = pvNormals[iNormal];
	pTexCoords[1] = uv;
#else
	vec3Copy(pVertices + 1, &v);
	vec3Copy(pNormals + 1, pvNormals + iNormal);
	vec2Copy(pTexCoords + 1, &uv);
#endif
}

void storeIndices(TrailMesh *pMesh, int indexOffset, int vertexOffset) {
	unsigned short ppBase[2][6] = {
		{ 0, 2, 1, 2, 3, 1 },
		{ 0, 1, 2, 1, 3, 2 }
	};
	int i;
	int winding;

	if(pMesh->pVertices[vertexOffset].v[0] ==
		 pMesh->pVertices[vertexOffset + 2].v[0])
		winding = (pMesh->pVertices[vertexOffset].v[1] <= 
							 pMesh->pVertices[vertexOffset + 2].v[1]) ? 0 : 1;
	else
		winding = (pMesh->pVertices[vertexOffset].v[0] < 
							 pMesh->pVertices[vertexOffset + 2].v[0]) ? 1 : 0;
	
	for(i = 0; i < 6; i++) {
		pMesh->pIndices[i + indexOffset] = ppBase[winding][i] + vertexOffset;
	}
}

int cmpdir(segment2 *s1, segment2 *s2) {
	if((s1->vDirection.v[0] == 0 && s2->vDirection.v[0] == 0) ||
		 (s1->vDirection.v[1] == 0 && s2->vDirection.v[1] == 0))
		return 0;
	return 1;
}

#ifdef GLTRON_AMIGA
/* the closed segments the mesh can hold: the trail array's (MAX_TRAIL;
   trailOffset itself is never bounded upstream) */
static int trailClosed(Data *pData) {
	int to = pData->trailOffset;
	if(to > MAX_TRAIL - 1)
		to = MAX_TRAIL - 1;
	if(to < 0)
		to = 0;
	return to;
}

/* trailGeometry in two parts, so trailMeshCached can keep the closed
   segments: segments from .. to - 1 at *pv, *pi, fTotalLength carried in
   *pfTotal (GLTron's loop, unchanged) ... */
static void trailSegments(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh,
													int from, int to, int *pv, int *pi, float *pfTotal) {
	Data *pData = pPlayer->data;
	int curVertex = *pv, curIndex = *pi;
	int i;
	float fTotalLength = *pfTotal;
	float fSegLength;
	for(i = from; i < to; i++) {
		fSegLength = segment2_Length(pData->trails + i);
		if(i == 0 || cmpdir(pData->trails + i - 1, pData->trails + i)) {
			storeVertex(pMesh, curVertex, pData->trails + i, 0, 
									0, pData->trail_height, 
									fSegLength, fTotalLength);
			storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
			curVertex += 2;
		}
			
		storeVertex(pMesh, curVertex, pData->trails + i, 1,
								0, pData->trail_height,
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;

		fTotalLength += fSegLength;

	}
	*pv = curVertex;
	*pi = curIndex;
	*pfTotal = fTotalLength;
}

/* ... and the live end after them: the segment the cycle draws now and
   its bright tip (GLTron's block after the loop, unchanged) */
static void trailEnd(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh,
										 int *pv, int *pi, float fTotalLength) {
	Data *pData = pPlayer->data;
	int curVertex = *pv, curIndex = *pi;
	float fSegLength;
	{
		segment2 s;
		vec2Copy(&s.vStart, & pData->trails[pData->trailOffset].vStart);
		s.vDirection.v[0] = getSegmentEndX( pData, 1 ) - s.vStart.v[0];
		s.vDirection.v[1] = getSegmentEndY( pData, 1 ) - s.vStart.v[1];

		fSegLength = segment2_Length(&s);
		
		storeVertex(pMesh, curVertex, &s, 0,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;
		
		storeVertex(pMesh, curVertex, &s, 1,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;

		fTotalLength += fSegLength;

		vec2Add(&s.vStart, &s.vStart, &s.vDirection);
		s.vDirection.v[0] = getSegmentEndX( pData, 0 ) - s.vStart.v[0];
		s.vDirection.v[1] = getSegmentEndY( pData, 0 ) - s.vStart.v[1];
		fSegLength = segment2_Length(&s);

		storeVertex(pMesh, curVertex, &s, 0,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeVertex(pMesh, curVertex, &s, 1,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_BRIGHT);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;
	}
	*pv = curVertex;
	*pi = curIndex;
}

void trailGeometry(Player *pPlayer, PlayerVisual* pV,
									 TrailMesh *pMesh,
									 int *pvOffset, int *piOffset) {
	int curVertex = *pvOffset, curIndex = *piOffset;
	float fTotalLength = 0;

	trailSegments(pPlayer, pV, pMesh, 0, trailClosed(pPlayer->data),
								&curVertex, &curIndex, &fTotalLength);
	trailEnd(pPlayer, pV, pMesh, &curVertex, &curIndex, fTotalLength);
	pMesh->iUsed += curIndex - *piOffset;
	*piOffset = curIndex;
	*pvOffset = curVertex;
}
#else
void trailGeometry(Player *pPlayer, PlayerVisual* pV,
									 TrailMesh *pMesh,
									 int *pvOffset, int *piOffset) {
	Data *pData = pPlayer->data;
	int curVertex = *pvOffset, curIndex = *piOffset;
	int i;
	float fTotalLength = 0;
	float fSegLength;
	for(i = 0; i < pData->trailOffset; i++) {
		fSegLength = segment2_Length(pData->trails + i);
		if(i == 0 || cmpdir(pData->trails + i - 1, pData->trails + i)) {
			storeVertex(pMesh, curVertex, pData->trails + i, 0, 
									0, pData->trail_height, 
									fSegLength, fTotalLength);
			storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
			curVertex += 2;
		}
			
		storeVertex(pMesh, curVertex, pData->trails + i, 1,
								0, pData->trail_height,
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;

		fTotalLength += fSegLength;

	}
	{
		segment2 s;
		vec2Copy(&s.vStart, & pData->trails[pData->trailOffset].vStart);
		s.vDirection.v[0] = getSegmentEndX( pData, 1 ) - s.vStart.v[0];
		s.vDirection.v[1] = getSegmentEndY( pData, 1 ) - s.vStart.v[1];

		fSegLength = segment2_Length(&s);
		
		storeVertex(pMesh, curVertex, &s, 0,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;
		
		storeVertex(pMesh, curVertex, &s, 1,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;

		fTotalLength += fSegLength;

		vec2Add(&s.vStart, &s.vStart, &s.vDirection);
		s.vDirection.v[0] = getSegmentEndX( pData, 0 ) - s.vStart.v[0];
		s.vDirection.v[1] = getSegmentEndY( pData, 0 ) - s.vStart.v[1];
		fSegLength = segment2_Length(&s);

		storeVertex(pMesh, curVertex, &s, 0,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_TRAIL);
		curVertex += 2;

		storeVertex(pMesh, curVertex, &s, 1,
								0, pData->trail_height, 
								fSegLength, fTotalLength);
		storeColor(pMesh, curVertex, pV, COLOR_BRIGHT);
		curVertex += 2;

		storeIndices(pMesh, curIndex, curVertex - 4);
		curIndex += 6;
	}

	pMesh->iUsed += curIndex - *piOffset;
	*piOffset = curIndex;
	*pvOffset = curVertex;
}
#endif

void bowGeometry(Player *pPlayer, PlayerVisual *pV,
								 TrailMesh *pMesh, int *pvOffset, int *piOffset) {
	Data *pData = pPlayer->data;
	segment2 s;
	int bdist = PLAYER_IS_ACTIVE(pPlayer) ? 2 : 3;
	int i;
	int vOffset = *pvOffset; int iOffset = *piOffset;

	s.vStart.v[0] = getSegmentEndX( pData, 0 );
	s.vStart.v[1] = getSegmentEndY( pData, 0 );
	s.vDirection.v[0] = getSegmentEndX( pData, bdist ) - s.vStart.v[0];
	s.vDirection.v[1] = getSegmentEndY( pData, bdist ) - s.vStart.v[1];

	for(i = 0; i < 10; i++) {
		float t = i * 1.0f / 10;
		float fTop = sqrtf(1 - t*t);
		float fFloor = (t < 0.6f) ? 0 : 0.5f * (t - 0.6f);
		if(fTop < 0.3f) fTop = 0.3f;
		
		storeVertex(pMesh, vOffset, &s, t, 
								fFloor * pPlayer->data->trail_height, 
								fTop * pPlayer->data->trail_height, 
								DECAL_WIDTH, 0);
		storeColor(pMesh, vOffset, pV, COLOR_BRIGHT);
		vOffset += 2;
		if(i) {
			storeIndices(pMesh, iOffset, vOffset - 4);
			iOffset += 6;
		}
	}
	storeVertex(pMesh, vOffset, &s, 1, 
							0.2f * pData->trail_height, 0.3f * pData->trail_height, 
							DECAL_WIDTH, 0);
	storeColor(pMesh, vOffset, pV, COLOR_CYCLE);
	vOffset += 2;
	storeIndices(pMesh, iOffset, vOffset - 4);

	pMesh->iUsed += iOffset - *piOffset;
	*piOffset = iOffset;
	*pvOffset = vOffset;
}

