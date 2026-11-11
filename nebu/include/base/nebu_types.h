#ifndef NEBU_BASIC_TYPES_H
#define NEBU_BASIC_TYPES_H

#ifdef GLTRON_AMIGA
/* GLTron for AmigaOS: exec/lists.h owns the tag "struct List"; nebu's
 * list keeps its typedef name under another tag */
typedef struct NebuList List;
struct NebuList {
  void *data;
  List* next;
};
#else
typedef struct List List;
struct List {
  void *data;
  List* next;
};
#endif

typedef struct {
  unsigned int current;
  unsigned int lastFrame;
  unsigned int offset; /* from SystemGetElapsedTime() */
  unsigned int dt; /* current - lastFrame */

  /* float timeScale; */
} SystemTime;

#endif
