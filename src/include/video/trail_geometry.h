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
#ifdef GLTRON_AMIGA
	/* the part a frame keeps from the last (trailMeshCached): indices
	   0 .. iKept - 1 draw the closed segments from vertices 0 .. nKept - 1,
	   unchanged since the tag ulTag was handed out; bKeptStatic 1 when they
	   stood unchanged since the last frame (trailRender then lets RadeonGL
	   keep them on the card) */
	unsigned int iKept, nKept;
	unsigned long ulTag;
	int bKeptStatic;
#endif
} TrailMesh;

void storeVertex(TrailMesh *pMesh, int offset, 
								 segment2 *s, float t, float fFloor, float fTop,
								 float fSegLength, float fTotalLength);
void storeIndices(TrailMesh *pMesh, int indexOffset, int vertexOffset);
#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: the trail's working buffers (TRAIL_MESH_VERTICES
   and TRAIL_MESH_INDICES entries), allocated once instead of five
   malloc/free pairs per trail and frame; 0 = no memory */
#define TRAIL_MESH_VERTICES (4 * MAX_TRAIL + 8 + 22)
#define TRAIL_MESH_INDICES (6 * MAX_TRAIL + 12 + 60)
int trailMeshScratch(TrailMesh *pMesh);
/* one player's trail + bow geometry, built once a frame and reused by the
   second pass (the floor shadow and the trail use the same mesh; the frame
   stamp is amiga_trail_frame, counted by drawGame); the closed segments are
   kept from frame to frame, only new ones are added; 0 = no memory */
extern unsigned long amiga_trail_frame;
int trailMeshCached(Player *pPlayer, PlayerVisual *pV, TrailMesh *pMesh);
/* the trail check's counts (GLTronTune=J), printed by the timedemo */
void Amiga_TrailStats(void);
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
