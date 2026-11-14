# Music for GLTron for AmigaOS (concept, 2026-11-13)

The user, 2026-11-13: "there is no music, too". The port has played the
sound effects since 0.1 but never the music: `Audio_LoadMusic` and its
friends keep the settings and stay silent (`amiga/audio_amiga.c`).
Audio > Music, the music volume and the song choice are already in the
menu.

## What there is to play

`music/song_revenge_of_cats.it`, GLTron 0.70's only song, is an Impulse
Tracker module (MEASURED from its header):

| | |
|---|---|
| title | "Revenge of the Cats" |
| channels | 12 |
| samples | 53 (52 of them 8-bit, none compressed), 573 KB |
| mode | samples only (no instruments), linear slides, stereo |
| length | 105 orders, 5,184 rows at speed 3 / tempo 135, about 4.8 minutes |

Upstream played it through SDL_sound and MikMod. Neither exists here.

## How (recommended): a module player in the existing mixer

GLTron's sound process already mixes 16-bit stereo at about 22 kHz and
sends it to Paula (8-bit, Frank Wille's driver) or to AHI. The music
becomes one more source in that mix:

- **libxmp-lite** (the Extended Module Player library cut down to MOD,
  S3M, XM and IT; MIT licence per its site, xmp.sourceforge.io, to be
  confirmed from the tarball's licence file; GPL-compatible either way).
  Plain C, built into GLTron by its GCC build like the rest.
- Its player renders a block of 16-bit stereo frames at the mixer's rate;
  the mixer adds the block to the effects before the 8-bit conversion
  (Paula) or the AHI buffer. Music volume scales the block.
- It runs in the sound process (priority 10, as the effects do), not in
  the game task: the game's frame time is untouched except for the CPU
  the player takes.
- The module is loaded once into memory (573 KB of samples plus the
  pattern data); it loops as upstream does.

Cost: 12 channels at 22 kHz. An estimate to be MEASURED: some 5% of a
68060 at 50 MHz without interpolation, more with it. On the PiStorm
(Emu68) it does not matter. The play benchmark and the time demo run with
sound off, so their figures stay comparable.

## Rejected

- **Rendering the song to samples at build time**: about 12.7 MB at
  22 kHz 8-bit stereo for 4.8 minutes, too much memory to load or to
  stream next to the game.
- **Converting it to a 4-channel Protracker MOD for Paula's own DMA
  (no CPU)**: 12 channels do not fit into 4, the music would change, and
  the effects need Paula's channels.
- **A home-made IT player**: IT has many effects; a library that already
  plays them right is less risk.
- **MikMod** (as upstream): larger, and libxmp-lite does the same job.

## Tests

- Host: libxmp-lite renders the song to a WAV on the Mac (the same C
  code); listened to and checked for length.
- FS-UAE: the time demo with music on, the mixer's buffer underruns
  counted (none allowed); with music off, the frames unchanged.
- A4000D: the cost in the time demo with music on against off
  (alternating runs), through Paula and through AHI. Hearing it is for
  the user.

## Decided (the user, 2026-11-13)

1. **Library**: libxmp-lite (4.7.4, its README carries the MIT licence).
2. **Interpolation**: none (nearest-sample).
3. **Default**: music on, as upstream.

## Built

- `amiga/thirdparty/libxmp-lite/` (the sources as released, compiled with
  `LIBXMP_CORE_PLAYER`, no depackers); `amiga/libgcc64.c` gives it the
  64-bit multiply this toolchain's empty libgcc lacks (Doom 64's).
- `amiga/audio_amiga.c`: the game task loads a song into a new context and
  swaps it in under `music_sem`; the mixer renders a buffer
  (`xmp_play_buffer`, looping) at the output's real rate and adds it scaled
  by the music volume. A change of output (Sound Output) starts the player
  again at the new rate from the same pattern.
- Test aid `GLTronMusicDump=<file>`: the first 64 buffers as rendered;
  `test/host/music_ref.c` renders the same on the host for a byte compare
  (`test/auto/TimedemoMusic`). MEASURED: the 68060 and FS-UAE agree byte
  for byte; the host drifts after ~90 samples because GLTron's -m68060
  code rounds every FPU result to double (fdmul and friends), while the
  host render equals libxmp built -m68020-60 (68881 extended precision),
  as EP_Impulsetracker's build showed (2026-11-14).
