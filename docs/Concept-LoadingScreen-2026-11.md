# A loading screen for GLTron for AmigaOS (concept, 2026-11-28)

The user, 2026-11-22: "add a suitable loading screen in the game's style to
backlog"; chosen as the next item on 2026-11-28. Concept first: nothing is
built before the user's review. The mockups are in the artifact "GLTron
Loading Screen".

## What happens today (MEASURED)

Hamiller (A4000D, 68060/50, Radeon 9200, RadeonGL 0.20), GLTron 0.10's
code plus the test aid `GLTronLoadTimes=1` (each loading step prints its
time since the start; inert without the variable). Three starts with Paula
sound, one without (`build/hw/load-snd1..3.out`, `load-quiet1.out`):

| step | time | what is on the monitor |
|---|---|---|
| scripts, settings (Lua, GLTron.prefs) | 0.14 s | Workbench |
| **the models** (5 .obj files, 279 KB of text) | **3.80 s** | Workbench, GLTron shows nothing |
| menus (menu.lua) | 0.21 s | Workbench |
| the screen opens (GL context) | 0.30 s | GLTron's screen, black |
| **art textures** (13 PNGs) | **1.91 s** | black |
| **fonts** (4 PNGs of 256 x 256) | **3.63 s** | black |
| sound effects (3 WAVs, 904 KB) | 1.69 s | black |
| the song (Impulse Tracker, 638 KB) | 2.12 s | black |
| the first frame | 0.14 s | the menu |
| **in all** | **14.0 s** (10.1 s with sound off) | |

The three starts with sound were 14.07, 14.17 and 13.88 s: the disk cache
does not matter. So a player waits 4.5 s with no sign that GLTron started,
then looks at a black screen for 9.6 s.

Every texture goes the same way (`loadTextureData`, stb_image, then
`mipmap_png_texture` builds the mipmaps in software): 0.7 to 0.9 s per
256 x 256 picture on a 68060/50. The models are parsed from text.

## The answer has two halves

1. **Show something at once** (this concept): open the screen first and
   draw a loading picture after each step.
2. **Make the wait shorter** (a separate item, measured first): the 3.8 s of
   models and the 5.5 s of textures are parsing and decoding, the same
   every start. Models built into binary files at `gmake` time and
   textures stored decoded (with their mipmaps) could save several seconds
   each. Not measured yet which part of a texture's 0.8 s is decoding,
   mipmaps or the upload; that comes first. A shorter load still wants a
   loading screen.

## The look (recommended: A)

**A: the menu's own picture.** The background (`gltron.png`, the yellow and
blue cycles on the grid) and the GLTron logo, drawn exactly as the menu
draws them (`drawGuiBackground`, `drawGuiLogo` in `src/game/gui.c`), with a
light-cycle trail as the progress bar along the bottom: a glowing wall in
player 1's orange (the colour of the player's own cycle, 1.0 / 0.55 /
0.14) with a white-hot head that moves right. When loading ends, the menu's
items appear on the same picture: no jump, no second look. It needs only the
two textures the menu already has, loaded first (about 0.5 s together, from
the measured cost per pixel), and almost no new drawing code.

**B: the dark arena.** The floor grid in perspective on black, the logo
above it, the trail growing along the grid's horizon. A new picture of its
own, more drawing code, and it does not lead into the menu.

## How it works

- **Order.** The screen opens before the models load (`loadModels()` moves
  from `initVideoData()` to after `setupDisplay()`; only the drawing code,
  `src/video/gamegraphics.c` and `recognizer.c`, uses the models). Then the background
  and the logo textures load first, then the loading picture is shown, and
  the rest loads under it. The screen appears after about 0.5 s instead of
  4.5 s; the picture about 1 s after the start.
- **The bar.** Advanced after each file: the five models, each texture, the
  two fonts, the three sound effects, the song: about 25 steps. Each step's
  share of the bar comes from these measurements (models 28 %, textures
  14 %, fonts 26 %, effects 12 %, song 15 %, the rest 5 %), so it moves
  evenly on an A4000D; with sound off the sound shares drop out. On a
  faster machine (the PiStorm) it simply runs faster.
- **The cost.** Each update is one frame: clear, two textured quads, the
  bar, the present. The budget is 0.3 s for all of them together (2 % of
  the load); measured before anything else is decided. No minimum time on
  screen: the picture never makes GLTron slower to start.
- **Code.** One small shared module (`src/video/loadscreen.c`): a
  `loadProgress(step)` call at the points where `GLTronLoadTimes` now
  measures; it draws through the game's own GL path, so it works the same
  on RadeonGL and PiStorm3D. `GLTronLoadTimes` stays as the measuring aid.

## Must hold

- **The time demo** (`GLTron -T`) keeps its numbers: its clock starts after
  loading. `GLTronShot=N` counts presented frames, so it must count only the
  game's frames, or frame 110 would be a different picture than in every
  earlier comparison.
- **Every screen size.** A draws like the menu, so at 16:9 it shows what the
  menu shows. The menu itself stretches its background and logo at 16:9
  today (1280 x 720: the logo 800 x 150 instead of 4:1); see question 3.
- **The screen restart** from the menu (Screen Size, Windowed, Display
  sync) loads the art and the fonts again: 5.5 s of black today. The same
  loading picture can cover it (question 2).
- **RadeonGL and PiStorm3D**, display sync on and off.
- **Paula sound** starts with the song, after loading, as today.

## Open questions (with a recommendation each)

1. **Look: A (the menu's picture) or B (the dark arena)?**
   Recommended: A. It is the game's own picture, leads straight into the
   menu, and needs the least code.
2. **Show it at the screen restart too?** Recommended: yes, the same
   picture; the restart's 5.5 s of black is the same wait.
3. **16:9: keep the menu's stretched look, or keep the aspect (the
   picture cropped at top and bottom, the logo 4:1) for the menu and the
   loading screen together?** Recommended: keep the aspect for both, as a
   separate small change after the loading screen.
4. **Text: none, or the step's name** ("models", "textures", "fonts",
   "sounds", "music") in the menu font? The font is itself one of the
   slowest loads (3.6 s) and would be there only for the last third.
   Recommended: no text; the bar says enough.
5. **Make loading shorter as well** (binary models, decoded textures)?
   Recommended: yes, as its own item after this one, starting with a
   measurement of where a texture's 0.8 s goes.

## Decided (the user, 2026-11-28)

1. Look A, the menu's own picture with the orange trail.
2. The same picture at the screen restart.
3. 16:9: keep the aspect for the menu and the loading screen together, as
   a small change after the loading screen.
4. No text: the bar only.
5. Shorter loading as its own item afterwards, starting with a
   measurement of where a texture's 0.8 s goes.
