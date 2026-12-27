/* Per-game 15 kHz display timings (Pandory DX CRT build). Pure functions, no I/O: tested on a PC over MAME's whole list.
 *
 * Rules, in this order:
 *  1. The line frequency stays that of the box's own CRT mode (within 1%): a TV that shows the stock mode is never asked for
 *     another one.
 *  2. The mode has at least as many lines as the game. Lines are never dropped or squeezed while the game fits.
 *  3. The refresh is the game's own; it is lowered only as far as the game's lines need, and never under minhz.
 *  4. A game that does not fit even then is shrunk to as many lines as fit at minhz, 288 at most (the caller scales it, see
 *     crtshrink.h): the more lines, the better its text can be read.
 */
#ifndef CRTTIMING_H
#define CRTTIMING_H

typedef struct
{
	int clock;						/* kHz */
	int hd, hss, hse, ht;			/* pixels: shown, sync start, sync end, total */
	int vd, vss, vse, vt;			/* lines */
} crt_timing;

typedef struct
{
	double minhz;					/* lowest refresh the TV may be sent */
	int width;						/* picture width in percent of the stock mode's */
	int xshift, yshift;				/* pixels to the right, lines down */
} crt_options;

typedef struct
{
	crt_timing t;
	int x, y, w, h;					/* where the game goes in the mode */
	int shrunk;						/* 1: the game has more lines than the TV can show */
} crt_layout;

#define CRT_VSYNC		3			/* lines of vertical sync, as a TV signal has */
#define CRT_VBACK		14			/* fewest lines between sync and picture */
#define CRT_VFRONT		2			/* fewest lines between picture and sync */
#define CRT_VBLANK		(CRT_VSYNC + CRT_VBACK + CRT_VFRONT)
#define CRT_MAXLINES	288			/* what a 50 Hz TV picture has: a game that is shrunk gets these */
#define CRT_MAXWIDTH	1024		/* pixels in a line: for the TV only the length of the line counts, and that never changes */
#define CRT_CENTRE		138			/* lines from the start of sync to the middle of the picture (NTSC and 240p consoles) */

/* The box's own CRT mode (384x224, from its device tree): 15.8 kHz. The reference for every TV mode, also when the box is set to
 * another resolution. Its sync polarity is the display hardware's default (no polarity flags). */
static const crt_timing crt_stock = { 7840, 384, 416, 444, 496, 224, 232, 233, 245 };

static double crt_hfreq(const crt_timing *t) { return t->clock * 1000.0 / t->ht; }
static double crt_vfreq(const crt_timing *t) { return crt_hfreq(t) / t->vt; }
static int crt_round(double v) { return (int)(v + 0.5); }
static int crt_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* The gate in front of a TV: 15 kHz, 50 to 65 Hz, enough blank lines. Nothing else may be sent to the VGA/CRT output. It has to let
 * through everything crt_make() makes (at 50 Hz up to 297 lines). */
static int crt_safe(const crt_timing *t)
{
	return t->ht > 0 && t->vt > 0 && crt_hfreq(t) > 15550 && crt_hfreq(t) < 15950 && crt_vfreq(t) > 46.5 && crt_vfreq(t) < 65.5
		&& t->hd <= CRT_MAXWIDTH && t->vt - t->vd >= CRT_VBLANK && t->hss >= t->hd && t->hse > t->hss && t->ht > t->hse && t->vss >= t->vd && t->vse > t->vss && t->vt > t->vse;
}

/* The horizontal half. The pixel clock is a PLL divided by a whole number, and the kernel cuts it to whole kHz, so only
 * dividers that give whole kHz are used. Sync and porches keep the stock mode's share of the line. */
