/* Pandory DX CRT build: the game's own 15 kHz mode, drawn 1:1. See crtvideo.c. */
#ifndef CRTVIDEO_H
#define CRTVIDEO_H

/* 1: the CRT now shows a mode made for this game; draw *w x *h pixels. 0: not on a CRT (or refused): use SDL as usual. */
int crtvideo_begin(int gamew, int gameh, double hz, int upright, int *w, int *h);
/* XRGB8888, *pitch in bytes; ordinary cached memory */
void *crtvideo_frame(int *pitch);
/* draws the next picture with draw(param) and shows it, on another core: returns at once. Before anything the drawing reads is
 * changed or freed: crtvideo_wait(). */
void crtvideo_draw(void (*draw)(void *), void *param);
void crtvideo_wait(void);
int crtvideo_threaded(void);
void crtvideo_end(void);

#endif
