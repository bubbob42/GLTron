#include "video/video.h"
#include "video/loadscreen.h"
#include "game/game.h"
#include "filesystem/path.h"

#include "Nebu_video.h"
#include "Nebu_input.h"
#include "Nebu_scripting.h"

void displayGame(void) {
  drawGame();
  SystemSwapBuffers();
}

int initWindow(void) {
  int win_id;
  int flags;
  unsigned char fullscreen = 0;
  /* char buf[20]; */

  SystemInitWindow(0, 0, getSettingi("width"), getSettingi("height"));

  if(getSettingi("windowMode") == 0) {
    fullscreen = SYSTEM_FULLSCREEN;
  }

  flags = SYSTEM_RGBA | SYSTEM_DOUBLE | SYSTEM_DEPTH;
  if(getSettingi("bitdepth_32"))
    flags |= SYSTEM_32_BIT;

  if(getSettingi("use_stencil"))
    flags |= SYSTEM_STENCIL;

  SystemInitDisplayMode(flags, fullscreen);

  win_id = SystemCreateWindow("gltron");      

  if (win_id < 0) { 
    if( getSettingi("use_stencil") ) {
      flags &= ~SYSTEM_STENCIL;
      SystemInitDisplayMode(flags, fullscreen);
      win_id = SystemCreateWindow("gltron");      
      if(win_id >= 0) {
	setSettingi("use_stencil", 0);
	goto SKIP;
      }
    }
    printf("[fatal] could not create window...exiting\n");
    exit(1); /* OK: critical, no visual */
  }

 SKIP:

  if(getSettingi("windowMode") == 0 || getSettingi("mouse_warp") == 1) {
    SystemGrabInput();
  } else {
    SystemUngrabInput();
  }

  return win_id;
}

void reshape(int x, int y) {
  if(x < getSettingi("height") || x < getSettingi("width"))
    initGameScreen();
  if(x > getSettingi("width") )
    gScreen->vp_x = (x - getSettingi("width")) / 2;
  if(y > getSettingi("height") )
    gScreen->vp_y = (y - getSettingi("height")) / 2;
  changeDisplay(-1);
}

void shutdownDisplay(Visual *d) {
  deleteTextures(d);
  deleteFonts();
  SystemDestroyWindow(d->win_id);
  // printf("[video] window destroyed\n");
}

void setupDisplay(Visual *d) {
  // fprintf(stderr, "[video] trying to create window\n");
  d->win_id = initWindow();
#ifdef GLTRON_AMIGA
  Amiga_LoadTime("screen open (GL context)");
#endif
  // fprintf(stderr, "[video] window created\n");
  // initRenderer();
  // printRendererInfo();
  // printf("win_id is %d\n", d->win_id);
  // fprintf(stderr, "[status] loading art\n");
  loadArt();

  SystemReshapeFunc(reshape);
}

#ifdef GLTRON_AMIGA
/* the loading screen weighs each model by its size in bytes */
static long modelBytes(const char *name) {
	char *path;
	FILE *f;
	long n = 0;

	path = getPath(PATH_DATA, name);
	if(path == NULL)
		return 0;
	f = fopen(path, "rb");
	if(f != NULL) {
		if(fseek(f, 0, SEEK_END) == 0)
			n = ftell(f);
		fclose(f);
	}
	free(path);
	return n > 0 ? n : 0;
}

/* GLTron for AmigaOS: called by initVideo() after the screen is open
   (src/game/init.c), so the loading screen covers it */
