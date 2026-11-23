# GLTron backlog

Started 2026-11-22. Newest first within each section.

## Planned

- **A loading screen in the game's style (the user, 2026-11-22).**
  Concept first, then the user's review. Today GLTron opens its screen in
  initVideo() (src/game/init.c) and then loads, before the menu appears:
  the artpack textures (6 skybox sides, 4 walls, floor, logo, trails; art/
  default), the lightcycle models (lightcycle-high.obj alone is 167 KB),
  then in initAudio() the sound effects (game_recognizer.wav 395 KB,
  game_crash.wav 278 KB, game_engine.wav 231 KB) and the music
  (song_revenge_of_cats.it, 638 KB). Unmeasured: how long that takes on
  Hamiller, the PiStorm and FS-UAE, and what the screen shows meanwhile.
  Measure that first; a short load may only need a still picture.
  Ideas, in GLTron's own look: the dark arena with the GLTron logo
  (gltron_logo.png, loaded first, on its own), a progress bar drawn as a
  glowing light-cycle trail growing along the floor grid, and a status line
  in GLTron's own font ("art", "models", "sounds", "music"). Draw it through
  the same GL path as the game, one frame between the loading steps, so it
  costs no time worth noting.
  Must hold: every screen size, including 16:9, with the logo not stretched
  (see drawCam's 4:3 note in src/video/gamegraphics.c); RadeonGL and
  PiStorm3D; the screen restart from the menu (Screen Size, Shadow Type),
  which loads the art again; the timedemo (-T) gets no extra frames that
  change its numbers.

- **MP3 music through the Prisma Megamix (MHI).** Concept first, after the
  user has recorded the songs again with EP_Impulsetracker 1.1 (spline
  interpolation). The user: don't build the MP3s in yet.

## Under investigation

- **PiStorm3D findings (2026-11-22, the user's eye tests on the PiStorm,
  GLTron 0.8):** the player's own bike shows no lights (both PiStorm3D
  library builds), and at 1280 x 720 the bike sits too high on the screen.
  GLTron lights every cycle with one point light at the camera
  (setupLights(eCycles), src/video/graphics_lights.c), so the own bike,
  right in front of the camera, should be the brightest one. An older
  PiStorm shot (build/hw/pi-bike110-GLTronShot-110.bmp, 2026-11-12) shows
  its hull black too.
  **Hamiller compare (2026-11-22, GLTron 0.9, RadeonGL 0.18, timedemo frame
  110: build/hw/h-light-640-GLTronShot-110.bmp, h-light-720-...):** BOTH
  findings show there too, so neither is PiStorm3D's library.
  (1) Lights: NOT A BUG (2026-11-23). The user meant the glow the
  opponents' bikes show; GLTron 0.70 draws it around the other players
  only (drawCam, src/video/gamegraphics.c: p != game->player + i, as in
  042c445), never around the player's own bike. Left as GLTron has it.
  Still open, separately: in the TIMEDEMO shot the hull is black (pixels
  0,0,0) with both libraries, only spokes and rims show; GL error 0. In
  single player it is yellow (the user), so this is a timedemo matter (its
  circling camera?). graphics_lights.c and the material code are GLTron
  0.70's, unchanged; all three LOD models name a "Hull" material; the
  timedemo loads the colours (initData -> resetVideoData). MiniGL:
  RadeonGL keeps GL_POSITION in eye space at the glLightfv call
  (src/core/light.c:203), so a draw-time light position is out.
  (2) 16:9 position: FIXED in 0.10 (2026-11-23; Hamiller run done, the
  user's eye test pending: Work:GLTron/GLTron169 there), GLTron's bug since
  0.8 (the 16:9 sizes). initDisplay (src/video/video.c) sized viewports in
  square fields of gScreen->vp_w / 32, and the single view is 32 x 24
  fields (src/game/globals.c), so 1280 x 720 got a 1280 x 960 viewport at
  y 0: the top 240 rows off the screen, the bike high, drawCam's aspect
  1.0. Now a field of vp_h / 24 down (never larger than the one across),
  float fields so 854 x 480 fills its width too. Checked on the host for
  all 11 menu sizes and every layout: 4:3 and 5:4 get exactly the
  viewports they had (the timedemo at 640 x 480 unchanged); 640 x 360,
  854 x 480, 1280 x 720 and 1920 x 1080 now fit the screen. Hamiller
  (RadeonGL 0.18, timedemo frame 110, build/hw/h-fix-*): 640 x 480 shot
  byte-identical to 0.9's, 22.51 fps as before; 1280 x 720 framed right
  (horizon and arena wall in view, bike mid-screen), 17.63 fps (was 18.99:
  the wider view draws more at the sides), GL error 0.

## Waiting for the user

- Install the 1.1 Impulsetracker player in EaglePlayer on the A4000T and
  record the GLTron songs again with it (Prisma card; ask the Prisma
  session first: its probes reset the card's chip).
- The PiStorm's Work:GLTron holds 0.8 (Hamiller's held 0.7 and gets 0.9
  with the compare run): update it on the user's word.
- tools/hw/gltron_run.py deletes Work:GLTron/GLTron.prefs before a run
  without GPREFS/GLOD/GEXP; the PiStorm's holds the user's own settings
  (2026-11-22). Offered: keep a user's prefs aside and put it back after
  the run.
