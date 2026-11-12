// include a few datastructures & constants

#include "video/model.h"
#include "video/video.h"

#include "math.h"
#include "stdio.h"
#include "stdlib.h"
#include "zlib.h"

extern void readMaterialLibrary(char *buf, Mesh *pMesh);
extern void setMaterial(char *buf, Mesh *pMesh, int *iGroup);
#ifdef GLTRON_AMIGA
static void computeFaceSpheres(Mesh *pMesh, MeshType iType);

/* the explosion: GLTron's ten offset vectors (drawModelExplosion's own
   table, moved here: computeFaceSpheres adds them in at load time) and the
   view test's margin (see drawModelExplosion) */
#define EXP_VECTORS 10
static const float exp_vectors[EXP_VECTORS][3] = {
  { 0.03f, -0.06f, -0.07f },
  { 0.04f, 0.08f, -0.03f },
  { 0.10f, -0.04f, -0.07f },
  { 0.06f, -0.09f, -0.10f },
  { -0.03f, -0.05f, 0.02f },
  { 0.07f, 0.08f, -0.00f },
  { 0.01f, -0.04f, 0.10f },
  { -0.01f, -0.07f, 0.09f },
  { 0.01f, -0.01f, -0.09f },
  { -0.04f, 0.04f, 0.02f }
};
#define EXP_CULL_MARGIN 0.25f
#endif

void readVector(char *buf, vec3 *pVertex ) {
  if( sscanf(buf, " %f %f %f ", 
	     pVertex->v, pVertex->v + 1, pVertex->v + 2) != 3) {
    fprintf(stderr, "*** failed reading Vector from %s\n", buf);
  }
}

void readTriFace(char *buf, face *pFace, int *iFace, int iGroup) {
  // assumes model in "f %d//%d %d//%d %d//%d\n" format
  if(
     sscanf(buf, "f %d//%d %d//%d %d//%d ",
	    pFace[ *iFace ].vertex + 0, pFace[ *iFace ].normal + 0,
	    pFace[ *iFace ].vertex + 1, pFace[ *iFace ].normal + 1,
	    pFace[ *iFace ].vertex + 2, pFace[ *iFace ].normal + 2) == 6) {
    pFace[ *iFace ].material = iGroup;
    (*iFace)++;
  } else {
    fprintf(stderr, "*** failed parsing face %s\n", buf);
  }
}

void readQuadFace(char *buf, quadFace *pFace, int *iFace, int iGroup) {
// assumes model in "f %d//%d %d//%d %d//%d %d//%d\n" format
  if(
     sscanf(buf, "f %d//%d %d//%d %d//%d %d//%d",
            pFace[ *iFace ].vertex + 0, pFace[ *iFace ].normal + 0,
            pFace[ *iFace ].vertex + 1, pFace[ *iFace ].normal + 1,
            pFace[ *iFace ].vertex + 2, pFace[ *iFace ].normal + 2,
            pFace[ *iFace ].vertex + 3, pFace[ *iFace ].normal + 3) == 8) {
    pFace[ *iFace ].material = iGroup;
    (*iFace)++;
  } else {
    fprintf(stderr, "*** failed parsing face %s\n", buf);
  }
}

