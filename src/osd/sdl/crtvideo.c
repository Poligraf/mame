/* Pandory DX CRT build: gives every game its own 15 kHz mode and shows it 1:1, without the GPU.
 *
 * The kernel lists one mode at a time, but takes any timing on the VGA/CRT output. SDL would scale the game to the listed
 * mode, which drops lines, so here MAME draws into the display's own buffers. SDL keeps the window, the keys and the sound.
 * On by default whatever resolution the box is set to: this build is for a 15 kHz TV. Not with HDMI, which cannot carry such a signal.
 *
 * Nothing but TV modes is ever set: every mode goes through set_mode(), which refuses anything a 15 kHz TV cannot show.
 * The picture is drawn on a second core (crtvideo_draw), so the game does not wait for it.
 *
 * Environment: MAME_CRT_MINHZ lowest refresh (50); MAME_CRT_WIDTH picture width in percent (100); MAME_CRT_X / MAME_CRT_Y move the
 * picture right / down; MAME_CRT_THREAD=0 draws on the game's own core (for tests).
 * Only in test builds made with -DPANDORYDX_CRT_VGA_TEST: MAME_CRT=0 off, MAME_CRT=2 the same code in a VGA monitor's own mode. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#define virtual virtual_				/* a field name in drm.h; MAME compiles C as C++ */
#include <drm/drm.h>
#include <drm/drm_mode.h>
#undef virtual
#include "crttiming.h"
#include "crtvideo.h"

#define CARD		"/dev/dri/card0"
#define NBUF		3
#define PTR(p)		((uint64_t)(uintptr_t)(p))
#define LOG(...)	do { fprintf(stderr, "crt: " __VA_ARGS__); fflush(stderr); } while (0)

typedef struct { struct drm_mode_create_dumb cr; uint32_t fb; void *px; } crt_buffer;

static int fd = -1, own_fd, active;
static uint32_t conn_id, crtc_id;
static struct drm_mode_modeinfo stock;		/* the mode to leave behind: the listed one, or on a TV the box's CRT mode */
static struct drm_mode_crtc saved;
static crt_buffer buf[NBUF];
static int front;
static crt_layout lay;
static uint8_t *shadow;
static uint32_t last_seq;
static int have_seq;
static unsigned long shown, dropped, failed;
static int vga;								/* test builds only */

/* the drawing thread: one picture at a time */
static pthread_t worker;
static pthread_mutex_t job_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t job_cond = PTHREAD_COND_INITIALIZER;
static void (*job_draw)(void *);			/* NULL: nothing to do */
static void *job_param;
static int worker_on, worker_stop;

static int xioctl(unsigned long rq, void *a)
{
	int r;
	do r = ioctl(fd, rq, a); while (r < 0 && (errno == EINTR || errno == EAGAIN));
	return r;
}

static int env_int(const char *name, int def, int lo, int hi)
{
	const char *s = getenv(name);
	return s && *s ? crt_clamp(atoi(s), lo, hi) : def;
}

static long read_long(const char *path)
{
	long v = 0; FILE *f = fopen(path, "r");
	if (f) { if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); }
	return v;
}

/* SDL has the card open and owns the display; a second open could not set a mode. So use SDL's file when there is one. */
static int open_card(void)
{
	char path[64], to[64]; int i; ssize_t n;
	for (i = 0; i < 256; i++)
	{
		snprintf(path, sizeof path, "/proc/self/fd/%d", i);
		n = readlink(path, to, sizeof to - 1);
		if (n <= 0) continue;
		to[n] = 0;
		if (strcmp(to, CARD)) continue;
		fd = i; own_fd = 0;
		if (xioctl(DRM_IOCTL_SET_MASTER, NULL) == 0) return 0;
	}
	fd = open(CARD, O_RDWR | O_CLOEXEC); own_fd = 1;
	if (fd < 0) return -1;
	if (xioctl(DRM_IOCTL_SET_MASTER, NULL) < 0) LOG("SET_MASTER: %s\n", strerror(errno));
	return 0;
}

static void close_card(void)
{
	if (fd >= 0 && own_fd) close(fd);
	fd = -1;
}

