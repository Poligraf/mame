/* Pandory: the thread behind -multithreading. MAME's own work queues only have threads on x86 and PowerPC (sdlwork.c); on ARM they run
 * everything on the spot, so -multithreading did nothing. This is one thread with a queue, for the window alone: it makes the
 * window, draws, shows and takes the window down. Every other work queue stays as it was.
 * Test: pandory/tests/winthread_test.c */
#ifndef WINTHREAD_H
#define WINTHREAD_H
#include <pthread.h>

typedef void *(*winthread_callback)(void *param, int threadid);
#define WINTHREAD_JOBS	16

static struct
{
	pthread_t thread;
	pthread_mutex_t lock;
	pthread_cond_t wake, done;
	struct { winthread_callback call; void *param; } job[WINTHREAD_JOBS];
	unsigned in, out;					/* jobs queued, jobs finished */
	void *result;						/* of the last job finished */
	int running, stop;
} winthread;

static void *winthread_main(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&winthread.lock);
	for (;;)
	{
		winthread_callback call; void *param, *result;
		while (winthread.in == winthread.out && !winthread.stop) pthread_cond_wait(&winthread.wake, &winthread.lock);
		if (winthread.in == winthread.out) break;
		call = winthread.job[winthread.out % WINTHREAD_JOBS].call; param = winthread.job[winthread.out % WINTHREAD_JOBS].param;
		pthread_mutex_unlock(&winthread.lock);
		result = call(param, 0);
		pthread_mutex_lock(&winthread.lock);
		winthread.result = result;
		winthread.out++;
		pthread_cond_broadcast(&winthread.done);
	}
	pthread_mutex_unlock(&winthread.lock);
	return NULL;
}

/* 0: running */
static int winthread_start(void)
{
	if (winthread.running) return 0;
	pthread_mutex_init(&winthread.lock, NULL); pthread_cond_init(&winthread.wake, NULL); pthread_cond_init(&winthread.done, NULL);
	winthread.in = winthread.out = 0; winthread.stop = 0;
	if (pthread_create(&winthread.thread, NULL, winthread_main, NULL)) return -1;
	winthread.running = 1;
	return 0;
}

static void winthread_queue(winthread_callback call, void *param)
{
	pthread_mutex_lock(&winthread.lock);
	while (winthread.in - winthread.out == WINTHREAD_JOBS) pthread_cond_wait(&winthread.done, &winthread.lock);
	winthread.job[winthread.in % WINTHREAD_JOBS].call = call; winthread.job[winthread.in % WINTHREAD_JOBS].param = param;
	winthread.in++;
	pthread_cond_signal(&winthread.wake);
	pthread_mutex_unlock(&winthread.lock);
}

/* until everything queued is finished; returns the last job's result */
static void *winthread_sync(void)
{
	void *result;
	if (!winthread.running) return NULL;
	pthread_mutex_lock(&winthread.lock);
	while (winthread.in != winthread.out) pthread_cond_wait(&winthread.done, &winthread.lock);
	result = winthread.result;
	pthread_mutex_unlock(&winthread.lock);
	return result;
}

/* finishes what is queued, then ends the thread */
static void winthread_end(void)
{
	if (!winthread.running) return;
	pthread_mutex_lock(&winthread.lock);
	winthread.stop = 1;
	pthread_cond_signal(&winthread.wake);
	pthread_mutex_unlock(&winthread.lock);
	pthread_join(winthread.thread, NULL);
	pthread_mutex_destroy(&winthread.lock); pthread_cond_destroy(&winthread.wake); pthread_cond_destroy(&winthread.done);
	winthread.running = 0;
}
#endif
