#ifndef TRAIL_GEOMETRY_H
#define TRAIL_GEOMETRY_H

#include "video.h"
#include "game/game.h"

typedef struct {
	vec3* pVertices; // each vertex consists of three floats
	vec3* pNormals; // each normal consists of three float
	vec2* pTexCoords; // each texcoord consists of three float
	unsigned short *pIndices; // each triangle consists of three 16bit indices
	unsigned char *pColors; // each vertex color consists of 4 bytes
	unsigned int iSize;
	unsigned int iUsed;
} TrailMesh;

void storeVertex(TrailMesh *pMesh, int offset, 
								 segment2 *s, float t, float fFloor, float fTop,
								 float fSegLength, float fTotalLength);
void storeIndices(TrailMesh *pMesh, int indexOffset, int vertexOffset);
#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: the trail's working buffers (1,000 entries each),
   allocated once instead of five malloc/free pairs per trail and frame;
   0 = no memory */
int trailMeshScratch(TrailMesh *pMesh);
/* one player's trail + bow geometry, built once a frame and reused by the
   second pass (the floor shadow and the trail use the same mesh; the frame
   stamp is amiga_trail_frame, counted by drawGame); 0 = no memory */
extern unsigned long amiga_trail_frame;
int trailMeshCached(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh);
#endif
void trailGeometry(Player *pPlayer, PlayerVisual *pV,
									 TrailMesh *pMesh,
								 int *pVertexOffset, int *pIndexOffset);
void bowGeometry(Player *pPlayer, PlayerVisual *pV,
								 TrailMesh *pMesh,
								 int *pVertexOffset, int *pIndexOffset);
void trailRender(TrailMesh *pMesh);
void trailStatesNormal(Player *pPlayer, int texture);
void trailStatesShadowed(void);
void trailStatesRestore(void);
#endif