Mesh* readMeshFromFile(const char *filename, MeshType iType) {
  // allocate some buffers
  // vertices, normals

  vec3 *pVertices = malloc( sizeof(vec3) * MAX_VERTICES );
  vec3 *pNormals = malloc( sizeof(vec3) * MAX_NORMALS );

  quadFace *pqFaces = NULL;
  face *pFaces = NULL;
  int iFaceSize = 0;

  Mesh *pMesh = malloc( sizeof(Mesh) );
  int iGroup = 0;
  int iVertex = 0, iNormal = 0, iFace = 0;

  gzFile f;
  char buf[BUF_SIZE];

  int i, j, k;


  switch(iType) {
  case TRI_MESH:
    pFaces = malloc( sizeof(face) * MAX_FACES );
    iFaceSize = 3;
    break;
  case QUAD_MESH:
    pqFaces = malloc( sizeof(quadFace) * MAX_FACES );
    iFaceSize = 4;
    break;
  default:
    fprintf(stderr, "[fatal]: illegal mesh type\n");
    exit(1);
  }

  if((f = gzopen(filename, "r")) == 0) {
    fprintf(stderr, "*** could not open file '%s'\n", filename);
    return NULL;
  }

  while( gzgets(f, buf, sizeof(buf)) ) {
    switch(buf[0]) {
    case 'm': // material library
      readMaterialLibrary(buf, pMesh);
      break;
    case 'u': // material  name
      setMaterial(buf, pMesh, &iGroup);
      break;
    case 'v': // vertex, normal, texture coordinate
      switch(buf[1]) {
      case ' ':
	readVector(buf + 1, pVertices + iVertex);
	iVertex++;
	break;
      case 'n': // normal
	readVector(buf + 2, pNormals + iNormal);
	iNormal++;
	break;
      case 't': // texture
	break; // ignore textures;
      }
      break;
    case 'f': // face (can produce multiple faces)
      switch(iType) {
      case TRI_MESH:
	readTriFace(buf, pFaces, &iFace, iGroup);
	break;
      case QUAD_MESH:
	readQuadFace(buf, pqFaces, &iFace, iGroup);
	break;
      }
      break;
    }
  }
  
  gzclose(f);

  // printf("vertices: %d, normals: %d, faces: %d\n", iVertex, iNormal, iFace);

  // count each material
  pMesh->pnFaces = malloc( sizeof(int) * pMesh->nMaterials );
  for(i = 0; i < pMesh->nMaterials; i++) {
    pMesh->pnFaces[ i ] = 0;
  }

  switch(iType) {
  case TRI_MESH:
    for(i = 0; i < iFace; i++) {
      pMesh->pnFaces[ pFaces[i].material ] += 1;
    }
    break;
  case QUAD_MESH:
    for(i = 0; i < iFace; i++) {
      pMesh->pnFaces[ pqFaces[i].material ] += 1;
    }
    break;
  }


  // combine vectors & normals for each vertex, doubling where necessary

  // initialize lookup[ vertex ][ normal ] table
  {
    int nVertices = 0;
    int **lookup = malloc( sizeof(int*) * iVertex );
#ifdef GLTRON_AMIGA
    int *obj_of;    /* a vertex's position: its line in the file */
#endif

    for(i = 0; i < iVertex; i++) {
      lookup[i] = malloc( sizeof(int) * iNormal );
      for(j = 0; j < iNormal; j++) {
	lookup[i][j] = -1;
      }
    }
  
    switch(iType) {
    case TRI_MESH:
      for(i = 0; i < iFace; i++) {
	for(j = 0; j < iFaceSize; j++) {
	  int vertex = pFaces[i].vertex[j] - 1;
	  int normal = pFaces[i].normal[j] - 1;
	  if( lookup[ vertex ][ normal ] == -1 ) {
	    lookup[ vertex ][ normal ] = nVertices;
	    nVertices++;
	  }
	}
      }
      break;
    case QUAD_MESH:
      for(i = 0; i < iFace; i++) {
	for(j = 0; j < iFaceSize; j++) {
	  int vertex = pqFaces[i].vertex[j] - 1;
	  int normal = pqFaces[i].normal[j] - 1;
	  if( lookup[ vertex ][ normal ] == -1 ) {
	    lookup[ vertex ][ normal ] = nVertices;
	    nVertices++;
	  }
	}
      }
      break;
    }
  
    // now that we know everything, build vertexarray based mesh
    // copy normals & vertices indexed by lookup-table
    pMesh->nVertices = nVertices;
    pMesh->pVertices = malloc( sizeof(GLfloat) * 3 * nVertices );
    pMesh->pNormals = malloc( sizeof(GLfloat) * 3 * nVertices );
#ifdef GLTRON_AMIGA
    obj_of = malloc( sizeof(int) * (nVertices > 0 ? nVertices : 1) );
#endif
    for(i = 0; i < iVertex; i++) {
      for(j = 0; j < iNormal; j++) {
	int vertex = lookup[ i ][ j ];
	if(vertex != -1 ) {
	  for(k = 0; k < 3; k++) {
	    *(pMesh->pVertices + 3 * vertex + k) = pVertices[ i ].v[k];
	    *(pMesh->pNormals + 3 * vertex + k) = pNormals[ j ].v[k];
	  }
#ifdef GLTRON_AMIGA
	  if(obj_of != NULL)
	    obj_of[ vertex ] = i;
#endif
	}
      }
    }

    // build indices (per Material)
    {
      int *face;
      face = malloc( sizeof(int) * pMesh->nMaterials );
      pMesh->ppIndices = malloc( sizeof(GLshort*) * pMesh->nMaterials );
      for(i = 0; i < pMesh->nMaterials; i++) {
	pMesh->ppIndices[i] = 
	  malloc( sizeof(GLshort) * iFaceSize * pMesh->pnFaces[i] );
	face[i] = 0;
      }
      switch(iType) {
      case TRI_MESH:
	for(i = 0; i < iFace; i++) {
	  int material = pFaces[i].material;
	  for(j = 0; j < iFaceSize; j++) {
	    int vertex = pFaces[i].vertex[j] - 1;
	    int normal = pFaces[i].normal[j] - 1;
	    pMesh->ppIndices[ material ][ iFaceSize * face[ material ] + j ] = 
	      lookup[ vertex ][ normal ];
	  }
	  face[ material ] = face[ material] + 1;
	}
	break;
      case QUAD_MESH:
	for(i = 0; i < iFace; i++) {
	  int material = pqFaces[i].material;
	  for(j = 0; j < iFaceSize; j++) {
	    int vertex = pqFaces[i].vertex[j] - 1;
	    int normal = pqFaces[i].normal[j] - 1;
	    pMesh->ppIndices[ material ][ iFaceSize * face[ material ] + j ] = 
	      lookup[ vertex ][ normal ];
	  }
	  face[ material ] = face[ material] + 1;
	}
	break;
      }
      free(face);
    }
    // printf("[scenegraph] vertices: %d, faces: %d\n", nVertices, iFace);

#ifdef GLTRON_AMIGA
    /* GLTron for AmigaOS: the shadows' copy (drawModelShadow). A shadow is
       drawn with lighting off in one colour, so a vertex's normal changes
       nothing in it -- but the arrays above hold a position once for every
       normal it meets (the high cycle: 3451 vertices, 686 positions). Here
       every position once, numbered in the order the faces first use it
       (the same floats: both copies come from pVertices), and the faces of
       all materials in their order: the same triangles in the same order
       from a fifth of the bytes. Without the memory the shadows take the
       full arrays (pShadowVertices NULL). */
    pMesh->pShadowVertices = NULL;
    pMesh->pShadowIndices = NULL;
    pMesh->nShadowVertices = 0;
    pMesh->nShadowIndices = 0;
    pMesh->pShadowArgb = NULL;
    pMesh->pShadowST = NULL;
    {
      int *shadow_of = malloc( sizeof(int) * (iVertex > 0 ? iVertex : 1) );
      int total = 0, n = 0, q = 0, m;

      for(m = 0; m < pMesh->nMaterials; m++)
	total += iFaceSize * pMesh->pnFaces[m];
      pMesh->pShadowVertices = malloc( sizeof(GLfloat) * 3 * (iVertex > 0 ? iVertex : 1) );
      pMesh->pShadowIndices = malloc( sizeof(GLshort) * (total > 0 ? total : 1) );
      if(obj_of != NULL && shadow_of != NULL &&
	 pMesh->pShadowVertices != NULL && pMesh->pShadowIndices != NULL) {
	for(i = 0; i < iVertex; i++)
	  shadow_of[i] = -1;
	for(m = 0; m < pMesh->nMaterials; m++) {
	  for(j = 0; j < iFaceSize * pMesh->pnFaces[m]; j++) {
	    int o = obj_of[ pMesh->ppIndices[m][j] ];
	    if(shadow_of[o] == -1) {
	      shadow_of[o] = n;
	      for(k = 0; k < 3; k++)
		pMesh->pShadowVertices[3 * n + k] = pVertices[o].v[k];
	      n++;
	    }
	    pMesh->pShadowIndices[q++] = shadow_of[o];
	  }
	}
	pMesh->nShadowVertices = n;
	pMesh->nShadowIndices = total;
	pMesh->pShadowArgb = malloc( 4 * (n > 0 ? n : 1) );
	pMesh->pShadowST = malloc( sizeof(GLfloat) * 2 * (n > 0 ? n : 1) );
	if(pMesh->pShadowArgb != NULL && pMesh->pShadowST != NULL) {
	  for(i = 0; i < n; i++) {
	    pMesh->pShadowArgb[4 * i + 0] = 0xff;     /* A */
	    pMesh->pShadowArgb[4 * i + 1] = 0;        /* R */
	    pMesh->pShadowArgb[4 * i + 2] = 0;        /* G */
	    pMesh->pShadowArgb[4 * i + 3] = 0;        /* B */
	    pMesh->pShadowST[2 * i + 0] = 0;
	    pMesh->pShadowST[2 * i + 1] = 0;
	  }
	} else {
	  free(pMesh->pShadowArgb);
	  free(pMesh->pShadowST);
	  pMesh->pShadowArgb = NULL;
	  pMesh->pShadowST = NULL;
	}
      } else {
	free(pMesh->pShadowVertices);
	free(pMesh->pShadowIndices);
	pMesh->pShadowVertices = NULL;
	pMesh->pShadowIndices = NULL;
      }
      free(shadow_of);
      free(obj_of);
    }
    /* and the lookup table's rows, iVertex x iNormal ints (9.5 MB for the
       high cycle, 11 MB for all models), were never freed */
    for(i = 0; i < iVertex; i++)
      free(lookup[i]);
#endif

    free(lookup);
    free(pVertices);
    free(pNormals);
    switch(iType) {
    case TRI_MESH:
      free(pFaces);
      break;
    case QUAD_MESH:
      free(pqFaces);
      break;
    }
  }
  computeBBox(pMesh);
#ifdef GLTRON_AMIGA
  computeFaceSpheres(pMesh, iType);
#endif

  return pMesh;
}

