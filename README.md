# GLTron for AmigaOS

GLTron 0.70 (Andreas Umbach and contributors, GNU GPL version 2) for
AmigaOS 3.x as a `minigl.library` 29.1 client. Every GL call goes through
the library's dispatch interface (ABI 5), so the same program runs on any
`minigl.library` 29.1: RadeonGL on a Radeon 9200 (R200) behind a PCI
bridge, PiStorm3D on a PiStorm's VideoCore.

The game, its scripts, models, art and music are GLTron 0.70 unchanged,
apart from the Amiga defaults (640 x 480 on a screen of its own). The
upstream `README` is the game's own documentation.

Status: 1.0. See "State" below.

Source and releases: https://github.com/bubbob42/GLTron

## Requirements

- AmigaOS 3.x, a **68040 or 68060 with FPU** (the build is 68060 code: a
  68881/68882 lacks some 2,000 of its FPU instructions; it also runs on
  Emu68, which reports a 68040)
- `minigl.library` 29.1 (dispatch ABI 5): RadeonGL 0.11 or PiStorm3D
- Sound: the Amiga's own Paula chip (the default), or AHI (unit 0) for a
  sound card; without either the game runs silent
- lowlevel.library (optional) for a joystick or CD32 pad in the joystick
  port

## Installing

The release archive `GLTron.lha` holds one drawer, `GLTron`: double-click
`Install` there. The Installer (AmigaOS 3.2's, V44) checks for a 68040 or
68060 with FPU, asks where GLTron should go (`Work:` by default; a NOVICE
is asked nothing) and makes a drawer `GLTron` there unless one exists,
copies the program, its data drawers and `GLTron.guide` into it, gives
the drawer GLTron's icon when it has none, keeps an older installation's
`GLTron.prefs`, and says on its closing page whether a minigl.library is
in LIBS:. `GLTron.guide` is the manual.

## Running

Everything sits beside the program: `GLTron`, `data/`, `art/`, `scripts/`,
`music/`. Settings are saved to `GLTron.prefs` in the same drawer.

    GLTron            the game
    GLTron -i         in a window on the Workbench
    GLTron -1 / -3    320 x 240 / 640 x 480 (-2, -4 to -7: the other sizes)
    GLTron -s         no sound
    GLTron -P / -A    sound through Paula / AHI for this run (Audio >
                      Sound Output keeps the saved choice)
    GLTron -T         the timedemo once, its frame rate, then quit
    GLTron -T -B      the play benchmark once instead: a round under the
                      game's own rules, every cycle driven by the computer

Ctrl-C or the window's close gadget end it cleanly (the settings are
saved).

## Building

    gmake            dist/GLTron: the program and its files
    gmake clean
    gmake release-stage   the release drawer as dist/Release/GLTron
    gmake release-dist    release/GLTron.lha + release/GLTron.readme (the
                          committed tree: the archive's Source drawer is
                          git archive HEAD)
    gmake release-test    the archive from an uncommitted tree, as a test

The release (`tools/make_release.sh`): the Installer `package/Install`,
the manual `guide/GLTron.guide`, the icons (GLTron's program and drawer
icons by Mason, `icons/`; the text icon from `tools/make_icons.py`;
AmigaOS 3.2's Install and AmigaGuide icons through
`tools/make_install_icon_os32.py` and `tools/make_guide_icon.py`), placed by `tools/set_icon_pos.py`; Amiga LhA
under vamos packs it in parts (`tools/join_lha.py`), checks every member's
protection bits (`tools/check_lha_bits.py`) and tests it again.

Needs `m68k-amigaos-gcc` (libnix) and, beside this repository, RadeonGL's
`sdk/minigl-29.1` (the MiniGL 29.1 client SDK) and `sdk/ahi` (AHI's
headers); `MGL_SDK=` and `AHI_INC=` point elsewhere.

## What the port changes

SDL is replaced by a small Amiga layer in `amiga/`; GLTron's own code
compiles as it is, through shim headers named `SDL.h` and `SDL_opengl.h`
(`amiga/include/`). Changes inside GLTron's files are marked
`GLTRON_AMIGA`.

