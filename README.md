# GLTron for AmigaOS

GLTron 0.70 (Andreas Umbach and contributors, GNU GPL version 2) for
AmigaOS 3.x as a `minigl.library` 29.1 client. Every GL call goes through
the library's dispatch interface (ABI 5), so the same program runs on any
`minigl.library` 29.1: RadeonGL on a Radeon 9200 (R200) behind a PCI
bridge, PiStorm3D on a PiStorm's VideoCore.

The game, its scripts, models, art and music are GLTron 0.70 unchanged,
apart from the Amiga defaults (640 x 480 on a screen of its own). The
upstream `README` is the game's own documentation.

Status: 0.1, first version. See "State" below.

## Requirements

- AmigaOS 3.x, a 68020 or better **with an FPU** (the build is 68060 code;
  it also runs on Emu68, which reports a 68040)
- `minigl.library` 29.1 (dispatch ABI 5): RadeonGL 0.11 or PiStorm3D
- AHI for sound (unit 0); without it the game runs silent
- lowlevel.library (optional) for a joystick or CD32 pad in the joystick
  port

## Running

Everything sits beside the program: `GLTron`, `data/`, `art/`, `scripts/`,
`music/`. Settings are saved to `GLTron.prefs` in the same drawer.

    GLTron            the game
    GLTron -i         in a window on the Workbench
    GLTron -1 / -3    320 x 240 / 640 x 480 (-2, -4 to -7: the other sizes)
    GLTron -s         no sound
    GLTron -T         the timedemo once, its frame rate, then quit

Ctrl-C or the window's close gadget end it cleanly (the settings are
saved).

## Building

    gmake            dist/GLTron: the program and its files
    gmake clean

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
| `amiga/audio_amiga.c` | `nebu/audio/*.cpp`, `src/audio/sound_glue.cpp` | AHI: engines and the recognizer in 3D, crashes |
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

`tools/hw/gltron_run.py <tag> [args]` runs it on a real Amiga through
AmiAgent (files in `Work:GLTron` only).

## State (0.1, 11 November 2026)

Timedemo (`GLTron -T`), 640 x 480, default detail:

| Machine | minigl.library | fps |
|---|---|---:|
| A4000D, 68060/50, Radeon 9200 behind a Mediator | RadeonGL 0.11 | 10.8 |
| A1200 PiStorm CM4 (Emu68) | PiStorm3D 30.0 | 61.9 |

On the A4000D the first build ran at 1.7 fps. The port draws the same
picture with less work: explosion fragments in one batch per material (not
a matrix push per triangle), shockwave rings as one strip (not 25
sub-pixel strips), the light cycle models locked and cached on the card
and the trails streamed (RadeonGL's static and dynamic arrays
extensions), Lua's garbage collected every 16th frame, AHI not opened while
sound is off. *Detail Options > Cycle Detail* "low" or "ugly" makes it
faster still (simpler cycle and explosion models).

Known:

- **Music** (the `.it` module) is not played yet; sound effects go through
  AHI but have not been heard on hardware yet.
- RadeonGL 0.11 draws the Recognizer's outline (`glPolygonMode(GL_LINE)`)
  filled; the RadeonGL build after 0.11 draws it right.
- PiStorm3D 30.0 refuses `GL_NORMALIZE` and `GL_LINE_SMOOTH` (GLTron skips
  them there) and lights the back faces of arrays like front faces
  (`test/amiga/litcolor.c`).

Test aids: `GLTronShot=N` writes frame N as a BMP, `GLTronProfile=<file>`
samples the timedemo for RadeonGL's profiler (`tools/prof_report.py`),
`GLTronTune=<letters>` switches single changes off for A/B runs
(`amiga/include/gl_compat.h`), `gmake glcheck` builds `GLTronCheck`, which
names every GL call a library refuses.

## Licence

GNU General Public License version 2 or later, as GLTron (`COPYING`).
Lua 5.0 (`lua/`) is under its own MIT-style licence; stb_image
(`amiga/thirdparty/`) is public domain or MIT.

## Made with AI

This port was made with the help of AI. Claude, an AI model by Anthropic,
wrote the Amiga layer, the changes, the tests and this documentation.
