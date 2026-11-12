# Concept: sound straight to Paula (November 2026)

Status: decided 2026-11-12 (the user's answers below), built the same day.

**Decisions:** Frank Wille's driver (his `snd_paula.c` and audio
interrupt from the Amiga port of Quake, credited), not `audio.device`
CMD_WRITE chaining; **Paula is the default**; 8-bit on 2 channels; Paula's
channels taken: fall back to AHI. The sections below are the concept as
it was reviewed; "How" describes the `audio.device` variant that was not
chosen. What was built: `amiga/snd_paula.c` and `amiga/snd_int68k_gas.s`
(unchanged from RadeonGL's GLQuake), the mixer writing ahead of Paula's
play position (`amiga/audio_amiga.c`), the switches `-P` / `-A` (single
letters: GLTron's switches are letters).

## Why

GLTron sends its sound through AHI. On the A4000D (AHI set to its Paula
driver, 22 kHz) the timedemo measured, with opt12 on RadeonGL 0.11:

| Run | Time | Cost |
|---|---:|---:|
| sound off (`-s`) | 18.36 s | |
| AHI open, every voice skipped (fxVolume 0) | 19.20 s | +4.6% |
| AHI open, every voice mixed, silence sent | 19.30 s | +5.1% |

GLTron's own mixing costs 0.6%. The other 4.6% is AHI: it takes GLTron's
finished 16-bit stereo stream and works on it again in software (its own
mixing, then the conversion for Paula in its Paula driver). Paula can play it straight
from chip RAM through `audio.device`, with no second mixer in between.
GLQuake has offered "Paula or AHI" since 2026-11 (Options > Sound
Options).

## What the player sees

One more row in the Audio menu:

    Audio
      Music          on
      Sound FX       on
      Sound Output   AHI          <- new: AHI / Paula
      Music Volume   50%
      FX Volume      20%
      Song           revenge_of_cats

- **AHI**: as now. Every sound card, the user's AHI mode and rate.
- **Paula**: the Amiga's own chip, 8-bit stereo at 22 kHz, and less work
  for the CPU.

The change takes effect at once: the sound process restarts on the other
output. `GLTron.prefs` keeps the choice (`settings.soundOutput`).
`GLTron -paula` and `GLTron -ahi` choose for one run without saving it,
for tests and for the hardware runner.

If Paula's channels are taken (another program holds them), GLTron says
so once and falls back to AHI. If AHI is missing too, it runs silent, as
it does now.

## How

- The mixer process stays; only its output end changes. MixBuffer
  already clamps to 16 bits. For Paula it writes the high bytes into two
  8-bit buffers, left and right, in chip RAM (MEMF_CHIP, 2 x 2 x 1 KB).
- `audio.device` is used through its own commands: ADCMD_ALLOCATE for one
  left and one right channel (allocation map 3, 5, 10, 12), then CMD_WRITE
  with two requests queued per channel, so the device chains the buffers
  without a gap. Both channels start with one CMD_START, so they stay in
  step: same period, same length.
- No register writes and no interrupt code of GLTron's own. GLQuake's
  driver (Frank Wille's `snd_paula.c`) writes Paula's registers itself
  from an interrupt. It needed two fixes on the 68060: FPU use in the
  interrupt ended in guru BF00 0002, and the wrong vector was restored on
  exit. With `audio.device` doing the DMA, neither can happen here.
- Rate: period = clock / 22050, rounded down as in Frank Wille's driver:
  160 on PAL (22,168 Hz, measured in FS-UAE) and 162 on NTSC
  (22,096 Hz), well clear of Paula's limit near 28 kHz on 15 kHz screens.
  The mixer runs at the period's real rate, so pitch stays right.
- Paula's low-pass filter (the power LED) is left as the user set it.

Expected gain: most of the 4.6% on the A4000D. On a PiStorm the CPU is
fast, so the gain is small there; Paula sound works there too.

## Open questions (with a recommendation each)

1. **Driver: `audio.device` (recommended) or Paula's registers directly,
   as GLQuake does?** `audio.device` costs the same CPU time for buffers
   of 1,024 frames (one reply every 46 ms), stays system-conformant, and
   brings no interrupt code of ours.
2. **Default: AHI (recommended) or Paula?** AHI is the output that works
   with every card, the user's Prisma Megamix included. Paula is the
   fast choice, one menu row away.
3. **Quality: 8-bit, 2 channels (recommended) or 14-bit on 4 channels?**
   14-bit (the volume-64 + volume-1 pairing) sounds cleaner but needs all
   four channels, a calibration table and twice the conversion.
   GLTron's engine hum and crashes are fine in 8 bits.
4. **Taken channels: fall back to AHI (recommended) or stay silent?**