#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: for the explosion (drawModelExplosion) every
   triangle's centre and the distance of its farthest corner, and the
   longest normal. A fragment moves rigidly, so its sphere moves with it.
   Its direction is added up here once, not for every frame: the same float
   sum the drawing loop made (its first normal plus offset vector j % 10,
   j its place in the material), so the fragments land on the same bits.
   Quad meshes never explode: none for them (pFaceSpheres NULL). */
static void computeFaceSpheres(Mesh *pMesh, MeshType iType) {
  int m, j, k, q, total = 0;
  double c[3], d, r, len;

  pMesh->pFaceSpheres = NULL;
  pMesh->fMaxNormal = 0;
  if(iType != TRI_MESH)
    return;
  for(m = 0; m < pMesh->nMaterials; m++)
    total += pMesh->pnFaces[m];
  pMesh->pFaceSpheres = malloc( sizeof(GLfloat) * EXP_FACE_FLOATS * (total > 0 ? total : 1) );
  if(pMesh->pFaceSpheres == NULL)
    return;
  q = 0;
  for(m = 0; m < pMesh->nMaterials; m++) {
    for(j = 0; j < pMesh->pnFaces[m]; j++) {
      GLshort *ix = pMesh->ppIndices[m] + 3 * j;
      GLfloat *fd = pMesh->pFaceSpheres + EXP_FACE_FLOATS * q;
      GLfloat rf;
      for(k = 0; k < 3; k++)
        c[k] = ((double) pMesh->pVertices[3 * ix[0] + k] +
                pMesh->pVertices[3 * ix[1] + k] +
                pMesh->pVertices[3 * ix[2] + k]) / 3.0;
      r = 0;
      for(k = 0; k < 3; k++) {
        double dx = pMesh->pVertices[3 * ix[k] + 0] - c[0];
        double dy = pMesh->pVertices[3 * ix[k] + 1] - c[1];
        double dz = pMesh->pVertices[3 * ix[k] + 2] - c[2];
        d = sqrt(dx * dx + dy * dy + dz * dz);
        if(d > r)
          r = d;
      }
      fd[0] = (GLfloat) c[0];
      fd[1] = (GLfloat) c[1];
      fd[2] = (GLfloat) c[2];
      rf = (GLfloat) r;
      fd[3] = -(rf + EXP_CULL_MARGIN);
      for(k = 0; k < 3; k++)
        fd[4 + k] = pMesh->pNormals[3 * ix[0] + k] + exp_vectors[j % EXP_VECTORS][k];
      fd[7] = 0;
      q++;
    }
  }
  for(j = 0; j < pMesh->nVertices; j++) {
    len = sqrt((double) pMesh->pNormals[3 * j] * pMesh->pNormals[3 * j] +
               (double) pMesh->pNormals[3 * j + 1] * pMesh->pNormals[3 * j + 1] +
               (double) pMesh->pNormals[3 * j + 2] * pMesh->pNormals[3 * j + 2]);
    if(len > pMesh->fMaxNormal)
      pMesh->fMaxNormal = (float) len;
  }
}
#endif