void loadModels(void) {
#else
static void loadModels(void) {
#endif
	char *path;
	int i;
#ifdef GLTRON_AMIGA
	{
		float all;
		all = (float) (modelBytes("recognizer.obj") + modelBytes("recognizer_quad.obj"));
		for(i = 0; i < LC_LOD; i++)
			all += (float) modelBytes(lc_lod_names[i]);
		loadScreenGroup(LS_MODELS, all);
	}
#endif
	/* load recognizer model */
	path = getPath(PATH_DATA, "recognizer.obj");
	if(path != NULL) {
		recognizer = readMeshFromFile(path, TRI_MESH);
		/* old code did normalize & invert normals & rescale to size = 60 */
	} else {
		fprintf(stderr, "fatal: could not load %s - exiting...\n", path);
		exit(1); /* OK: critical, installation corrupt */
	}
	free(path);
#ifdef GLTRON_AMIGA
	loadScreenItem(LS_MODELS, (float) modelBytes("recognizer.obj"));
#endif
 
	/* load recognizer quad model (for recognizer outlines) */
	path = getPath(PATH_DATA, "recognizer_quad.obj");
	if(path != NULL) {
		recognizer_quad = readMeshFromFile(path, QUAD_MESH);
		/* old code did normalize & invert normals & rescale to size = 60 */
	} else {
		fprintf(stderr, "fatal: could not load %s - exiting...\n", path);
		exit(1); /* OK: critical, installation corrupt */
	}
	free(path);
#ifdef GLTRON_AMIGA
	loadScreenItem(LS_MODELS, (float) modelBytes("recognizer_quad.obj"));
#endif

	/* load lightcycle models */
	for(i = 0; i < LC_LOD; i++) {
		path = getPath(PATH_DATA, lc_lod_names[i]);
		if(path != NULL) {
			lightcycle[i] = readMeshFromFile(path, TRI_MESH);
#ifdef GLTRON_AMIGA
			loadScreenItem(LS_MODELS, (float) modelBytes(lc_lod_names[i]));
#endif
		} else {
			fprintf(stderr, "fatal: could not load model %s - exiting...\n", lc_lod_names[i]);
			exit(1); /* OK: critical, installation corrupt */
		}
	}
	free(path);
}

void initVideoData(void) {
  gScreen = (Visual*) malloc(sizeof(Visual));
  gViewportType = getSettingi("display_type"); 
  
	{
		Visual *d = gScreen;
		d->w = getSettingi("width"); 
		d->h = getSettingi("height"); 
		d->vp_x = 0; d->vp_y = 0;
		d->vp_w = d->w; d->vp_h = d->h;
		d->onScreen = -1;
		d->textures = (unsigned int*) malloc(game_textures * sizeof(unsigned int));
	}

	gPlayerVisuals = (PlayerVisual*) malloc(MAX_PLAYERS * sizeof(PlayerVisual));

#ifndef GLTRON_AMIGA
	loadModels();
#endif

  changeDisplay(-1);
}

void initGameScreen(void) {
  Visual *d;
  d = gScreen;
  d->w = getSettingi("width");
  d->h = getSettingi("height"); 
  d->vp_x = 0; d->vp_y = 0;
  d->vp_w = d->w; d->vp_h = d->h;
}


void resetVideoData(void) {
  /* for each player */

  int i;
  for(i = 0; i < game->players; i++) {
		PlayerVisual *pV = gPlayerVisuals + i;
    {
      char name[32];
      sprintf(name, "model_diffuse_%d", i);
			scripting_GetGlobal(name, NULL);
      scripting_GetFloatArrayResult(pV->pColorDiffuse, 4);
      sprintf(name, "model_specular_%d", i);
			scripting_GetGlobal(name, NULL);
      scripting_GetFloatArrayResult(pV->pColorSpecular, 4);
      sprintf(name, "trail_diffuse_%d", i);
			scripting_GetGlobal(name, NULL);
      scripting_GetFloatArrayResult(pV->pColorAlpha, 4);
    }
		if(game->player[i].ai->active != AI_NONE) {
			pV->impact_radius = 0.0;
			pV->exp_radius = 0;
		} else {
			pV->exp_radius = EXP_RADIUS_MAX;
		}

  }
}

void initDisplay(Visual *d, int type, int p, int onScreen) {
#ifdef GLTRON_AMIGA
  /* GLTron for AmigaOS: the viewport tables (src/game/globals.c) lay the
     screen out as 32 x 24 fields. GLTron 0.70 took one square field of
     vp_w / 32 for both directions, so a 16:9 screen got a 4:3 viewport
     taller than itself (1280 x 720: 1280 x 960, the top 240 rows off the
     screen, the bike too high). A field of vp_h / 24 down, never larger
     than the one across, fits 16:9 into the screen; the fields are floats,
     so 854 x 480 fills its width too. Every 4:3 size divides evenly and
     gets exactly the viewports it had; 5:4 (1280 x 1024) too. */
  float field_x;
  float field_y;
  field_x = gScreen->vp_w / 32.0f;
  field_y = gScreen->vp_h / 24.0f;
  if (field_y > field_x)
    field_y = field_x;
  d->h = gScreen->h;
  d->w = gScreen->w;
  d->vp_x = gScreen->vp_x + vp_x[type][p] * field_x;
  d->vp_y = gScreen->vp_y + vp_y[type][p] * field_y;
  d->vp_w = vp_w[type][p] * field_x;
  d->vp_h = vp_h[type][p] * field_y;
#else
  int field;
  field = gScreen->vp_w / 32;
  d->h = gScreen->h;
  d->w = gScreen->w;
  d->vp_x = gScreen->vp_x + vp_x[type][p] * field;
  d->vp_y = gScreen->vp_y + vp_y[type][p] * field;
  d->vp_w = vp_w[type][p] * field;
  d->vp_h = vp_h[type][p] * field;
#endif
  d->onScreen = onScreen;
}

static void defaultViewportPositions(void) {
  viewport_content[0] = 0;
  viewport_content[1] = 1;
  viewport_content[2] = 2;
  viewport_content[3] = 3;
}


/*
  autoConfigureDisplay - configure viewports so every human player has one
 */
static void autoConfigureDisplay(void) {
  int n_humans = 0;
  int i;
  int vp;

  defaultViewportPositions();

  /* loop thru players and find the humans */
  for (i=0; i < game->players; i++) {
    if (game->player[i].ai->active == AI_HUMAN) {
      viewport_content[n_humans] = i;
      n_humans++;
    }    
  }
 
  switch(n_humans) {
    case 0 :
      /*
         Not sure what the default should be for
         a game without human players. For now 
         just show a single viewport.
       */
      /* fall thru */
    case 1 :
      vp = VP_SINGLE;
      break;
    case 2 :
      vp = VP_SPLIT;
      break;
    default :
      defaultViewportPositions();
      vp = VP_FOURWAY;
  }  

  updateDisplay(vp);
}

void changeDisplay(int view) {

  /* passing -1 to changeDisplay tells it to use the view from settings */
  if (view == -1) {
    view = getSettingi("display_type");
  }
  
  if (view == 3) {
    autoConfigureDisplay(); 
  } else {
    defaultViewportPositions(); 
    updateDisplay(view);
  }

  // displayMessage(TO_STDOUT, "set display to %d", view);
  setSettingi("display_type", view);
}

void updateDisplay(int vpType) {
  int i;

  gViewportType = vpType;

  for (i = 0; i < game->players; i++) {
    gPlayerVisuals[i].display.onScreen = 0;
  }
  for (i = 0; i < vp_max[vpType]; i++) {
       initDisplay(& gPlayerVisuals[ viewport_content[i] ].display, 
		   vpType, i, 1);
  }

}

void Video_Idle(void) { }