/* The VGA/CRT output and its listed mode. */
static int find_crt(void)
{
	uint32_t conns[16], crtcs[8], encs[16], fbs[64]; unsigned i; int found = 0;
	struct drm_mode_card_res r;
	memset(&r, 0, sizeof r);
	r.connector_id_ptr = PTR(conns); r.count_connectors = 16;
	r.crtc_id_ptr = PTR(crtcs); r.count_crtcs = 8;
	r.encoder_id_ptr = PTR(encs); r.count_encoders = 16;
	r.fb_id_ptr = PTR(fbs); r.count_fbs = 64;
	if (xioctl(DRM_IOCTL_MODE_GETRESOURCES, &r) < 0) { LOG("GETRESOURCES: %s\n", strerror(errno)); return -1; }
	if (!r.count_crtcs) return -1;
	crtc_id = crtcs[0];
	for (i = 0; i < r.count_connectors && i < 16; i++)
	{
		static struct drm_mode_modeinfo md[64]; struct drm_mode_get_connector c;
		memset(&c, 0, sizeof c); c.connector_id = conns[i];
		if (xioctl(DRM_IOCTL_MODE_GETCONNECTOR, &c) < 0) continue;		/* no room given: asks the output again */
		memset(&c, 0, sizeof c); c.connector_id = conns[i]; c.modes_ptr = PTR(md); c.count_modes = 64;
		if (xioctl(DRM_IOCTL_MODE_GETCONNECTOR, &c) < 0 || c.connection != 1 || !c.count_modes) continue;
		if (c.connector_type == 11 || c.connector_type == 12) { LOG("HDMI is connected: no CRT modes\n"); return -1; }
		if (!found) { found = 1; conn_id = conns[i]; stock = md[0]; }
	}
	if (!found || !stock.htotal || !stock.vtotal) { LOG("no output found\n"); return -1; }
	return 0;
}

static void free_buffers(void)
{
	int i;
	for (i = 0; i < NBUF; i++)
	{
		struct drm_mode_destroy_dumb dd;
		if (buf[i].px) munmap(buf[i].px, buf[i].cr.size);
		if (buf[i].fb) xioctl(DRM_IOCTL_MODE_RMFB, &buf[i].fb);
		if (buf[i].cr.handle) { memset(&dd, 0, sizeof dd); dd.handle = buf[i].cr.handle; xioctl(DRM_IOCTL_MODE_DESTROY_DUMB, &dd); }
	}
	memset(buf, 0, sizeof buf);
	free(shadow); shadow = NULL;
}

static int make_buffers(int w, int h)
{
	int i;
	for (i = 0; i < NBUF; i++)
	{
		struct drm_mode_fb_cmd f; struct drm_mode_map_dumb m; void *p;
		buf[i].cr.width = w; buf[i].cr.height = h; buf[i].cr.bpp = 32;
		if (xioctl(DRM_IOCTL_MODE_CREATE_DUMB, &buf[i].cr) < 0) { LOG("CREATE_DUMB: %s\n", strerror(errno)); return -1; }
		memset(&f, 0, sizeof f);
		f.width = w; f.height = h; f.pitch = buf[i].cr.pitch; f.bpp = 32; f.depth = 24; f.handle = buf[i].cr.handle;
		if (xioctl(DRM_IOCTL_MODE_ADDFB, &f) < 0) { LOG("ADDFB: %s\n", strerror(errno)); return -1; }
		buf[i].fb = f.fb_id;
		memset(&m, 0, sizeof m); m.handle = buf[i].cr.handle;
		if (xioctl(DRM_IOCTL_MODE_MAP_DUMB, &m) < 0) { LOG("MAP_DUMB: %s\n", strerror(errno)); return -1; }
		p = mmap(NULL, buf[i].cr.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, m.offset);
		if (p == MAP_FAILED) { LOG("mmap: %s\n", strerror(errno)); return -1; }
		buf[i].px = p;
		memset(p, 0, buf[i].cr.size);
	}
	shadow = (uint8_t *)calloc(h, w * 4);
	return shadow ? 0 : -1;
}