void drawModel(Mesh *pMesh, MeshType iType) {
  int i;
  int iFaceSize = 0;
  GLenum primitive = GL_TRIANGLES;

  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_NORMAL_ARRAY);
  glVertexPointer(3, GL_FLOAT, 0, pMesh->pVertices);
  glNormalPointer(GL_FLOAT, 0, pMesh->pNormals);

  switch(iType) {
  case TRI_MESH:
    primitive = GL_TRIANGLES;
    iFaceSize = 3;
    break;
  case QUAD_MESH:
    primitive = GL_QUADS;
    iFaceSize = 4;
    break;
  default:
    fprintf(stderr, "[fatal]: illegal mesh type\n");
    exit(1);
  }

#ifdef GLTRON_AMIGA
  /* GLTron for AmigaOS: the model's arrays never change (loaded once,
     never freed), so they are locked for the whole model -- a
     minigl.library may then keep them on the card -- and, where the
     library names it (RadeonGL), marked static: its upload cache then
     knows them by address instead of reading them every frame. */
  if(!Amiga_Tune('M') && Amiga_GLStaticArrays()) {
    glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_NICEST);
    glHint(GL_RGL_STATIC_INDICES_HINT, GL_NICEST);
    glLockArraysEXT(0, pMesh->nVertices);
  }
#endif
  for(i = 0; i < pMesh->nMaterials; i++) {
    glMaterialfv(GL_FRONT, GL_AMBIENT,
		 pMesh->pMaterials[i].ambient);
    glMaterialfv(GL_FRONT, GL_DIFFUSE,
		 pMesh->pMaterials[i].diffuse);
    glMaterialfv(GL_FRONT, GL_SPECULAR,
		 pMesh->pMaterials[i].specular);
    glMaterialf(GL_FRONT, GL_SHININESS,
		pMesh->pMaterials[i].shininess);

#ifdef GLTRON_AMIGA
    /* Other minigl.libraries than RadeonGL: immediate mode with a normal
       per vertex. PiStorm3D 30.0 lights normal arrays with the draw's FIRST
       normal only (MiniGL session's source analysis, 2026-11-12): the
       cycles and the Recognizer shaded flat. Its 4096-vertex buffer
       (video_amiga.c) holds a whole material of the largest model. */
    if(!Amiga_GLStaticArrays()) {
      int f, n = iFaceSize * pMesh->pnFaces[i];
      GLshort *ix = pMesh->ppIndices[i];
      glBegin(primitive);
      for(f = 0; f < n; f++) {
        glNormal3fv(pMesh->pNormals + 3 * ix[f]);
        glVertex3fv(pMesh->pVertices + 3 * ix[f]);
      }
      glEnd();
    } else
#endif
    glDrawElements(primitive, iFaceSize * pMesh->pnFaces[i],
		   GL_UNSIGNED_SHORT, pMesh->ppIndices[i]);

    polycount += pMesh->pnFaces[i];
  }
#ifdef GLTRON_AMIGA
  if(!Amiga_Tune('M') && Amiga_GLStaticArrays()) {
    glUnlockArraysEXT();
    glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_DONT_CARE);
    glHint(GL_RGL_STATIC_INDICES_HINT, GL_DONT_CARE);
  }
#endif

}

#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: a model's shadow (drawCycleShadow,
   drawRecognizerShadow: lighting off, one colour) from the shadows' copy
   (readMeshFromFile): the same triangles in the same order, every position
   once. On RadeonGL 0.11 the shadows were most of the vertex bytes sent
   each frame -- 12 bytes for each of a cycle's 3451 vertices, which hold
   686 positions (~82 KB a frame, MEASURED 2026-11-12, A4000D) -- and both
   copied and packed them every frame (its cache keeps no unlit layout).
   It leaves the state drawModel leaves: both arrays enabled, drawModel's
   pointers, the last material set and, on the immediate way, the last
   vertex's normal current. */