| File | Replaces | Does |
|---|---|---|
| `amiga/main_amiga.c` | | FPU check, a 512 KB stack of its own, one way out (`exit` closes GL first), Ctrl-C handling, numbers in the C locale |
| `amiga/system_amiga.c` | `nebu/base/system.c`, `nebu/input/input_system.c` | main loop, millisecond clock, keyboard (the user's keymap), mouse |
| `amiga/video_amiga.c` | `nebu/video/video_system.c` | the MiniGL context on a screen or in a window, screenshots as BMP |
| `amiga/audio_amiga.c` | `nebu/audio/*.cpp`, `src/audio/sound_glue.cpp` | the mixer: engines and the recognizer in 3D, crashes, the music (libxmp-lite); out through Paula or AHI |
| `amiga/thirdparty/libxmp-lite/` | SDL_sound, MikMod | the music: libxmp-lite 4.7.4 (MIT), plays the Impulse Tracker song |
| `amiga/snd_paula.c`, `amiga/snd_int68k_gas.s` | | sound straight to Paula: Frank Wille's driver from the Amiga port of Quake |
| `amiga/joy_amiga.c` | SDL joystick | lowlevel.library, joystick port only |
| `amiga/directory_amiga.c` | `nebu/filesystem/directory.c`, `findpath.c` | drawer lists, `MakeDir` |
| `amiga/stb_image_impl.c` | libpng, zlib | PNG textures (stb_image, public domain) |

The 29.1 SDK has no `glVertex2i`, `glLightModeli`, `glColor3d` or stencil
calls; `amiga/include/gl_compat.h` maps the first three onto the float
calls. There is no stencil buffer: GLTron's own fallback then draws the
shadows without it.

## Tests

    gmake autotest T=TimedemoNull

runs the timedemo in FS-UAE against RadeonGL 0.11 and its null card (every
command the GPU would read is checked), at 640 x 480 and 320 x 240. It
boots a copy of RadeonGL's autotest disk (`fsuae/local/`, not in git).

    gmake autotest T=TimedemoPixAB7
    tools/pixab.sh build/frames/ab 140 170 200 250 300 340 370

dumps seven frames of the timedemo from `GLTronOld` and from `GLTron`
(`TimedemoPixAB7N`: from `GLTronNew`, a build under test) and compares the
pictures, rendered by RadeonGL's `r200view`.

    cc -std=gnu99 -O0 -ffp-contract=off -DGLTRON_AMIGA -Inebu/include \
       test/host/ai_prefilter.c nebu/base/vector.c -lm -o build/ai_prefilter
    build/ai_prefilter 30000000 1

checks the AI's segment skip on the host against GLTron's own
intersection code; `test/host/intersect_same.c` checks the written-out
intersection against a verbatim copy of the original, bit for bit.
`gmake autotest T=TimedemoTrailCheck` rebuilds every trail from scratch
each frame beside the kept one and compares them byte for byte
(`GLTronTune=J`). `gmake expdump` and `T=TimedemoExpDump` dump the
explosion's view tests for `test/host/exp_cull.c`.
`T=TimedemoPlay` runs the play benchmark on the null card (with the trail
check), `T=TimedemoPlayPixAB` compares five of its frames between
`GLTronRef` and `GLTronNew`. `test/host/crash_prefilter.c` checks the
crash test's prefilter against GLTron's own intersection code.

    gmake release-stage && gmake autotest T=GLTronInstallRun

runs the Installer unattended at NOVICE twice (a fresh drawer without a
minigl.library; again over it with a `GLTron.prefs` and the library),
once more from nothing at AVERAGE (the askdir page: the drawer `GLTron`
made inside `Work:`), plays the time demo with the INSTALLED program and opens the installed
guide in MultiView; the Installer's pages and the guide are grabbed
(`dist/Test/inst-*.ppm`, `guide-*.ppm`). `tools/check_installer.py`
lints the script.

`tools/hw/gltron_run.py <tag> [args]` runs it on a real Amiga through
AmiAgent (files in `Work:GLTron` only, every transfer in parts of at most
50 KB, each output deleted on the Amiga once fetched, a user's
`GLTron.prefs` kept aside for the run; `tools/hw/test_transfer.py` tests
that on the host); `tools/hw/drawer_check.py` puts
the release drawer and the installed one into RAM:GLT on a real
Workbench and opens both windows, to see the icon layout.

## State (1.0, 28 November 2026)

Timedemo (`GLTron -T`), 640 x 480, default detail, sound off:

| Machine | minigl.library | 0.1 | 0.2 | 0.3 | 0.4 |
|---|---|---:|---:|---:|---:|
| A4000D, 68060/50, Radeon 9200 behind a Mediator | RadeonGL 0.11 | 10.8 fps | 20.5 fps | 23.1 fps | 23.3 fps |
| A1200 PiStorm CM4 (Emu68) | PiStorm3D 30.0 | 61.9 fps | 109.5 fps | 115.9 fps | 111.8 fps |

0.2 and 0.3 measured side by side on the same day, alternating: A4000D
18.44 s against 16.36 s (-11.3%), PiStorm 3.41 s against 3.26 s (-4.4%).
With sound through Paula, 0.2 played it at 20.0 fps on the A4000D (sound
costs about 2.4% there). RadeonGL's 0.12 release candidate (the
Recognizer's outline drawn as lines, more draws kept on the card) runs
0.3 at 24.9 fps and 0.4 at 25.2 fps.

0.3 and 0.4 side by side (13 November, alternating): A4000D 16.41 s
against 16.25 s (-1.0%: the timedemo's trails stay short, so the crash
test's prefilter and the trail changes find little to save; 0.4 sends
12% fewer bytes to the card there); PiStorm 3.33 s against 3.38 s, the
same within that evening's noise (5% between runs, the PiStorm some 3%
slower than in the afternoon), as 0.4's savings on the card are
RadeonGL's.

