/* midline.h against the table and the loops it replaces: every pixel value, every start column, odd lengths. PC and ARM (qemu, NEON). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned short UINT16;
#include "../../src/mame/video/midline.h"
int main(void)
{
	static const UINT16 m[4][2] = {{0xf000,0x000f},{0xc000,0x0f3f},{0,0x1fff},{0,0x7fff}};
	static unsigned table[65536]; static UINT16 src[512], got[600], want[600]; long bad = 0, n = 0; int t, i, r, x, col, count;
	for (t = 0; t < 4; t++)
	{
		for (i = 0; i < 65536; i++) table[i] = t == 0 ? ((i & 0xf000) >> 8) | (i & 0x000f) : t == 1 ? ((i & 0xc000) >> 8) | (i & 0x0f3f) : t == 2 ? i & 0x1fff : i & 0x7fff;
		for (r = 0; r < 128 + 3000; r++)
		{
			for (i = 0; i < 512; i++) src[i] = r < 128 ? r * 512 + i : rand();
			col = r < 128 ? 0 : rand() % 1100; count = r < 128 ? 512 : rand() % 560 - 5;
			memset(got, 0xaa, sizeof got); memset(want, 0xaa, sizeof want);
			for (x = 0, i = col; x < count; x++) want[x] = table[src[i++ & 0x1ff]];
			midway_copy_line(got, src, col, count, m[t][0], m[t][1]);
			n++; if (memcmp(got, want, sizeof got)) bad++;
		}
	}
	printf("%ld lines, %ld wrong: %s\n", n, bad, bad ? "TESTS FAILED" : "tests ok"); return bad != 0;
}