/* The shadow as RadeonGL 0.11 keeps it on the card. Its cache keys a
   static array only in a lit layout or a textured one with an A R G B
   colour array (GLQuake's models); a shadow -- lighting off, one colour --
   is neither, so 0.11 packed and sent its vertices every frame (most of
   the timedemo's stream). Drawn instead with a black opaque colour array
   and texture coordinates through a 1 x 1 black opaque texture, it is the
   textured layout and stays on the card. The picture is the same: the
   fragment colour is black either way, and a black opaque texel gives
   black, alpha 1, in every texture function (MODULATE 0 x t, DECAL and
   REPLACE the texel, BLEND f (1 - 0) + c x 0 = f = 0, ADD 0 + 0) -- so the
   texture environment, whatever the last draw left, needs no change. Only
   where that holds: no stencil shadow (its colour is translucent), no
   texture on and no colour or texture coordinate array in use before, no
   colour material. GLTronTune=U draws the shadows untextured, as before. */
extern unsigned long amiga_gl_generation;
static GLuint shadow_tex;
static unsigned long shadow_tex_gen;

/* the black texture of the current context (made once per context: its
   texture objects end with it); 0 = none (the caller then draws the old
   way). Binds it. */
static GLuint shadowBlackTexture(void) {
  static const GLubyte black[4] = { 0, 0, 0, 0xff };
  if(shadow_tex == 0 || shadow_tex_gen != amiga_gl_generation) {
    shadow_tex = 0;
    glGenTextures(1, &shadow_tex);
    if(shadow_tex == 0)
      return 0;
    glBindTexture(GL_TEXTURE_2D, shadow_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
    shadow_tex_gen = amiga_gl_generation;
    return shadow_tex;
  }
  glBindTexture(GL_TEXTURE_2D, shadow_tex);
  return shadow_tex;
}

void drawModelShadow(Mesh *pMesh, MeshType iType) {
  int i, f, q, n;
  int iFaceSize = (iType == QUAD_MESH) ? 4 : 3;
  GLenum primitive = (iType == QUAD_MESH) ? GL_QUADS : GL_TRIANGLES;
  GLfloat *last_normal = NULL;
  Material *mat;

  if(pMesh->pShadowVertices == NULL || Amiga_Tune('H')) {
    drawModel(pMesh, iType);    /* H: measuring aid, the full arrays */
    return;
  }

  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_NORMAL_ARRAY);
  glNormalPointer(GL_FLOAT, 0, pMesh->pNormals);

  if(!Amiga_GLStaticArrays()) {
    /* immediate mode, a glBegin per material as drawModel (PiStorm3D's
       vertex buffer); no normals, the last one at the end */
    q = 0;
    for(i = 0; i < pMesh->nMaterials; i++) {
      n = iFaceSize * pMesh->pnFaces[i];
      if(n == 0)
        continue;
      glBegin(primitive);
      for(f = 0; f < n; f++)
        glVertex3fv(pMesh->pShadowVertices + 3 * pMesh->pShadowIndices[q + f]);
      glEnd();
      q += n;
      last_normal = pMesh->pNormals + 3 * pMesh->ppIndices[i][n - 1];
    }
    if(last_normal != NULL)
      glNormal3fv(last_normal);
  } else {
    /* RadeonGL: one draw, locked and marked static like drawModel's */
    GLint prev_tex = 0;
    int black = !gSettingsCache.use_stencil && pMesh->pShadowArgb != NULL &&
      !Amiga_Tune('M') && !Amiga_Tune('U') && !glIsEnabled(GL_TEXTURE_2D) &&
      !glIsEnabled(GL_COLOR_ARRAY) && !glIsEnabled(GL_TEXTURE_COORD_ARRAY) &&
      !glIsEnabled(GL_COLOR_MATERIAL);
    if(black) {
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
      if(shadowBlackTexture() != 0) {
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_COLOR_ARRAY);
        glColorPointer(4, MGL_UBYTE_ARGB, 0, pMesh->pShadowArgb);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, 0, pMesh->pShadowST);
      } else
        black = 0;
    }
    glVertexPointer(3, GL_FLOAT, 0, pMesh->pShadowVertices);
    if(!Amiga_Tune('M')) {
      glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_NICEST);
      glHint(GL_RGL_STATIC_INDICES_HINT, GL_NICEST);
      glLockArraysEXT(0, pMesh->nShadowVertices);
    }
    glDrawElements(primitive, pMesh->nShadowIndices, GL_UNSIGNED_SHORT,
                   pMesh->pShadowIndices);
    if(!Amiga_Tune('M')) {
      glUnlockArraysEXT();
      glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_DONT_CARE);
      glHint(GL_RGL_STATIC_INDICES_HINT, GL_DONT_CARE);
    }
    if(black) {
      /* as it was: the arrays off, no texture, the old binding, and the
         current colour black (after a colour array it is undefined) */
      glDisableClientState(GL_COLOR_ARRAY);
      glDisableClientState(GL_TEXTURE_COORD_ARRAY);
      glDisable(GL_TEXTURE_2D);
      glBindTexture(GL_TEXTURE_2D, (GLuint) prev_tex);
      glColor4f(0, 0, 0, 1);
    }
  }
  glVertexPointer(3, GL_FLOAT, 0, pMesh->pVertices);

  /* the materials: drawModel sets each before its faces; with lighting
     off only the last one stays */
  if(pMesh->nMaterials > 0) {
    mat = pMesh->pMaterials + pMesh->nMaterials - 1;
    glMaterialfv(GL_FRONT, GL_AMBIENT, mat->ambient);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, mat->diffuse);
    glMaterialfv(GL_FRONT, GL_SPECULAR, mat->specular);
    glMaterialf(GL_FRONT, GL_SHININESS, mat->shininess);
  }
  for(i = 0; i < pMesh->nMaterials; i++)
    polycount += pMesh->pnFaces[i];
}
#endif

