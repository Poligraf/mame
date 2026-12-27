/* Pandory DX CRT build: the game's own 15 kHz mode, drawn 1:1. See crtvideo.c. */
#ifndef CRTVIDEO_H
#define CRTVIDEO_H

/* 1: the CRT now shows a mode made for this game; draw *w x *h pixels. 0: not on a CRT (or refused): use SDL as usual. */
int crtvideo_begin(int gamew, int gameh, double hz, int upright, int *w, int *h);
/* XRGB8888, *pitch in bytes; ordinary cached memory */
void *crtvideo_frame(int *pitch);
void crtvideo_show(void);
void crtvideo_end(void);

#endif