/* SDL's window lies on a second layer above ours: switch that off. SDL asks for ALL layers on this file, so the list can hold
 * our own main layer as well: that one must stay on (without it every flip fails with EBUSY and the screen is black). */
static void hide_layers(void)
{
	uint32_t id[16]; unsigned i; struct drm_mode_get_plane_res pr;
	memset(&pr, 0, sizeof pr); pr.plane_id_ptr = PTR(id); pr.count_planes = 16;
	if (xioctl(DRM_IOCTL_MODE_GETPLANERESOURCES, &pr) < 0) return;
	for (i = 0; i < pr.count_planes && i < 16; i++)
	{
		struct drm_mode_get_plane p; struct drm_mode_set_plane s;
		memset(&p, 0, sizeof p); p.plane_id = id[i];
		if (xioctl(DRM_IOCTL_MODE_GETPLANE, &p) < 0 || !p.fb_id || p.fb_id == buf[0].fb) continue;
		memset(&s, 0, sizeof s); s.plane_id = id[i];
		if (xioctl(DRM_IOCTL_MODE_SETPLANE, &s) < 0) LOG("layer %u stays on: %s\n", id[i], strerror(errno));
	}
}

/* The only place where a mode is set. */
static int set_mode(struct drm_mode_crtc *c)
{
	crt_timing t;
	t.clock = c->mode.clock; t.hd = c->mode.hdisplay; t.hss = c->mode.hsync_start; t.hse = c->mode.hsync_end; t.ht = c->mode.htotal;
	t.vd = c->mode.vdisplay; t.vss = c->mode.vsync_start; t.vse = c->mode.vsync_end; t.vt = c->mode.vtotal;
	if (!vga && (!crt_safe(&t) || (c->mode.flags & DRM_MODE_FLAG_INTERLACE)))
	{
		LOG("mode %dx%d is not for a TV: not set\n", t.hd, t.vd);
		errno = EINVAL;
		return -1;
	}
	return xioctl(DRM_IOCTL_MODE_SETCRTC, c);
}

static void restore_mode(void)
{
	uint32_t c = conn_id;
	if (!saved.mode_valid) return;
	saved.set_connectors_ptr = PTR(&c); saved.count_connectors = 1;
	if (set_mode(&saved) < 0)
	{
		/* the old picture is gone (its owner closed it): the stock mode with one of ours, the next program draws over it */
		saved.mode = stock;
		if (set_mode(&saved) < 0) LOG("putting the old mode back: %s\n", strerror(errno));
	}
	memset(&saved, 0, sizeof saved);
}

