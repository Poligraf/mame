/* Shrinking a game that has more lines than a TV can show (Pandory DX CRT build). Pure functions: tested on a PC.
 *
 * MAME's own software scaler picks the nearest line and drops the rest, and small letters lose their bars and dots. Here every
 * line counts: each output line is the mix of the game lines it covers, by how much it covers them. Plain mixing, not
 * mixing in linear light: that fills the holes in light letters on a dark ground.
 * Along the line nothing is scaled (one game pixel, one output pixel), in any of the eight orientations. */
#ifndef CRTSHRINK_H
#define CRTSHRINK_H
#include <stdint.h>

typedef struct
{
	const void *base;				/* first game pixel */
	int bpp;						/* 16: index into pal; 32: XRGB8888 */
	const uint32_t *pal;			/* XRGB8888 */
	int first;						/* offset in pixels of the pixel that goes top left on the screen */
	int xstep;						/* pixels from one screen column to the next: 1, -1, rowpixels or -rowpixels */
	int ystep;						/* pixels from one game line to the next, down the screen */
	int lines;						/* game lines */
} crt_source;

#define CRT_RB	0x00ff00ffu
#define CRT_G	0x0000ff00u

static uint32_t crt_texel(const crt_source *s, int o)
{
	return s->bpp == 16 ? s->pal[((const uint16_t *)s->base)[o]] : ((const uint32_t *)s->base)[o];
}

/* output line j of h, w pixels */
static void crt_shrink_line(const crt_source *s, int j, int h, uint32_t *d, int w)
{
	/* the line covers j*lines/h to (j+1)*lines/h; the weights are 1/256 and always add up to 256 */
	int64_t a = (int64_t)j * s->lines, b = a + s->lines;
	int k = (int)(a / h), n = 0, used = 0, best = 0, i, x, wt[8], of[8];

	for (; (int64_t)k * h < b && k < s->lines && n < 8; k++)
	{
		int64_t p = (int64_t)k * h > a ? (int64_t)k * h : a, q = (int64_t)(k + 1) * h < b ? (int64_t)(k + 1) * h : b;
		wt[n] = (int)(((q - p) * 256 + s->lines / 2) / s->lines);
		of[n] = s->first + k * s->ystep;
		if (!wt[n]) continue;
		used += wt[n];
		if (wt[n] > wt[best]) best = n;
		n++;
	}
	wt[best] += 256 - used;

	if (n == 1)
	{
		for (x = 0; x < w; x++) d[x] = crt_texel(s, of[0] + x * s->xstep) & 0xffffff;
		return;
	}
	for (x = 0; x < w; x++)
	{
		uint32_t p = crt_texel(s, of[0] + x * s->xstep), rb, g, same = 1;
		uint32_t c[8];
		c[0] = p;
		for (i = 1; i < n; i++) { c[i] = crt_texel(s, of[i] + x * s->xstep); same &= c[i] == p; }
		if (same) { d[x] = p & 0xffffff; continue; }
		rb = 0x00800080u; g = 0x00008000u;
		for (i = 0; i < n; i++) { rb += (c[i] & CRT_RB) * wt[i]; g += ((c[i] & CRT_G) >> 8) * wt[i] << 8; }
		d[x] = ((rb >> 8) & CRT_RB) | ((g >> 8) & CRT_G);
	}
}
#endif