Play benchmark (`GLTron -T -B`): the game's own rules (arena 720, speed
8.5, the camera behind the cycle), all four cycles driven by the
computer from a fixed seed, 40 ms of game time a frame; the round lasts
1,857 frames. A4000D, RadeonGL 0.11, sound off: 0.3 26.4 fps, 0.4 27.6
fps (-4.4%; 70.39 s against 67.28 s, alternating runs).

On the A4000D the first build ran at 1.7 fps. The port draws the same
picture with less work: explosion fragments in one batch per material (not
a matrix push per triangle), shockwave rings as one strip (not 25
sub-pixel strips), the light cycle models locked and cached on the card
and the trails streamed (RadeonGL's static and dynamic arrays
extensions), Lua's garbage collected every 16th frame, AHI not opened while
sound is off. *Detail Options > Cycle Detail* "low" or "ugly" makes it
faster still (simpler cycle and explosion models).

New in 0.7: the Installer makes a drawer `GLTron` in the drawer you choose
(Work: by default), unless one is there already (an older installation:
it goes into it and keeps the settings) -- Reflector's form. Before, the
drawer chosen was the installation itself, so choosing Work: put GLTron's
files straight into Work:.

New in 1.0:

- **A loading screen** in the game's own picture: the menu's background
  and logo, with a light-cycle trail in player 1's orange growing along the
  bottom as the files load (`src/video/loadscreen.c`; concept and
  measurements: `docs/Concept-LoadingScreen-2026-11.md`). Before, GLTron
  showed nothing for 4.5 s on the A4000D (the models loaded before the
  screen opened) and then a black screen for 9.6 s. Now the screen opens
  first, the background and the logo load first, and the picture is up
  after 1.3-1.4 s; the menu then appears on the same picture. MEASURED on
  the A4000D (RadeonGL 0.20): the menu at 10.0 s with sound off (10.1
  before), 13.6 s with sound (14.0); the 19-20 frames cost 52-57 ms
  together. A screen restart from the menu (Screen Size, Windowed, Display
  sync) shows the same picture while it loads the art and fonts again. The
  time demo is unchanged: frame 110 has the same checksum as 0.10's, with
  RadeonGL and with PiStorm3D (on the PiStorm everything loads in 1.1 s).
- **The credits screen** names the Amiga port.
- Tools: the hardware runners delete each output on the Amiga once it is
  fetched, keep a user's `GLTron.prefs` aside for a run and put it back
  (tested on the PiStorm: back byte for byte), and `GSUM=1` compares frames
  by a checksum instead of fetching a 900 KB BMP.