#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: explosion fragments wholly outside the view are not
   sent. A triangle entirely beyond one plane of the view volume gives no
   pixel -- the card clips it away -- so leaving it out draws the same
   picture; a fragment counts as outside only when its whole sphere lies
   beyond a plane by a margin (EXP_CULL_MARGIN, object units: the cycle is
   ~7 long), far more than any rounding. Each fragment vertex costs ~12 us
   on the A4000D (RadeonGL immediate mode + the bus); the test is one
   sphere per fragment, and none when the whole explosion lies inside.
   GLTronTune=F switches it off; the timedemo prints the counts.
   EXP_CULL_MARGIN is defined at the top (computeFaceSpheres uses it). */
#define EXP_FRAMES 1024
static unsigned long exp_faces, exp_culled;
static unsigned short exp_frame_culled[EXP_FRAMES];   /* by drawGame frame */
extern unsigned long amiga_trail_frame;

void Amiga_ExplosionStats(unsigned long *faces, unsigned long *culled) {
  int f, first = -1;
  *faces = exp_faces;
  *culled = exp_culled;
  /* the frames that left fragments out, as ranges (for the pixel A/B) */
  for(f = 0; f <= EXP_FRAMES; f++) {
    int on = f < EXP_FRAMES && exp_frame_culled[f] != 0;
    if(on && first < 0)
      first = f;
    if(!on && first >= 0) {
      fprintf(stderr, "[explosion] frames %d-%d left fragments out\n", first, f - 1);
      first = -1;
    }
  }
}

#ifdef GLTRON_EXP_DUMP
/* measuring aid (gmake expdump): every explosion's view test written to
   DEV:Test/expdump.bin for tools/exp_cull.py -- each mesh's face table once
   ('M'), then per call ('E') the frame, the mesh, the radius, the cull mode
   and the planes that cut the explosion */
static void expDump(Mesh *pMesh, float fRadius, int cull, int nact, float planes[6][4]) {
  static FILE *f;
  static Mesh *seen[8];
  static int nseen, failed;
  int id, m, total;
  long hdr[4];

  if(failed)
    return;
  if(f == NULL) {
    f = fopen("DEV:Test/expdump.bin", "wb");
    if(f == NULL) {
      failed = 1;
      return;
    }
  }
  for(id = 0; id < nseen && seen[id] != pMesh; id++)
    ;
  if(id == nseen) {
    if(nseen == 8 || pMesh->pFaceSpheres == NULL) {
      failed = 1;
      return;
    }
    seen[nseen++] = pMesh;
    total = 0;
    for(m = 0; m < pMesh->nMaterials; m++)
      total += pMesh->pnFaces[m];
    hdr[0] = 'M'; hdr[1] = id; hdr[2] = pMesh->nMaterials; hdr[3] = total;
    fwrite(hdr, sizeof(long), 4, f);
    for(m = 0; m < pMesh->nMaterials; m++) {
      long n = pMesh->pnFaces[m];
      fwrite(&n, sizeof(long), 1, f);
    }
    fwrite(pMesh->pFaceSpheres, sizeof(GLfloat), EXP_FACE_FLOATS * total, f);
  }
  hdr[0] = 'E'; hdr[1] = (long) amiga_trail_frame; hdr[2] = id; hdr[3] = cull;
  fwrite(hdr, sizeof(long), 4, f);
  fwrite(&fRadius, sizeof(float), 1, f);
  hdr[0] = nact;
  fwrite(hdr, sizeof(long), 1, f);
  fwrite(planes, sizeof(float), 4 * (cull == 1 ? nact : 0), f);
  fflush(f);
}
#endif

/* the view volume's six planes in the current model's coordinates, each
   scaled to unit normal (inside: n.p + d >= 0); 0 if the library does not
   give the matrices */
static int explosionPlanes(float pl[6][4]) {
  GLfloat p[16], mv[16], c[16];
  float len;
  int i, j, k;

  for(i = 0; i < 16; i++)
    p[i] = mv[i] = 1e30f;
  glGetFloatv(GL_PROJECTION_MATRIX, p);
  glGetFloatv(GL_MODELVIEW_MATRIX, mv);
  for(i = 0; i < 16; i++)
    if(p[i] == 1e30f || mv[i] == 1e30f)
      return 0;
  /* c = p * mv (column-major) */
  for(j = 0; j < 4; j++)
    for(i = 0; i < 4; i++) {
      float sum = 0;
      for(k = 0; k < 4; k++)
        sum += p[k * 4 + i] * mv[j * 4 + k];
      c[j * 4 + i] = sum;
    }
  /* row r of c: (c[r], c[4 + r], c[8 + r], c[12 + r]); planes w +- x, y, z */
  for(i = 0; i < 6; i++) {
    int r = i / 2;
    float sgn = (i & 1) ? -1.0f : 1.0f;
    for(k = 0; k < 4; k++)
      pl[i][k] = c[k * 4 + 3] + sgn * c[k * 4 + r];
    len = sqrtf(pl[i][0] * pl[i][0] + pl[i][1] * pl[i][1] + pl[i][2] * pl[i][2]);
    if(!(len > 1e-6f))
      return 0;
    for(k = 0; k < 4; k++)
      pl[i][k] /= len;
  }
  return 1;
}
#endif

