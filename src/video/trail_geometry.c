#include "video/trail_geometry.h"

#include <math.h>

enum {
	COLOR_TRAIL, COLOR_BRIGHT, COLOR_CYCLE
};

int cmpdir(segment2 *line1, segment2 *line2);

void float2ubyte(unsigned char* pubColor, float *pfColor) {
	pubColor[0] = (unsigned char)(pfColor[0] * 255.0f);
	pubColor[1] = (unsigned char)(pfColor[1] * 255.0f);
	pubColor[2] = (unsigned char)(pfColor[2] * 255.0f);
	pubColor[3] = (unsigned char)(pfColor[3] * 255.0f);
}
		 
#ifdef GLTRON_AMIGA
int trailMeshScratch(TrailMesh *pMesh) {
	static vec3 *v, *n;
	static unsigned char *c;
	static vec2 *t;
	static unsigned short *ix;
	if(v == NULL) {
		v = (vec3*) malloc(1000 * sizeof(vec3));
		n = (vec3*) malloc(1000 * sizeof(vec3));
		c = (unsigned char*) malloc(1000 * 4 * sizeof(float));
		t = (vec2*) malloc(1000 * sizeof(vec2));
		ix = (unsigned short*) malloc(1000 * 2);
		if(v == NULL || n == NULL || c == NULL || t == NULL || ix == NULL) {
			free(v); free(n); free(c); free(t); free(ix);
			v = n = NULL; c = NULL; t = NULL; ix = NULL;
			return 0;
		}
	}
	pMesh->pVertices = v;
	pMesh->pNormals = n;
	pMesh->pColors = c;
	pMesh->pTexCoords = t;
	pMesh->pIndices = ix;
	pMesh->iUsed = 0;
	return 1;
}
#endif

#ifdef GLTRON_AMIGA
unsigned long amiga_trail_frame;

int trailMeshCached(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh) {
	static TrailMesh cache[PLAYERS];
	static unsigned long stamp[PLAYERS];
	static int ready[PLAYERS];
	int i = (int) (pPlayer - game->player);
	TrailMesh *c;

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
	if(!ready[i]) {
		c->pVertices = (vec3*) malloc(1000 * sizeof(vec3));
		c->pNormals = (vec3*) malloc(1000 * sizeof(vec3));
		c->pColors = (unsigned char*) malloc(1000 * 4 * sizeof(float));
		c->pTexCoords = (vec2*) malloc(1000 * sizeof(vec2));
		c->pIndices = (unsigned short*) malloc(1000 * 2);
		if(c->pVertices == NULL || c->pNormals == NULL || c->pColors == NULL
		   || c->pTexCoords == NULL || c->pIndices == NULL) {
			free(c->pVertices); free(c->pNormals); free(c->pColors);
			free(c->pTexCoords); free(c->pIndices);
			memset(c, 0, sizeof(*c));
			return 0;
		}
		ready[i] = 1;
		stamp[i] = amiga_trail_frame - 1;
	}
	if(stamp[i] != amiga_trail_frame) {
		int vOffset = 0, iOffset = 0;
		c->iUsed = 0;
		trailGeometry(pPlayer, pV, c, &vOffset, &iOffset);
		bowGeometry(pPlayer, pV, c, &vOffset, &iOffset);
		stamp[i] = amiga_trail_frame;
	}
	*pMesh = *c;
	return 1;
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

