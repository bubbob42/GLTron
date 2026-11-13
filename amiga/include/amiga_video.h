/*
 * amiga_video.h -- GLTron for AmigaOS: what the Amiga modules tell each
 * other (not part of nebu's interface).
 *
 * Copyright (C) 2026 Marcus Gerards. Part of GLTron for AmigaOS; licensed
 * like GLTron itself: GNU GPL version 2 or later (see COPYING).
 */

#ifndef GLTRON_AMIGA_VIDEO_H
#define GLTRON_AMIGA_VIDEO_H

struct Window;

/* video_amiga.c: the GL context's window (its IDCMP carries the input),
 * NULL while no context is open */
struct Window *Amiga_VideoInputWindow(void);
/* show (1) or hide (0) the pointer over the GL display */
void Amiga_VideoPointer(int visible);
/* mouse moves as deltas (1) or window positions (0) */
void Amiga_VideoDeltaMouse(int on);

/* panflip_amiga.c: the own present on PiStorm3D below VideoCore.card 2.0
 * (Doom 64's): a screen twice as tall, the frame copied into the half not
 * on display, the display panned onto it at the blank */
int PanFlip_Wanted(void);
int PanFlip_Open(int w, int h);
void PanFlip_Close(void);
struct Window *PanFlip_Window(void);
int PanFlip_Active(void);
void PanFlip_Present(int sync);
void PanFlip_Pointer(int hide);

/* system_amiga.c: keymap.library + timer.device */
int Amiga_SystemOpen(void);
void Amiga_SystemClose(void);

/* joy_amiga.c: lowlevel.library joystick in port 2 */
void Amiga_JoyOpen(void);
void Amiga_JoyPoll(void);
void Amiga_JoySetThreshold(float f);
void Amiga_JoyClose(void);

#endif /* GLTRON_AMIGA_VIDEO_H */
