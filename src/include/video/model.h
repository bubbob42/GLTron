#ifndef MODEL_H
#define MODEL_H

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_VERTICES 30000
#define MAX_FACES 20000
#define MAX_NORMALS 30000
#define MAX_MATERIALS 200

#define BUF_SIZE 120

#define NO_SDL_GLEXT
#include "SDL_opengl.h"
// #include <GL/gl.h>

#include "Nebu_base.h"
#include "Nebu_filesystem.h"

typedef struct {
  float ambient[4];
  float diffuse[4];
  float specular[4];
  float shininess;
  char *name;
  char *map_diffuse;
} Material;

typedef struct {
  vec3 vMin;
  vec3 vSize;
  float fRadius;
} BoundingBox;

typedef struct {
  GLfloat *pVertices;
  GLfloat *pNormals;
  GLshort **ppIndices;
  int nVertices, nNormals, nMaterials;
  Material* pMaterials;
  int *pnFaces;
  BoundingBox BBox;
#ifdef GLTRON_AMIGA
  /* the shadows' copy (drawModelShadow): every position once, and every
     face, material after material, indexing it */
  GLfloat *pShadowVertices;
  GLshort *pShadowIndices;
  int nShadowVertices, nShadowIndices;
  /* ... and for RadeonGL 0.11, which keeps a static array on the card only
     in a lit or a textured layout: per position a black opaque colour (A R
     G B bytes FF 00 00 00) and texture coordinates 0 0 (drawModelShadow) */
  GLubyte *pShadowArgb;
  GLfloat *pShadowST;
  /* the explosion (drawModelExplosion): per face, material after material,
     EXP_FACE_FLOATS floats -- its centre, the view test's limit (minus the
     radius around the centre and the margin), the direction it flies (its
     first normal plus GLTron's offset vector), one unused; the longest
     normal */
#define EXP_FACE_FLOATS 8
  GLfloat *pFaceSpheres;
  float fMaxNormal;
#endif
} Mesh;

typedef enum {
  TRI_MESH,
  QUAD_MESH
} MeshType;
    
extern Mesh* readMeshFromFile(const char* filename, MeshType type);
extern void drawModel(Mesh* pMesh, MeshType type);
#ifdef GLTRON_AMIGA
extern void drawModelShadow(Mesh* pMesh, MeshType type);
/* the current context's 1 x 1 black opaque texture, bound; 0: none (the
   shadows then draw untextured; model.c) */
extern GLuint Amiga_BlackTexture(void);
extern void Amiga_ExplosionStats(unsigned long *faces, unsigned long *culled);
#endif
extern void drawModelExplosion(Mesh *pMesh, float fRadius);

typedef enum {
  eAmbient = 0,
  eDiffuse,
  eSpecular
} ColorType;

extern void SetMaterialColor(Mesh *pMesh, char *name, ColorType eType,
			     float pColor[4]);

extern void computeBBox(Mesh* pMesh);

extern int polycount;

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* MODEL_H */