void drawModelExplosion(Mesh *pMesh, float fRadius) {
  int i, j, k;
#ifdef GLTRON_AMIGA
  float planes[6][4];
  int cull = 0;         /* 0 all drawn, 1 a test per fragment, 2 none drawn */
  int nact = 0;         /* the planes that cut the explosion: only these */
  int q = 0;            /* the fragment's place in pFaceSpheres */
#endif
#ifdef GLTRON_AMIGA
  if(Amiga_Tune('Z'))       /* measuring aid: what the fragments cost */
    return;
  if(!Amiga_Tune('F') && pMesh->pFaceSpheres != NULL && explosionPlanes(planes)) {
    /* the whole explosion: every moved vertex lies within R of the model's
       centre (its box's half diagonal + the farthest a fragment flies:
       fRadius times the longest normal plus the longest vector below) */
    float cx = pMesh->BBox.vMin.v[0] + pMesh->BBox.vSize.v[0] / 2;
    float cy = pMesh->BBox.vMin.v[1] + pMesh->BBox.vSize.v[1] / 2;
    float cz = pMesh->BBox.vMin.v[2] + pMesh->BBox.vSize.v[2] / 2;
    float R = length(pMesh->BBox.vSize.v) / 2 +
      fRadius * (pMesh->fMaxNormal + 0.15f) + EXP_CULL_MARGIN;
    /* a plane with the whole sphere inside can leave no fragment out (a
       fragment's sphere lies within R - EXP_CULL_MARGIN of the centre):
       the fragments are tested against the planes that cut it only; all
       of it beyond one plane: no fragment is drawn */
    for(i = 0; i < 6; i++) {
      float dist = planes[i][0] * cx + planes[i][1] * cy + planes[i][2] * cz + planes[i][3];
      if(dist < -R)
        cull = 2;
      else if(dist < R) {
        for(k = 0; k < 4; k++)
          planes[nact][k] = planes[i][k];
        nact++;
      }
    }
    if(cull != 2 && nact > 0)
      cull = 1;
  }
#ifdef GLTRON_EXP_DUMP
  expDump(pMesh, fRadius, cull, nact, planes);
#endif
#endif
#ifndef GLTRON_AMIGA
#define EXP_VECTORS 10
  float vectors[][3] = {
    { 0.03f, -0.06f, -0.07f }, 
    { 0.04f, 0.08f, -0.03f }, 
    { 0.10f, -0.04f, -0.07f }, 
    { 0.06f, -0.09f, -0.10f }, 
    { -0.03f, -0.05f, 0.02f }, 
    { 0.07f, 0.08f, -0.00f }, 
    { 0.01f, -0.04f, 0.10f }, 
    { -0.01f, -0.07f, 0.09f }, 
    { 0.01f, -0.01f, -0.09f }, 
    { -0.04f, 0.04f, 0.02f }
  };
#else
  const float (*vectors)[3] = exp_vectors;
#endif

  for(i = 0; i < pMesh->nMaterials; i++) {
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT,
        pMesh->pMaterials[i].ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE,
        pMesh->pMaterials[i].diffuse);
    glMaterialfv(GL_FRONT, GL_SPECULAR,
        pMesh->pMaterials[i].specular);
    glMaterialf(GL_FRONT, GL_SHININESS,
        pMesh->pMaterials[i].shininess);

#ifdef GLTRON_AMIGA
    /* measuring aid: GLTron's original code (also the way without the
       per-face table: its allocation failed at load) */
    if(Amiga_Tune('X') || pMesh->pFaceSpheres == NULL) {
      for(j = 0; j < pMesh->pnFaces[i]; j++) {
        float *normal, *vertex;
        normal = pMesh->pNormals + 3 * pMesh->ppIndices[i][3 * j];
        glPushMatrix();
        glTranslatef(fRadius * (*(normal + 0) + vectors[j % EXP_VECTORS][0]),
            fRadius * (*(normal + 1) + vectors[j % EXP_VECTORS][1]),
            fabsf(fRadius * (*(normal + 2) + vectors[j % EXP_VECTORS][2]) ));
        glBegin(GL_TRIANGLES);
        for(k = 0; k < 3; k++) {
          normal = pMesh->pNormals + 3 * pMesh->ppIndices[i][3 * j + k];
          vertex = pMesh->pVertices + 3 * pMesh->ppIndices[i][3 * j + k];
          glNormal3fv(normal);
          glVertex3fv(vertex);
        }
        glEnd();
        glPopMatrix();
      }
      polycount += pMesh->pnFaces[i];
      q += pMesh->pnFaces[i];
      continue;
    }
    exp_faces += pMesh->pnFaces[i];
    if(cull == 2) {         /* all of it outside the view (the materials
                               above still set: the state stays as drawn) */
      exp_culled += pMesh->pnFaces[i];
      if(amiga_trail_frame < EXP_FRAMES && pMesh->pnFaces[i] > 0)
        exp_frame_culled[amiga_trail_frame] = 1;
      polycount += pMesh->pnFaces[i];
      q += pMesh->pnFaces[i];
      continue;
    }
    /* GLTron for AmigaOS: one glBegin per material. Each triangle used to
       get its own glPushMatrix/glTranslatef/glBegin/glEnd/glPopMatrix -- a
       new transform for every triangle, about 1,200 per exploding cycle
       and frame (most of a minigl.library frame on a 68060). The offset is
       a translation in model space, M * T(o) * v = M * (v + o), so adding
       it to the triangle's vertices draws the same triangles; normals do
       not change under a translation. The offset is the radius times the
       face's direction from computeFaceSpheres (GLTron's own sum, made once
       at load). A plane that leaves a fragment out goes first for the
       next one: neighbours tend to leave by the same side, and a fragment
       is out when any plane says so, in whatever order they are asked. */
    {
      const GLshort *ix = pMesh->ppIndices[i];
      const GLfloat *fd = pMesh->pFaceSpheres + EXP_FACE_FLOATS * q;
      GLfloat *pn = pMesh->pNormals, *pv = pMesh->pVertices;
      int nf = pMesh->pnFaces[i];
      unsigned long nout = 0;

      glBegin(GL_TRIANGLES);
      for(j = 0; j < nf; j++, ix += 3, fd += EXP_FACE_FLOATS) {
        float ox, oy, oz;

        ox = fRadius * fd[4];
        oy = fRadius * fd[5];
        oz = fabsf(fRadius * fd[6]);
        if(cull) {
          float sx = fd[0] + ox, sy = fd[1] + oy, sz = fd[2] + oz;
          int pl;
          for(pl = 0; pl < nact; pl++)
            if(planes[pl][0] * sx + planes[pl][1] * sy + planes[pl][2] * sz +
               planes[pl][3] < fd[3])
              break;
          if(pl < nact) {
            if(pl > 0) {
              for(k = 0; k < 4; k++) {
                float t = planes[0][k];
                planes[0][k] = planes[pl][k];
                planes[pl][k] = t;
              }
            }
            nout++;
            continue;
          }
        }
        for(k = 0; k < 3; k++) {
          GLfloat *normal = pn + 3 * ix[k];
          GLfloat *vertex = pv + 3 * ix[k];

          glNormal3fv(normal);
          glVertex3f(vertex[0] + ox, vertex[1] + oy, vertex[2] + oz);
        }
      }
      glEnd();
      if(nout) {
        exp_culled += nout;
        if(amiga_trail_frame < EXP_FRAMES) {
          unsigned long f = exp_frame_culled[amiga_trail_frame] + nout;
          exp_frame_culled[amiga_trail_frame] = (unsigned short) (f < 65535 ? f : 65535);
        }
      }
    }
    polycount += pMesh->pnFaces[i];
    q += pMesh->pnFaces[i];
#else
    glBegin(GL_TRIANGLES);
    for(j = 0; j < pMesh->pnFaces[i]; j++) {

      float *normal, *vertex;
      float ox, oy, oz;

      normal = pMesh->pNormals + 3 * pMesh->ppIndices[i][3 * j];

      ox = fRadius * (*(normal + 0) + vectors[j % EXP_VECTORS][0]);
      oy = fRadius * (*(normal + 1) + vectors[j % EXP_VECTORS][1]);
      oz = fabsf(fRadius * (*(normal + 2) + vectors[j % EXP_VECTORS][2]) );
      for(k = 0; k < 3; k++) {
        normal = pMesh->pNormals + 3 * pMesh->ppIndices[i][3 * j + k];
        vertex = pMesh->pVertices + 3 * pMesh->ppIndices[i][3 * j + k];

        glNormal3fv(normal);
        glVertex3f(vertex[0] + ox, vertex[1] + oy, vertex[2] + oz);
      }
    }
    glEnd();
    polycount += pMesh->pnFaces[i];
#endif
  }
}

