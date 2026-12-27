/* PC test (ThreadSanitizer) of the drawing thread in crtvideo.c, on the pretend display of mock_drm.c (linked in, not preloaded).
 * The "game" changes its picture and palette after crtvideo_wait(), as drawsdl.c does; every shown picture must be of one piece.
 * BREAK=1 leaves the wait out: the test must then fail. Build: see run_tests.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../src/osd/sdl/crtvideo.h"
static unsigned game[240 * 320]; static int W, H; static long torn;
static void draw(void *p)
{
	int pitch, i; unsigned *d = (unsigned *)crtvideo_frame(&pitch), first = game[0];
	(void)p;
	for (i = 0; i < W * H; i++) { d[i] = game[i]; if (d[i] != first) torn++; if (i == 5000) usleep(200); }
}
int main(void)
{
	int r, f, i, brk = getenv("BREAK") != NULL;
	for (r = 0; r < 50; r++)					/* start and stop: a game, a new size, leaving */
	{
		if (!crtvideo_begin(r & 1 ? 320 : 256, r & 2 ? 240 : 224, 60, 0, &W, &H)) { printf("FAIL no mode\n"); return 1; }
		for (f = 0; f < 40; f++)
		{
			if (!brk) crtvideo_wait();
			for (i = 0; i < W * H; i++) game[i] = r * 1000 + f;
			crtvideo_draw(draw, NULL);
		}
		if (r % 3 == 0) crtvideo_wait();
		crtvideo_end();							/* also with a picture still being drawn */
	}
	printf("50 starts and stops, 2000 pictures, %ld torn pixels\n%s\n", torn, torn ? "TESTS FAILED" : "tests ok");
	return torn != 0;
}