New in 0.10: the 16:9 screen sizes fit the screen. 0.8 and 0.9 laid the
views out in square fields of the screen's width / 32 (GLTron 0.70's
`initDisplay`), so 1280 x 720 got a 1280 x 960 view: its top 240 rows lay
off the screen and the player's cycle sat too high (seen first on the
PiStorm). Now the field down is the height / 24, never larger than the
one across. Checked for all eleven sizes and every split layout: 4:3 and
1280 x 1024 get exactly the views they had (timedemo frame 110 at
640 x 480 byte-identical to 0.9's on the A4000D), and a 16:9 screen now
really shows more at the sides, as 0.8 promised. Only the other players'
cycles glow, never the player's own: that is GLTron 0.70's design, not a
missing light.

New in 0.9: a screen restart that would open the same screen again keeps
the screen (Shadow Type: no minigl.library has a stencil buffer). On the
PiStorm every new screen of GLTron's own present costs memory PiStorm3D
30.0 never gives back -- after about five, drawing collapses (MEASURED,
see "Known" below). The guide's Known limits tells PiStorm users to
restart GLTron after several screen changes. Restart tests now use
Display sync (`test/auto/MenuRestart`) and screen sizes
(`test/auto/VideoRestart`: six changes, no memory lost).

New in 0.8:

- **Music**: GLTron's song (an Impulse Tracker module, 12 channels) is
  played by libxmp-lite 4.7.4 (MIT, `amiga/thirdparty/libxmp-lite/`)
  inside GLTron's mixer, through Paula or AHI, nearest-sample, on by
  default as upstream; Audio > Music, Music Volume and Song work. MEASURED
  on the A4000D (68060/50, Paula at 22,168 Hz): 8.7 ms mean, 14.2 ms at
  most, for each 46.2 ms of music -- about 19% of the CPU while it plays
  (the user chose to keep 22 kHz stereo). A profile of the sound process
  (`GLTronProfileMixer=1`): libxmp's mixer 27%, play_frame 11%, softmixer
  10%, GLTron's MixBuffer 13%, exec 9%. The first 64 buffers are
  byte-identical on the A4000D's 68060 and FS-UAE's 68040
  (`test/auto/TimedemoMusic`).
- **No crash when a menu item opens the screen again** (Shadow Type, the
  sizes, Windowed, Display sync): 0.7's input loop kept reading the closed
  window's port after the key's callback had restarted the screen (Guru
  80000003 on the A4000D). `test/auto/MenuRestart` chooses Shadow Type with
  keys in the real menu: the new build goes on, 0.7 takes the emulated
  machine down. `tools/hw/menu_restart.py` does the same on a real Amiga.
- **16:9 screen sizes**: 640 x 360, 854 x 480, 1280 x 720, 1920 x 1080
  (1280 x 720 opened on the A4000D's Radeon). GLTron's 4:3 look is kept
  exactly (seven frames byte-identical to 0.7); a wider screen shows more
  at the sides.
- Test aids: `GLTronAt="N lua"` (a menu item's action after the time
  demo's frame N), `GLTronQuitAfter=<s>`, `GLTronMusicDump=<file>`.

New in 0.6: GLTron's program and drawer icons, drawn for the port by
Martin "Mason" Merz (they replace 0.5's icons rendered from the light
cycle; `tools/make_icons.py --cycle DIR` still makes those).

New in 0.5 (the same picture: the time demo and the play benchmark run
without display sync, so their figures compare with 0.4's):

- **A release drawer**: the Installer (AmigaOS 3.2's, V44; see
  "Installing"), GlowIcons for the program, its drawer and the manual,
  placed on one grid, and `GLTron.guide`, the AmigaGuide manual.
- **Display sync** (Video > Screen Options, `settings.display_sync`; the
  form of GLQuake for R200's): off, vertical sync (the default: each
  picture shown once the beam has left it, no tearing), three buffers by
  panning or by ChangeScreenBuffer (RadeonGL 0.12). A4000D, RadeonGL 0.12:
  vertical sync costs 0.6% of the time demo and 1.4% of the play
  benchmark, three buffers by panning 4 to 5%, by ChangeScreenBuffer 24%.
- On the PiStorm, PiStorm3D 30.0 ignores sync below VideoCore.card 2.0,
  so with display sync on GLTron presents its frames itself (Doom 64's
  way): a screen twice as tall, each frame copied into the hidden half and
  shown at the blank, at the game's own task priority. 56 to 58.5 fps on
  a 60 Hz output, every frame in sync.
- The start-up check asks for a 68040 or 68060 with FPU (it let a 68881
  through, which lacks some 2,000 of the build's FPU instructions).
- `docs/Concept-DisplaySync-2026-11.md`: the design and every measurement.

New in 0.4 (the same game and picture: the play benchmark's checksum of
every trail and FS-UAE null card frames compared, timedemo and play
benchmark, the command checker clean):

- **The play benchmark** (`-T -B`). It found what the timedemo hid: in a
  round of real length the computer players' look-ahead and the crash
  test take 16% of the A4000D's frame (3.7% in the timedemo).
- The crash test (every cycle's move against every trail segment, every
  physics step) skips walls that lie clear of the move: more than a margin
  beyond its box, the margin some 20 times the worst rounding of GLTron's
  intersection maths; walls under one unit long are always tested. A host
  test runs the game's own code on 190 million random and worst-case
  walls: no skip ever changed a result. A4000D play: -3.8%.
- A trail's finished part stays on the card from 16 vertices on (was 64),
  and the trail's shadow keeps its finished part there too, as the cycle
  shadows do since 0.3. A4000D play: -1.9%; bytes sent to the card in the
  round -35%, in the timedemo -12%.
- Measured and left out: the computer players' trail segments in boxes
  of eight (28% fewer tests, no gain on the 68060).

New in 0.3 (the same picture again: FS-UAE null card frames compared
with 0.1, byte for byte, the command checker clean):

- The cycle and Recognizer shadows are kept on the card under RadeonGL
  0.11. It keeps a static draw only in a lit or a textured layout, so the
  shadows are now drawn textured: a 1 x 1 black opaque texture and a black
  colour array. Black stays black in every texture mode, so the picture
  cannot change. Bytes sent to the card per timedemo: 10.9 MB -> 5.1 MB;
  A4000D -6.8%.
- Explosion: each fragment's flight direction is added up once when the
  model loads (the same float sum as before, so the same bits), not every
  frame; that drops a divide per fragment. The view plane that left the
  last fragment out is tried first.
- The computer players' intersection maths is written out, multiplications
  by 1 dropped (exact: a host test finds no bit different from the
  original in 40 million cases), and the four rays share one test of the
  wall. Explosion and AI together: A4000D -4.8%.
- Trails: segments already closed are kept from frame to frame and only
  new ones are built (a test mode rebuilds every trail from scratch beside
  it: 1,000 meshes, no byte different). In long rounds the kept part also
  stays on the card (RadeonGL's arrays tag). The main gain on the PiStorm.
- Upstream bug fixed: the trail buffers held 1,000 indices, about 154
  turns, and a long round wrote past them; they now hold the whole trail.
- On the PiStorm the crash point can move by a last bit: Emu68 computes
  the 68060's single-precision maths in double precision, so code that is
  exact on a 68060 rounds differently there. Not visible.

New in 0.2:

- **Detail Options > Explosion Detail** (full / medium / low): the
  explosion's fragments from a simpler cycle model. "full" (the default)
  looks as before. Measured on the A4000D before the culling below: full
  11.2 fps, medium 15.2, low 18.9.
- The same picture with less work: a trail's geometry is built once a frame
  (the shadow pass reuses it), its buffers are allocated once, the sound
  mixer skips silent voices. Pixel-identical to 0.1 (FS-UAE null card).
- Explosion fragments wholly outside the view are no longer sent. The
  fragments fly up to 30 units out, and in the timedemo 70% of them never
  reach the screen. A triangle beyond one edge of the view gives no pixel,
  so the picture is the same. In the timedemo the commands sent to the
  card fall by 59%; the PiStorm gets 101 to 109 fps.
- The shadows come from a copy of each model with every position once.
  The models hold a position once for every normal it meets: the high
  cycle's 686 positions are 3,451 vertices, and a shadow needs no normals.
  RadeonGL 0.11 now sends 65% fewer vertex bytes. The PiStorm gets 96 to
  101 fps. Pixel-identical (FS-UAE null card frames 60, 150, 250 and 330;
  PiStorm frame 200).
- The computer players look along four rays against every trail segment,
  twice a frame. Segments far to one side of a ray, behind it, or beyond
  the nearest wall found so far are now skipped. GLTron's intersection
  maths is single precision and can be off by a few units, so a segment
  is skipped only when it lies more than 31 units clear (in the default
  arena). A host test runs the game's own code on 90 million random and
  worst-case segments: no skip ever changed a result. The timedemo plays
  exactly as before (FS-UAE null card, seven frames compared; PiStorm
  frame 200). PiStorm: 109 to 110 fps (1%, near the noise there).
- **Audio > Sound Output** (Paula / AHI), Paula by default: the mix goes
  straight to the Amiga's own sound chip through Frank Wille's Paula
  driver from the Amiga port of Quake, 8-bit stereo at 22 kHz. On the
  A4000D, sound costs 2.4% of the timedemo through Paula and 4.2% through
  AHI (its Paula driver). Switched live in the menu; Paula's channels
  taken by another program: AHI instead.
- Upstream bugs fixed: the AI's turn timer started from uninitialised
  memory, so the first round could play differently from run to run; the
  model loader kept about 11 MB of lookup tables it no longer needed.
- PiStorm3D: models and trails in immediate mode (its normal arrays light
  everything with the first normal): 88 fps, smooth-lit models.

Known:

- RadeonGL 0.11 draws the Recognizer's outline (`glPolygonMode(GL_LINE)`)
  filled, a solid red block; GLTron's look is a black body under a red
  wireframe. RadeonGL's 0.12 release candidate draws it right.
- PiStorm3D 30.0 refuses `GL_NORMALIZE` and `GL_LINE_SMOOTH` (GLTron skips
  them there), ignores two-sided lighting and outlines quads with their
  diagonals.
- PiStorm3D 30.0 leaks on every new context drawing into a program's own
  bitmap (GLTron's own present, display sync on): MEASURED 2026-11-14,
  16,704 bytes of Amiga memory per screen restart, and after about five
  restarts the drawing collapses (100 frames: 2.3 s, then 3.1 s, then
  39.8 s); with the library's own screen (display sync off) nothing is
  lost. GLTron keeps the screen when a restart would open the same one
  (Shadow Type), and the guide tells PiStorm users to restart GLTron after
  several screen changes.

Test aids: `GLTronShot=N` writes frame N as a BMP (with `GLTronShotSum`
set: its checksum into the log instead), `GLTronLoadTimes` prints each
loading step's time, `GLTronLoadShot=N` writes the Nth loading-screen frame,
`GLTronNoLoadScreen` loads in the same order without drawing it,
`GLTronProfile=<file>`
samples the timedemo for RadeonGL's profiler (`tools/prof_report.py`),
`GLTronSync=N` sets the display sync for a run (the time demo runs
without it otherwise), `GLTronTune=<letters>` switches single changes off for A/B runs
(`amiga/include/gl_compat.h`), `gmake glcheck` builds `GLTronCheck`, which
names every GL call a library refuses.

## Credits

- Andreas Umbach and contributors: GLTron.
- **Frank Wille**: the Paula sound driver (`amiga/snd_paula.c`, adapted)
  and its audio interrupt (`amiga/snd_int68k_gas.s`, unchanged), from his
  Amiga port of Quake; the interrupt with changes by Matt Hey.
- **Martin "Mason" Merz**: the GLTron program and drawer icons, drawn for
  this port (`icons/GLTron.info`, `icons/GLTronDrawer.info`). The Install
  and AmigaGuide icons are AmigaOS 3.2's own (his artwork too); the text
  icon's GlowIcon is from his AmigaOS 3.2 icon pack, by his permission.

## Licence

GNU General Public License version 2 or later, as GLTron (`COPYING`).
Lua 5.0 (`lua/`) is under its own MIT-style licence; stb_image
(`amiga/thirdparty/`) is public domain or MIT; libxmp-lite 4.7.4
(`amiga/thirdparty/libxmp-lite/`, Claudio Matsuoka and Hipolito Carraro
Jr) is under the MIT licence (its `README`).

## Made with AI

This port was made with the help of AI. Claude, an AI model by Anthropic,
wrote the Amiga layer, the changes, the tests and this documentation.
