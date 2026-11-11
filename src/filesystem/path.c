#include "filesystem/path.h"
#include "filesystem/dirsetup.h"

#include "Nebu_filesystem.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// #include <unistd.h>
#include <limits.h>

#ifndef PATH_MAX
// #warning PATH_MAX "is not defined in limits.h!"
#define PATH_MAX 255
#endif

static char preferences_dir[PATH_MAX];
static char snapshots_dir[PATH_MAX];
static char data_dir[PATH_MAX];
static char art_dir[PATH_MAX];
static char music_dir[PATH_MAX];
static char scripts_dir[PATH_MAX];

void initDirectories(void) {
  if(PREF_DIR[0] != '~')
    sprintf(preferences_dir, PREF_DIR);
  else
    sprintf(preferences_dir, "%s%s", getHome(), PREF_DIR + 1);

  if(SNAP_DIR[0] != '~')
    sprintf(snapshots_dir, SNAP_DIR);
  else
    sprintf(snapshots_dir, "%s%s", getHome(), SNAP_DIR + 1);

#if defined(GLTRON_AMIGA)
  /* GLTron for AmigaOS: everything beside the program */
  sprintf(data_dir, "PROGDIR:data");
  sprintf(art_dir, "PROGDIR:art");
  sprintf(scripts_dir, "PROGDIR:scripts");
  sprintf(music_dir, "PROGDIR:music");
#elif defined(LOCAL_DATA)
  #ifdef macintosh
  sprintf(data_dir, ":data");
  sprintf(art_dir, ":art");
  sprintf(scripts_dir, ":scripts");
  sprintf(music_dir, ":music");
  #else
  sprintf(data_dir, "data");
  sprintf(art_dir, "art");
  sprintf(scripts_dir, "scripts");
  sprintf(music_dir, "music");
  #endif

#else
  sprintf(data_dir, "%s%c%s", DATA_DIR, SEPARATOR, "data");
  sprintf(art_dir, "%s%c%s", DATA_DIR, SEPARATOR, "art");
  sprintf(scripts_dir, "%s%c%s", DATA_DIR, SEPARATOR, "scripts");
  sprintf(music_dir, "%s%c%s", DATA_DIR, SEPARATOR, "music");
#endif

	/*
  printf("directories:\n"
	 "\tprefs: %s\n"
	 "\tsnaps: %s\n"
	 "\tdata:  %s\n"
	 "\tart:   %s\n"
	 "\tscripts:   %s\n"
	 "\tmusic: %s\n",
	 preferences_dir, snapshots_dir, 
	 data_dir, art_dir, scripts_dir, 
	 music_dir);
	*/

  makeDirectory(preferences_dir);
  makeDirectory(snapshots_dir);
}

char* getPath( int eLocation, const char *filename) {
  char *path = getPossiblePath( eLocation, filename );
  if( fileExists(path) )
    return path;


  fprintf(stderr, "*** failed to locate file '%s' at '%s' (type %d)\n",
	  filename, path, eLocation);
  assert(0);

  free(path);
  return NULL;
}

#ifdef GLTRON_AMIGA
/* AmigaDOS: a '/' right after a volume or assign ("PROGDIR:/x") means the
 * PARENT drawer -- join "PROGDIR:" and a name without it */
static void joinPath(char *path, const char *dir, const char *name) {
  size_t n = strlen(dir);
  if(n > 0 && (dir[n - 1] == ':' || dir[n - 1] == '/'))
    sprintf(path, "%s%s", dir, name);
  else
    sprintf(path, "%s%c%s", dir, SEPARATOR, name);
}
#endif

char* getPossiblePath( int eLocation, const char *filename ) {
  char *path = malloc( PATH_MAX );
#ifdef GLTRON_AMIGA
  joinPath(path, getDirectory( eLocation ), filename);
#else
  sprintf(path, "%s%c%s", getDirectory( eLocation ), SEPARATOR, filename);
#endif
  return path;
}

const char* getDirectory( int eLocation ) {
  switch( eLocation ) {
  case PATH_PREFERENCES: return preferences_dir; break;
  case PATH_SNAPSHOTS: return snapshots_dir; break;
  case PATH_DATA: return data_dir; break;
  case PATH_SCRIPTS: return scripts_dir; break;
  case PATH_MUSIC: return music_dir; break;
  case PATH_ART: return art_dir; break;
  default:
    fprintf(stderr, "invalid path type\n");
    assert(0);
  }
  return NULL;
}
char *getArtPath(const char *artpack, const char *filename ) {
  char *path = malloc( PATH_MAX );
  sprintf(path, "%s%c%s%c%s", 
	  art_dir, SEPARATOR, artpack, SEPARATOR, filename);
  if( fileExists(path) )
    return path;

  sprintf(path, "%s%c%s%c%s", 
	  art_dir, SEPARATOR, "default", SEPARATOR, filename);
  if( fileExists(path) )
    return path;

  fprintf(stderr, "*** failed to locate art file '%s', giving up\n", filename);
  assert(0);

  free(path);
  return NULL;
}
