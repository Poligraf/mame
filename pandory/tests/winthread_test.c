/* PC test of src/osd/sdl/winthread.h: order, results, a full queue, 300 starts and ends. gcc -fsanitize=thread -O1 -g winthread_test.c -lpthread */
#include <stdio.h>
#include <unistd.h>
#include "../../src/osd/sdl/winthread.h"
static long next, bad; static int plain; static pthread_t me;
static void *step(void *p, int id) { (void)id; if ((long)p != next) bad++; next++; plain++; if (next % 97 == 0) usleep(50); if (pthread_equal(pthread_self(), me)) bad++; return &next; }
int main(void)
{
	long i; int r; me = pthread_self();
	for (r = 0; r < 300; r++)
	{
		next = 0; if (winthread_start()) { puts("FAIL start"); return 1; }
		for (i = 0; i < 60; i++) { winthread_queue(step, (void *)i); if (i % 7 == 0) { if (winthread_sync() != &next || next != i + 1) bad++; plain++; } }
		if (r & 1) winthread_sync();
		winthread_end(); if (next != 60) bad++;
	}
	printf("18000 jobs, %ld wrong: %s\n", bad, bad ? "TESTS FAILED" : "tests ok"); return bad != 0;
}
