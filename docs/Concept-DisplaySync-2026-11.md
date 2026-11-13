# Display sync for GLTron for AmigaOS (2026-11-13)

The user, 2026-11-13: "implement vsync through the night to avoid tearing"
and "see glquake for approaches at tearing/vsync". GLQuake for R200
(RadeonGL-GLQuake `gl_vidamiga.c`, 1.4) is the model.

## What tears

GLTron draws into a back buffer and `mglSwitchDisplay()` shows it. Without
sync RadeonGL copies the new picture into the shown one at once, wherever
the beam is: the upper part of the screen still shows the old frame, the
lower the new -- a tear line, worst when the camera turns.

## The four ways (GLQuake's Display sync)

| `settings.display_sync` | buffers | how a frame is shown | needs |
|---|---|---|---|
| 0 off | 2 | copied at once (may tear) | any |
| 1 vertical sync (default) | 2 | copied once the beam has left the picture (`mglEnableSync`) | RadeonGL 0.7+ |
| 2 3 buffers, panning | 3 | a screen three times as tall, `ScrollVPort` at the blank | RadeonGL 0.12+ |
| 3 3 buffers, flip | 3 | `ChangeScreenBuffer` at the blank | RadeonGL 0.12+ |

1 waits for the beam (up to a frame of the display, ~8 ms on average at
60 Hz); 2 and 3 do not wait unless two frames are already pending, so
they keep more of the frame rate -- with RadeonGL 0.12.

## In GLTron

- `scripts/config.lua`: `settings.display_sync = 1`.
- `scripts/menu.lua`: Video > Screen Options > **Display sync** (off /
  vertical sync / 3 buffers, panning / 3 buffers, flip); a change opens
  the screen again (`c_video_restart`, as Windowed does).
- `amiga/video_amiga.c`: before `mglCreateContext` (a screen of its own):
  `mglChooseNumberOfBuffers(2 or 3)`, for three the local variable
  `RadeonGLFlip` "pan" or "csb" (put back at exit, as GLQuake does); after
  it `mglEnableSync(mode == 1)`. The start line names the mode.
- The time demo and the play benchmark (`-T`, `-B`) run with 0, so their
  figures compare with every earlier one; `GLTronSync=N` sets the mode for
  a run (tests; `tools/hw/gltron_run.py GSYNC=n`).

## Checks

- FS-UAE null card (`test/auto/TimedemoSync`): each mode on 0.11 and on
  the 0.12 candidate -- no pixel changes, checker clean, the library's
  summary names the sync and the buffers.
- A4000D (`build/hw/a4_sync.sh`): the cost of each mode in the time demo,
  vertical sync in the play benchmark; the library log counts the presents
  that waited for the beam.
- PiStorm: what PiStorm3D 30.0 does with each mode (it may ignore them).
- Tearing itself is for the user's eyes on the real screen.

## Measured (2026-11-13)

FS-UAE null card, RadeonGL 0.11 and the 0.12 candidate: all four modes run,
frame 200 identical in every mode, checker clean.

A4000D, RadeonGL 0.12 (installed by the user that night), 640 x 480:

| mode | time demo | play benchmark | the library's log |
|---|---|---|---|
| 0 off | 15.20 / 15.23 s | 28.2 fps | no sync, 2 buffers |
| 1 vertical sync | 15.46 / 15.16 s (+0.6%) | 27.9 fps (-1.4%) | every present waited for the beam (CRTC, 480 lines) |
| 2 3 buffers, panning | 15.84 / 15.93 s (+4.4%) | 26.8 fps (-5.0%) | triple buffering on, panning in a helper task; ScrollVPort mean 2.0 ms |
| 3 3 buffers, flip | 19.02 / 18.64 s (+24%) | -- | ChangeScreenBuffer mean 21 ms, max 142 ms |

So vertical sync is nearly free on the Radeon (the card's command processor
waits, not the CPU): it stays the default. Flip is the slowest way there.

PiStorm (Doom 64's findings, 2026-11-13): PiStorm3D 30.0 turns sync and
multi-buffering off below VideoCore.card 2.0 (the newest public is 1.5) and
draws into the screen on display -- it tears whatever is asked. GLTron
takes over Doom 64's own present (`amiga/panflip_amiga.c`): with display
sync on, a screen twice as tall, the frame copied into the hidden half,
the display panned onto it at the blank (60 fps on a 60 Hz output, no
tearing). Display sync off keeps the library's own screen. Doom 64 raised
the pan's priority to 15 against missed refreshes, but its spin then
starved every task below it, and the user: "priority is dangerous" -- so
it runs at the game's own priority (a timer.device sleep before the pan
missed more refreshes than the plain spin: Doom 64, ABBA).

PiStorm CM4, PiStorm3D 30.0, VideoCore.card 1.5, 60 Hz HDMI (GLTron's port,
`build/hw/pi_sync.sh`): time demo without sync (the library's own screen)
3.25 s; with the own present 6.46 to 6.76 s -- 56 to 58.5 fps, all 378
frames presented in sync, 6 to 21 refreshes missed per run (work 9 ms,
copy 0.6 ms, pan wait 7.5 ms a frame on average). Frame 200 read back is
byte-identical with and without the own present.

## Decided

1. Default 1 or, with RadeonGL 0.12, three buffers? -- 1, the user's
   choice (2026-11-13): GLQuake's default, works on 0.11 too, and MEASURED
   nearly free on 0.12; three buffers cost more there (panning 4-5%, flip
   24%).
2. Should the time demo honour the setting? -- No: its figures must
   compare; `GLTronSync` covers the tests. (The recommendation, shipped in
   0.5; the user can still overrule it.)
