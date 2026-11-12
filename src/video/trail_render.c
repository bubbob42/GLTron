#include "video/trail_geometry.h"

#ifdef GLTRON_AMIGA
/* which arrays trailRender draws from: all four after trailStatesNormal,
   positions only after trailStatesShadowed (the shadow's own colour) --
   the immediate-mode path below follows it */
static int trail_full_states = 1;
#define TRAIL_KEPT_MIN 16
/* the shadow pass's kept part in RadeonGL 0.11's textured static layout
   (the cycle shadows' way, model.c drawModelShadow): per vertex a black
   opaque colour (A R G B bytes FF 00 00 00) and texture coordinates 0 0,
   with the 1 x 1 black opaque texture -- black, alpha 1, in any texture
   mode, as drawTrailShadow's glColor3f(0, 0, 0) without blending */
static GLubyte trail_black[4 * TRAIL_MESH_VERTICES];
static GLfloat trail_st0[2 * TRAIL_MESH_VERTICES];   /* zero */
static int trail_black_ready = 0;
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
		   one draw. From TRAIL_KEPT_MIN vertices (4 segments) on: below it
		   the second draw costs about what it saves. MEASURED 2026-11-12,
		   A4000D play benchmark, with the shadow's kept part on the card
		   too: from 16 vertices 1.2% faster than from 64 (the timedemo's
		   trails keep ~20 vertices, the play benchmark's ~70 on average,
		   up to 180). The shadow draws positions alone, a
		   layout RadeonGL 0.11 does not keep: its kept part goes in the
		   black textured layout (trail_black), the live end as before in
		   the shadow's own colour -- only without a stencil buffer (then
		   the shadow is opaque black), and not with GLTronTune=U. */
		int kept = pMesh->bKeptStatic &&
		           pMesh->nKept >= (Amiga_Tune('G') ? 64U : TRAIL_KEPT_MIN) &&
		           pMesh->iKept < pMesh->iUsed && Amiga_GLArraysTag() && !Amiga_Tune('T');
		GLint prev_tex = 0;

		if(kept && !trail_full_states) {
			kept = 0;
			if(!gSettingsCache.use_stencil && !Amiga_Tune('U') && !glIsEnabled(GL_TEXTURE_2D)) {
				glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
				if(Amiga_BlackTexture() != 0) {     /* binds it */
					if(!trail_black_ready) {
						for(k = 0; k < TRAIL_MESH_VERTICES; k++) {
							trail_black[4 * k + 0] = 0xff;  /* A */
							trail_black[4 * k + 1] = 0;     /* R */
							trail_black[4 * k + 2] = 0;     /* G */
							trail_black[4 * k + 3] = 0;     /* B */
						}
						trail_black_ready = 1;
					}
					glEnable(GL_TEXTURE_2D);
					glEnableClientState(GL_COLOR_ARRAY);
					glColorPointer(4, MGL_UBYTE_ARGB, 0, trail_black);
					glEnableClientState(GL_TEXTURE_COORD_ARRAY);
					glTexCoordPointer(2, GL_FLOAT, 0, trail_st0);
					kept = 2;
				}
			}
		}
		if(kept) {
			glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_NICEST);
			glHint(GL_RGL_ARRAYS_TAG_HINT, (GLenum) pMesh->ulTag);
			glLockArraysEXT(0, pMesh->nKept);
			glDrawElements(GL_TRIANGLES, pMesh->iKept, GL_UNSIGNED_SHORT, pMesh->pIndices);
			glUnlockArraysEXT();
			/* the models' key has tag 0 */
			glHint(GL_RGL_ARRAYS_TAG_HINT, 0);
			glHint(GL_RGL_STATIC_ARRAYS_HINT, GL_DONT_CARE);
			if(kept == 2) {
				/* back to the shadow's states; the colour array left the
				   current colour undefined: the shadow's black again */
				glDisableClientState(GL_COLOR_ARRAY);
				glDisableClientState(GL_TEXTURE_COORD_ARRAY);
				glDisable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, (GLuint) prev_tex);
				glColor4f(0, 0, 0, 1);
			}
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