int crtvideo_begin(int gamew, int gameh, double hz, int upright, int *w, int *h)
{
	crt_timing s; crt_options opt; struct drm_mode_modeinfo m; struct drm_mode_crtc c; uint32_t cid;
	long pll[3], g; int npll = 0, other, k;

	crtvideo_end();
	vga = 0;
#ifdef PANDORYDX_CRT_VGA_TEST
	vga = env_int("MAME_CRT", 1, 0, 2);
	if (!vga) { LOG("off (MAME_CRT=0)\n"); return 0; }
	vga--;
#endif
	if (open_card() < 0) { LOG("%s: %s\n", CARD, strerror(errno)); return 0; }
	if (find_crt() < 0) { close_card(); return 0; }
	if ((double)stock.clock / stock.htotal < 20) vga = 0;		/* the box is in its CRT mode: a TV */

	opt.minhz = env_int("MAME_CRT_MINHZ", 50, 47, 60);
	opt.width = env_int("MAME_CRT_WIDTH", 100, 88, 108);
	opt.xshift = env_int("MAME_CRT_X", 0, -40, 40);
	opt.yshift = env_int("MAME_CRT_Y", 0, -20, 20);
	g = read_long("/sys/kernel/debug/clk/gpll/clk_rate"); if (g <= 0) g = 594000000;
	pll[npll++] = g; pll[npll++] = g / 2;
	g = read_long("/sys/kernel/debug/clk/cpll/clk_rate"); if (g > 0) pll[npll++] = g;
	s.clock = stock.clock; s.hd = stock.hdisplay; s.hss = stock.hsync_start; s.hse = stock.hsync_end; s.ht = stock.htotal;
	s.vd = stock.vdisplay; s.vss = stock.vsync_start; s.vse = stock.vsync_end; s.vt = stock.vtotal;
	other = !vga && (double)stock.clock / stock.htotal >= 20;
	if (other) s = crt_stock;							/* the box is set to a monitor resolution: its CRT mode counts all the same */
	if (vga)
	{
		lay.t = s; lay.w = gamew; lay.h = gameh; lay.shrunk = 0;
		k = s.hd / gamew < s.vd / gameh ? s.hd / gamew : s.vd / gameh;
		if (k >= 1) { lay.w *= k; lay.h *= k; }
		else { lay.w = s.hd; lay.h = s.vd; lay.shrunk = 1; }
		lay.x = (s.hd - lay.w) / 2; lay.y = (s.vd - lay.h) / 2;
	}
	else if (crt_make(&s, pll, npll, gamew, gameh, hz, upright, &opt, &lay)) { LOG("no mode for %dx%d\n", gamew, gameh); close_card(); return 0; }

	memset(&m, 0, sizeof m);
	m.clock = lay.t.clock; m.hdisplay = lay.t.hd; m.hsync_start = lay.t.hss; m.hsync_end = lay.t.hse; m.htotal = lay.t.ht;
	m.vdisplay = lay.t.vd; m.vsync_start = lay.t.vss; m.vsync_end = lay.t.vse; m.vtotal = lay.t.vt;
	m.vrefresh = (uint32_t)crt_round(crt_vfreq(&lay.t)); m.flags = other ? 0 : stock.flags; m.type = DRM_MODE_TYPE_USERDEF;
	snprintf(m.name, sizeof m.name, "%dx%d", lay.t.hd, lay.t.vd);

	memset(&saved, 0, sizeof saved); saved.crtc_id = crtc_id;
	if (xioctl(DRM_IOCTL_MODE_GETCRTC, &saved) < 0) memset(&saved, 0, sizeof saved);
	if (make_buffers(lay.t.hd, lay.t.vd) < 0) { free_buffers(); close_card(); return 0; }
	if (other)
	{
		/* a TV cannot show the monitor mode the box is set to: leave the box's CRT mode behind instead */
		memset(&stock, 0, sizeof stock);
		stock.clock = s.clock; stock.hdisplay = s.hd; stock.hsync_start = s.hss; stock.hsync_end = s.hse; stock.htotal = s.ht;
		stock.vdisplay = s.vd; stock.vsync_start = s.vss; stock.vsync_end = s.vse; stock.vtotal = s.vt;
		stock.vrefresh = 64; stock.type = DRM_MODE_TYPE_USERDEF; snprintf(stock.name, sizeof stock.name, "%dx%d", s.hd, s.vd);
		saved.mode = stock; saved.x = saved.y = 0;
	}
	cid = conn_id;
	memset(&c, 0, sizeof c);
	c.crtc_id = crtc_id; c.fb_id = buf[0].fb; c.set_connectors_ptr = PTR(&cid); c.count_connectors = 1; c.mode = m; c.mode_valid = 1;
	if (set_mode(&c) < 0)
	{
		LOG("mode %dx%d refused: %s\n", lay.t.hd, lay.t.vd, strerror(errno));
		free_buffers(); close_card(); return 0;
	}
	hide_layers();
	active = 1; front = 0; have_seq = 0; shown = dropped = failed = 0;
	LOG("game %dx%d %.2f Hz%s -> mode %dx%d, %.3f kHz, %.2f Hz, picture %dx%d at %d,%d%s\n", gamew, gameh, hz, upright ? " upright" : "",
		lay.t.hd, lay.t.vd, crt_hfreq(&lay.t) / 1000, crt_vfreq(&lay.t), lay.w, lay.h, lay.x, lay.y, lay.shrunk ? ", SHRUNK (more than a TV can show)" : ", every line shown");
	if (lay.shrunk && lay.h < gameh) LOG("%d lines mixed into %d\n", gameh, lay.h);
	LOG("clock %d kHz, h %d %d %d %d, v %d %d %d %d\n", lay.t.clock, lay.t.hd, lay.t.hss, lay.t.hse, lay.t.ht, lay.t.vd, lay.t.vss, lay.t.vse, lay.t.vt);
	*w = lay.w; *h = lay.h;
	return 1;
}