static int crt_horizontal(const crt_timing *stock, const long *pll, int npll, int w, const crt_options *opt, crt_timing *o)
{
	double hf = crt_hfreq(stock);
	double ideal = stock->clock * (double)w / stock->hd * 100.0 / opt->width;
	double bestdiff = 1e18, share, sfront, sback;
	int best = 0, i, d, blank, sync, front;

	for (i = 0; i < npll; i++)
		for (d = 1; d <= 256; d++)
		{
			long khz; double diff;
			if (pll[i] <= 0 || pll[i] % (1000L * d)) continue;
			khz = pll[i] / d / 1000;
			if (crt_round(khz * 1000.0 / hf) < w + w / 8) continue;		/* room for sync and porches */
			diff = khz > ideal ? khz - ideal : ideal - khz;
			if (diff < bestdiff) { bestdiff = diff; best = (int)khz; }
		}
	if (!best || bestdiff > ideal * 0.15) return -1;
	o->clock = best;
	o->hd = w;
	o->ht = crt_round(best * 1000.0 / hf);
	share = (double)o->ht / stock->ht;
	sync = crt_round((stock->hse - stock->hss) * share);
	blank = o->ht - w;
	if (sync < 1 || sync > blank - 2) return -1;
	sfront = stock->hss - stock->hd; sback = stock->ht - stock->hse;
	front = crt_round((blank - sync) * sfront / (sfront + sback)) - opt->xshift;
	front = crt_clamp(front, 1, blank - sync - 1);
	o->hss = w + front;
	o->hse = o->hss + sync;
	return 0;
}

/* gw x gh: the game as it is shown, after rotation. upright: a vertical game shown standing on a horizontal TV.
 * Returns 0 and fills *l, or -1 when no mode can be made. */
static int crt_make(const crt_timing *stock, const long *pll, int npll, int gw, int gh, double hz, int upright, const crt_options *opt, crt_layout *l)
{
	double hf;
	int mw, start, most;

	if (gw < 16 || gh < 16 || !stock->ht || !stock->vt || !stock->hd) return -1;
	l->w = gw; l->h = gh; l->shrunk = 0;
	while (l->h * 2 <= 240 && l->w * 2 <= CRT_MAXWIDTH) { l->h *= 2; l->w *= 2; }		/* tiny pictures: exact doubling */

	if (hz > 65) hz = 60;							/* faster than the stock mode's own 64.5 Hz */
	while (hz > 1 && hz < opt->minhz && hz * 2 <= 65) hz *= 2;		/* 30 Hz games: every picture twice */
	if (hz < opt->minhz) hz = opt->minhz > 60 ? opt->minhz : 60;

	hf = crt_hfreq(stock);
	most = (int)(hf / opt->minhz) - CRT_VBLANK;
	if (most > CRT_MAXLINES) most = CRT_MAXLINES;
	/* Galaxian hardware: MAME draws every dot three times along the line (768 for 256). One line per dot is the exact picture. */
	if (hf / (l->h + CRT_VBLANK) < opt->minhz && l->h % 3 == 0 && l->h * 2 > l->w * 5) l->h /= 3;
	if (hf / (l->h + CRT_VBLANK) < opt->minhz) { l->h = most; l->shrunk = 1; }
	if (l->w > CRT_MAXWIDTH) { l->w = CRT_MAXWIDTH; l->shrunk = 1; }

	/* an upright picture is 3:4 on a 4:3 screen: it takes 9/16 of the width */
	mw = upright ? (l->w * 16 / 9 + 7) / 8 * 8 : (l->w + 1) / 2 * 2;
	if (mw > CRT_MAXWIDTH) mw = CRT_MAXWIDTH;		/* l->w is never more: an odd shape, but a picture */
	if (crt_horizontal(stock, pll, npll, mw, opt, &l->t)) return -1;
	l->x = (mw - l->w) / 2;
	l->y = 0;

	hf = crt_hfreq(&l->t);
	l->t.vt = crt_round(hf / hz);
	if (l->t.vt < l->h + CRT_VBLANK) l->t.vt = l->h + CRT_VBLANK;
	/* the middle of the picture where a TV expects it; a longer frame has its middle later */
	start = CRT_CENTRE + (l->t.vt - 262) / 2 - l->h / 2 + opt->yshift;
	start = crt_clamp(start, CRT_VSYNC + CRT_VBACK, l->t.vt - l->h - CRT_VFRONT);
	l->t.vd = l->h;
	l->t.vss = l->t.vt - start;
	l->t.vse = l->t.vss + CRT_VSYNC;
	return 0;
}
#endif
