/* PC test of the line mixing (crtshrink.h) against a plain, exact reference, in all eight orientations. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/osd/sdl/crtshrink.h"
#define MAXP (640*640)
static uint16_t s16[MAXP]; static uint32_t s32[MAXP], pal[4096];
int main(void)
{
	long n = 0, bad = 0; int t, i;
	srand(1);
	for (t = 0; t < 4000; t++)
	{
		int w = 1 + rand() % 60, lines = 4 + rand() % 500, h = 1 + lines / 6 + rand() % lines, swap = rand() & 1, fx = rand() & 1, fy = rand() & 1, bpp = rand() & 1 ? 16 : 32, x, y, k, c;
		int tw = swap ? lines : w, row = tw + rand() % 9, tr = rand() % 3; uint32_t out[64]; crt_source s;
		if (h >= lines) h = lines - 1;
		if (w * lines > MAXP / 2 || row * (swap ? w : lines) > MAXP) continue;
		for (i = 0; i < 4096; i++) pal[i] = (tr == 0 ? 0xffffff : tr == 1 ? 0 : (uint32_t)rand() * 7919u) | 0xff000000u;
		for (i = 0; i < row * (swap ? w : lines); i++) { s16[i] = rand() & 4095; s32[i] = (uint32_t)rand() * 7919u; }
		s.base = bpp == 16 ? (void *)s16 : (void *)s32; s.bpp = bpp; s.pal = pal; s.lines = lines;
#define AT(X, Y) (swap ? (fx ? w - 1 - (X) : (X)) * row + (fy ? lines - 1 - (Y) : (Y)) : (fy ? lines - 1 - (Y) : (Y)) * row + (fx ? w - 1 - (X) : (X)))
		s.first = AT(0, 0); s.xstep = w > 1 ? AT(1, 0) - AT(0, 0) : 1; s.ystep = AT(0, 1) - AT(0, 0);
		for (y = 0; y < h; y++)
		{
			crt_shrink_line(&s, y, h, out, w);
			for (x = 0; x < w; x++) for (c = 0; c < 24; c += 8)
			{
				double a = (double)y * lines / h, b = (double)(y + 1) * lines / h, v = 0; int got = out[x] >> c & 255;
				for (k = (int)a; k < lines && k < b; k++) { double p = a > k ? a : k, q = b < k + 1 ? b : k + 1; int o = AT(x, k); if (q > p) v += (q - p) * ((bpp == 16 ? pal[s16[o]] : s32[o]) >> c & 255); }
				v = v * h / lines; n++;
				if (got < v - 3.1 || got > v + 3.1 || out[x] >> 24) { if (bad++ < 5) printf("FAIL %dx%d->%d swap %d flip %d%d bpp %d at %d,%d: %d, should be %.1f\n", w, lines, h, swap, fx, fy, bpp, x, y, got, v); }
			}
		}
	}
	printf("%ld values checked, %ld wrong\n%s\n", n, bad, bad ? "TESTS FAILED" : "tests ok");
	return bad != 0;
}