void *crtvideo_frame(int *pitch)
{
	*pitch = lay.w * 4;
	return shadow;
}

/* One picture per refresh of the TV. A second one inside the same refresh is left out instead of waiting: a game that runs
 * faster than the TV (a tall game at 51 Hz) keeps its speed. */
static void show(void)
{
	union drm_wait_vblank v; struct drm_mode_crtc_page_flip f; int back = (front + 1) % NBUF, y;
	uint8_t *d;

	if (!active) return;
	memset(&v, 0, sizeof v); v.request.type = _DRM_VBLANK_RELATIVE;
	if (xioctl(DRM_IOCTL_WAIT_VBLANK, &v) == 0)
	{
		if (have_seq && v.reply.sequence == last_seq) { dropped++; return; }
		last_seq = v.reply.sequence; have_seq = 1;
	}
	d = (uint8_t *)buf[back].px + lay.y * buf[back].cr.pitch + lay.x * 4;
	for (y = 0; y < lay.h; y++) memcpy(d + y * buf[back].cr.pitch, shadow + y * lay.w * 4, lay.w * 4);
	memset(&f, 0, sizeof f); f.crtc_id = crtc_id; f.fb_id = buf[back].fb;
	if (xioctl(DRM_IOCTL_MODE_PAGE_FLIP, &f) < 0)
	{
		if (failed++ == 0) LOG("PAGE_FLIP: %s\n", strerror(errno));
		return;
	}
	front = back; shown++;
	/* The flip may have waited for the refresh. Count from the refresh it is now, or the next picture looks due, waits as well, and
	 * the game is tied to the display's speed from then on. */
	memset(&v, 0, sizeof v); v.request.type = _DRM_VBLANK_RELATIVE;
	if (have_seq && xioctl(DRM_IOCTL_WAIT_VBLANK, &v) == 0) last_seq = v.reply.sequence;
}

static void *work(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&job_lock);
	for (;;)
	{
		while (!job_draw && !worker_stop) pthread_cond_wait(&job_cond, &job_lock);
		if (!job_draw) break;
		pthread_mutex_unlock(&job_lock);
		job_draw(job_param);
		show();
		pthread_mutex_lock(&job_lock);
		job_draw = NULL;
		pthread_cond_broadcast(&job_cond);
	}
	pthread_mutex_unlock(&job_lock);
	return NULL;
}

/* Until the picture handed over last is on its way to the display. Everything it reads may change after this. */
void crtvideo_wait(void)
{
	if (!worker_on) return;
	pthread_mutex_lock(&job_lock);
	while (job_draw) pthread_cond_wait(&job_cond, &job_lock);
	pthread_mutex_unlock(&job_lock);
}

int crtvideo_threaded(void)
{
	return env_int("MAME_CRT_THREAD", 1, 0, 1);
}

void crtvideo_draw(void (*draw)(void *), void *param)
{
	if (!active) return;
	if (!worker_on && crtvideo_threaded())
	{
		int err = pthread_create(&worker, NULL, work, NULL);
		if (err) LOG("no drawing thread (%s)\n", strerror(err));
		else worker_on = 1;
	}
	if (!worker_on) { draw(param); show(); return; }
	crtvideo_wait();
	pthread_mutex_lock(&job_lock);
	job_param = param; job_draw = draw;
	pthread_cond_broadcast(&job_cond);
	pthread_mutex_unlock(&job_lock);
}

static void stop_worker(void)
{
	if (!worker_on) return;
	pthread_mutex_lock(&job_lock);
	worker_stop = 1;
	pthread_cond_broadcast(&job_cond);
	pthread_mutex_unlock(&job_lock);
	pthread_join(worker, NULL);				/* it finishes the picture it has */
	worker_on = worker_stop = 0;
}

void crtvideo_end(void)
{
	if (!active) return;
	stop_worker();
	active = 0;
	restore_mode();
	free_buffers();
	close_card();
	LOG("old mode back; %lu pictures shown, %lu left out, %lu failed\n", shown, dropped, failed);
}