void computeBBox(Mesh *pMesh) {
  int i, j;
  vec3 vMin, vMax, vSize;

  vcopy(pMesh->pVertices, vMin.v);
  vcopy(pMesh->pVertices, vMax.v);

  for(i = 0; i < pMesh->nVertices; i++) {
    for(j = 0; j < 3; j++) {
      if(vMin.v[j] > pMesh->pVertices[3 * i + j])
	vMin.v[j] = pMesh->pVertices[3 * i + j];
      if(vMax.v[j] < pMesh->pVertices[3 * i + j])
	vMax.v[j] = pMesh->pVertices[3 * i + j];
    }
    /*
    if(
       vMin.v[0] <= pMesh->pVertices[3 * i + 0] &&
       vMin.v[1] <= pMesh->pVertices[3 * i + 1] &&
       vMin.v[2] <= pMesh->pVertices[3 * i + 2]
       )
      vcopy(pMesh->pVertices + 3 * i, vMin.v);
    if(
       vMax.v[0] >= pMesh->pVertices[3 * i + 0] &&
       vMax.v[1] >= pMesh->pVertices[3 * i + 1] &&
       vMax.v[2] >= pMesh->pVertices[3 * i + 2]
       )
      vcopy(pMesh->pVertices + 3 * i, vMax.v);
    */
  }
  
  vsub(vMax.v, vMin.v, vSize.v);
  vcopy(vMin.v, pMesh->BBox.vMin.v);
  vcopy(vSize.v, pMesh->BBox.vSize.v);
  pMesh->BBox.fRadius=length(pMesh->BBox.vSize.v)/10;
}
