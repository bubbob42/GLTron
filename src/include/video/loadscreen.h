#ifndef LOADSCREEN_H
#define LOADSCREEN_H

/* GLTron for AmigaOS: the loading screen (src/video/loadscreen.c,
   docs/Concept-LoadingScreen-2026-11.md). The menu's own picture with a
   light-cycle trail as the progress bar, drawn after each file loads. */

/* the groups of files, each with its measured share of the bar */
enum {
  LS_TEXTURES,   /* the artpack's textures (the first two make the picture) */
  LS_FONTS,      /* the font textures */
  LS_MODELS,     /* the cycle and recognizer models */
  LS_EFFECTS,    /* the sound effects */
  LS_SONG,       /* the music */
  LS_GROUPS
};

/* a start (restart == 0: every group; sound == 0: no sound groups) or a
   screen restart (restart == 1: only the textures and the fonts) */
extern void loadScreenBegin(int restart, int sound);
extern int loadScreenActive(void);
/* a group starts; its items' weights add up to total */
extern void loadScreenGroup(int group, float total);
/* one item of the group is loaded: the bar moves, a frame when due */
extern void loadScreenItem(int group, float weight);
/* the picture's textures are loaded: frames from now on */
extern void loadScreenShow(void);
extern void loadScreenEnd(void);

/* the menu's background and logo (src/game/gui.c) */
extern void drawGuiBackground(void);
extern void drawGuiLogo(void);

#endif
