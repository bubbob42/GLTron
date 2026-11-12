#include "video/trail_geometry.h"

#ifdef GLTRON_AMIGA
/* which arrays trailRender draws from: all four after trailStatesNormal,
   positions only after trailStatesShadowed (the shadow's own colour) --
   the immediate-mode path below follows it */
static int trail_full_states = 1;
#define TRAIL_KEPT_MIN 64
#endif
								 
void trailStatesNormal(Player *pPlayer, int texture) {
#ifdef GLTRON_AMIGA
	trail_full_states = 1;
#endif
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_NORMAL_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);

	// glEnable(GL_CULL_FACE);
	glDisable(GL_CULL_FACE);
	glShadeModel(GL_SMOOTH);
	glEnable(GL_TEXTURE_2D);
	// glDisable(GL_TEXTURE_2D);
	// glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	// glDisable(GL_LIGHTING);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_DECAL);

	{ 
		float black[] = { 0, 0, 0, 1 };
		glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, black);
		glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
		glEnable(GL_COLOR_MATERIAL);
	}

	if(gSettingsCache.alpha_trails) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
}

void trailStatesShadowed(void) {
#ifdef GLTRON_AMIGA
	trail_full_states = 0;
#endif
	glEnableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);

	// glEnable(GL_CULL_FACE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_TEXTURE_2D);
	// glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	glDisable(GL_LIGHTING);
}

void trailStatesRestore(void) {
	glDisable(GL_COLOR_MATERIAL);
	glCullFace(GL_BACK);
	glDisable(GL_CULL_FACE);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glEnable(GL_LIGHTING);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void trailRender(TrailMesh *pMesh) {
	if(pMesh->iUsed == 0)
		return;
#ifdef GLTRON_AMIGA
	if(Amiga_Tune('R')) {   /* measuring aid: what the trails cost --
	                           the client states still go off below */
		glDisableClientState(GL_VERTEX_ARRAY);
		glDisableClientState(GL_NORMAL_ARRAY);
		glDisableClientState(GL_TEXTURE_COORD_ARRAY);
		glDisableClientState(GL_COLOR_ARRAY);
		return;
	}
#endif
	
	glVertexPointer(3, GL_FLOAT, 0, pMesh->pVertices);
	glNormalPointer(GL_FLOAT, 0, pMesh->pNormals);
	glTexCoordPointer(2, GL_FLOAT, 0, pMesh->pTexCoords);
	glColorPointer(4, GL_UNSIGNED_BYTE, 0, pMesh->pColors);

	checkGLError("texcoord pointer");

#ifdef GLTRON_AMIGA
	/* Other minigl.libraries than RadeonGL: immediate mode (PiStorm3D 30.0
	   lights a normal array with its first normal only -- every trail wall
	   would take the first one's light). Colours through the colour
	   material, as from the array. */
	if(!Amiga_GLStaticArrays()) {
		unsigned int k;
		glBegin(GL_TRIANGLES);
		for(k = 0; k < pMesh->iUsed; k++) {
			unsigned short v = pMesh->pIndices[k];
			if(trail_full_states) {
				glColor4ubv(pMesh->pColors + 4 * v);
				glTexCoord2fv(pMesh->pTexCoords[v].v);
				glNormal3fv(pMesh->pNormals[v].v);
			}
			glVertex3fv(pMesh->pVertices[v].v);
		}
		glEnd();
	} else
	/* GLTron for AmigaOS: locked, so a minigl.library may stream the
	   trail from the card (RadeonGL draws only locked arrays there); the
	   vertex count is the largest index + 1 */
	{
		unsigned int k, nv = 0, first = 0, i0 = 0;
		/* RadeonGL: the trail's bytes are new each frame -- no hashing,
		   no upload-cache place (GL_RGL_dynamic_arrays) */
		int dyn = Amiga_GLDynamicArrays() && !Amiga_Tune('Y');

		/* the closed segments, kept from the last frame and unchanged
		   since (trailMeshCached), drawn first under the static hint and
		   their tag: RadeonGL keeps them on the card and sends only the
		   live end every frame. The same triangles in the same order as
		   one draw. Only the trail itself: the shadow draws positions
		   alone, a layout RadeonGL 0.11 does not keep. Only a long kept
		   part (TRAIL_KEPT_MIN vertices, 16 segments): a short one costs
		   about what the second draw costs (the timedemo's trails keep ~20
		   vertices; a round of a few minutes keeps hundreds). */
		if(trail_full_states && pMesh->bKeptStatic && pMesh->nKept >= TRAIL_KEPT_MIN &&
		   pMesh->iKept < pMesh->iUsed && Amiga_GLArraysTag() && !Amiga_Tune('T')) {
			glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_NICEST);
			glHint(GL_RGL_ARRAYS_TAG_HINT, (GLenum) pMesh->ulTag);
			glLockArraysEXT(0, pMesh->nKept);
			glDrawElements(GL_TRIANGLES, pMesh->iKept, GL_UNSIGNED_SHORT, pMesh->pIndices);
			glUnlockArraysEXT();
			/* the models' key has tag 0 */
			glHint(GL_RGL_ARRAYS_TAG_HINT, 0);
			glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_DONT_CARE);
			first = pMesh->nKept;
			i0 = pMesh->iKept;
		}
		for(k = i0; k < pMesh->iUsed; k++)
			if(pMesh->pIndices[k] >= nv)
				nv = pMesh->pIndices[k] + 1;
		if(dyn)
			glHint(GL_RGL_DYNAMIC_ARRAYS_HINT, GL_NICEST);
		if(!Amiga_Tune('T'))
			glLockArraysEXT(first, nv - first);
		glDrawElements(GL_TRIANGLES, pMesh->iUsed - i0, GL_UNSIGNED_SHORT, pMesh->pIndices + i0);
		if(!Amiga_Tune('T'))
			glUnlockArraysEXT();
		if(dyn)
			glHint(GL_RGL_DYNAMIC_ARRAYS_HINT, GL_DONT_CARE);
	}
#else
	glDrawElements(GL_TRIANGLES, pMesh->iUsed, GL_UNSIGNED_SHORT, pMesh->pIndices);
#endif
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);

	checkGLError("trail");
}
