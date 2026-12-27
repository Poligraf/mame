/* Test only: a pretend DRM display for LD_PRELOAD (PC or qemu-arm). Offers the box's own mode, checks what the program asks
 * for (MOCK_HASH=1: every picture is shown and its checksum goes to MOCK_DIR/hash.txt; MOCK_SLOW=n: every flip takes n microseconds), and writes the shown picture as MOCK_DIR/<mode>-<n>.ppm every MOCK_EVERY flips. MOCK_MODE: 0 CRT, 1 VGA. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <fcntl.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#define P32(x) ((uint32_t *)(uintptr_t)(x))
static struct drm_mode_modeinfo M[2] = {
 {.clock=7840,.hdisplay=384,.hsync_start=416,.hsync_end=444,.htotal=496,.vdisplay=224,.vsync_start=232,.vsync_end=233,.vtotal=245,.name="384x224"},
 {.clock=25175,.hdisplay=640,.hsync_start=656,.hsync_end=752,.htotal=800,.vdisplay=480,.vsync_start=490,.vsync_end=492,.vtotal=525,.name="640x480"}};
static struct { void *p; size_t n; int w,h; } B[4096]; static int nb, live, pics, flips, myfd=-1, plane=77, prim; static struct drm_mode_modeinfo cur;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static int hashing=-1; static uint64_t hash=0xcbf29ce484222325ull;
static void add(int h){static FILE*f; char n[256]; int x,y,pitch=((B[h].w*4+63)&~63)/4; hash=0xcbf29ce484222325ull; for(y=0;y<B[h].h;y++)for(x=0;x<B[h].w;x++){hash^=((uint32_t*)B[h].p)[y*pitch+x];hash*=0x100000001b3ull;}
  if(!f){snprintf(n,sizeof n,"%s/hash.txt",getenv("MOCK_DIR"));f=fopen(n,"w");} fprintf(f,"%dx%d %016llx\n",B[h].w,B[h].h,(unsigned long long)hash);fflush(f);}
static unsigned seq(void){ static unsigned c; if(hashing<0)hashing=getenv("MOCK_HASH")!=NULL; if(hashing)return ++c; return (unsigned)(now()*cur.clock*1000.0/cur.htotal/cur.vtotal); }
static void pic(int h){ char n[256];FILE*f;int x,y,w=B[h].w,pitch=((w*4+63)&~63)/4; const char*d=getenv("MOCK_DIR"); if(!d)return;
  snprintf(n,sizeof n,"%s/%dx%d-%02d.ppm",d,w,B[h].h,++pics); f=fopen(n,"w"); if(!f)return; fprintf(f,"P6 %d %d 255\n",w,B[h].h);
  for(y=0;y<B[h].h;y++)for(x=0;x<w;x++){uint32_t p=((uint32_t*)B[h].p)[y*pitch+x];fputc(p>>16,f);fputc(p>>8,f);fputc(p,f);}fclose(f);}
int open(const char*p,int f,...){ va_list v; int m; va_start(v,f); m=va_arg(v,int); va_end(v);
  if(!strcmp(p,"/dev/dri/card0")) return myfd=syscall(SYS_openat,AT_FDCWD,"/dev/null",O_RDWR,0); return syscall(SYS_openat,AT_FDCWD,p,f,m); }
int ioctl(int fd, unsigned long rq, ...)
{
  static int (*real)(int,unsigned long,...); va_list v; void*a; int m=atoi(getenv("MOCK_MODE")?:"0"); va_start(v,rq); a=va_arg(v,void*); va_end(v);
  if(fd!=myfd||myfd<0){ if(!real)real=dlsym(RTLD_NEXT,"ioctl"); return real(fd,rq,a); }
  switch((unsigned)rq){
  case (unsigned)DRM_IOCTL_MODE_GETRESOURCES:{struct drm_mode_card_res*r=a;P32(r->connector_id_ptr)[0]=30;P32(r->crtc_id_ptr)[0]=20;r->count_connectors=1;r->count_crtcs=1;r->count_encoders=1;if(!cur.clock)cur=M[m];return 0;}
  case (unsigned)DRM_IOCTL_MODE_GETCONNECTOR:{struct drm_mode_get_connector*c=a;if(c->count_modes&&c->modes_ptr)*(struct drm_mode_modeinfo*)(uintptr_t)c->modes_ptr=M[m];c->count_modes=1;c->connection=1;c->connector_type=7;return 0;}
  case (unsigned)DRM_IOCTL_MODE_GETCRTC:{struct drm_mode_crtc*c=a;c->mode=cur;c->mode_valid=1;c->fb_id=999;return 0;}
  case (unsigned)DRM_IOCTL_MODE_CREATE_DUMB:{struct drm_mode_create_dumb*d=a;d->pitch=(d->width*4+63)&~63;d->size=(uint64_t)d->pitch*d->height;d->handle=++nb;B[nb].n=d->size;B[nb].w=d->width;B[nb].h=d->height;live++;return 0;}
  case (unsigned)DRM_IOCTL_MODE_ADDFB:((struct drm_mode_fb_cmd*)a)->fb_id=1000+((struct drm_mode_fb_cmd*)a)->handle;return 0;
  case (unsigned)DRM_IOCTL_MODE_MAP_DUMB:((struct drm_mode_map_dumb*)a)->offset=((struct drm_mode_map_dumb*)a)->handle*4096ull;return 0;
  case (unsigned)DRM_IOCTL_MODE_SETCRTC:{struct drm_mode_crtc*c=a;cur=c->mode;prim=c->fb_id;fprintf(stderr,"MOCK: mode %ux%u %u kHz, picture %u\n",cur.hdisplay,cur.vdisplay,cur.clock,c->fb_id);
    if(c->fb_id!=999&&(B[c->fb_id-1000].w!=cur.hdisplay||B[c->fb_id-1000].h!=cur.vdisplay)){fprintf(stderr,"MOCK: FAIL size\n");abort();}return 0;}
  case (unsigned)DRM_IOCTL_MODE_PAGE_FLIP:{if(!prim){errno=EBUSY;return -1;}int h=((struct drm_mode_crtc_page_flip*)a)->fb_id-1000;if(B[h].w!=cur.hdisplay||B[h].h!=cur.vdisplay){fprintf(stderr,"MOCK: FAIL flip size\n");abort();}
    if(hashing>0)add(h);if(getenv("MOCK_SLOW"))usleep(atoi(getenv("MOCK_SLOW")));
    if(++flips%atoi(getenv("MOCK_EVERY")?:"60")==0)pic(h);return 0;}
  case (unsigned)DRM_IOCTL_MODE_GETPLANERESOURCES:{struct drm_mode_get_plane_res*r=a;/* as on the box: the list holds the main layer (6) too */ if(r->count_planes>1){P32(r->plane_id_ptr)[0]=5;P32(r->plane_id_ptr)[1]=6;}r->count_planes=2;return 0;}
  case (unsigned)DRM_IOCTL_MODE_GETPLANE:((struct drm_mode_get_plane*)a)->fb_id=((struct drm_mode_get_plane*)a)->plane_id==6?prim:plane;return 0;
  case (unsigned)DRM_IOCTL_MODE_SETPLANE:{struct drm_mode_set_plane*q=a;if(q->plane_id==6)prim=q->fb_id;else plane=q->fb_id;fprintf(stderr,"MOCK: %s layer %s\n",q->plane_id==6?"MAIN":"SDL",q->fb_id?"on":"off");return 0;}
  case (unsigned)DRM_IOCTL_MODE_DESTROY_DUMB:live--;return 0;
  case (unsigned)DRM_IOCTL_WAIT_VBLANK:((union drm_wait_vblank*)a)->reply.sequence=seq();return 0;
  case (unsigned)DRM_IOCTL_MODE_RMFB:case (unsigned)DRM_IOCTL_SET_MASTER:return 0;}
  errno=ENOTTY;return -1;
}
static void *mm(void*a,size_t n,int p,int f,int fd,uint64_t o)
{ if(fd>=0&&fd==myfd&&o>=4096&&o/4096<=(unsigned)nb) return B[o/4096].p=mmap64(NULL,n,p,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
#ifdef SYS_mmap2
  return (void*)syscall(SYS_mmap2,a,n,p,f,fd,(long)(o>>12));
#else
  return (void*)syscall(SYS_mmap,a,n,p,f,fd,o);
#endif
}
void *mmap(void*a,size_t n,int p,int f,int fd,off_t o){ return mm(a,n,p,f,fd,(uint64_t)o); }
void *mmap64(void*a,size_t n,int p,int f,int fd,off64_t o){ return mm(a,n,p,f,fd,(uint64_t)o); }
__attribute__((destructor)) static void end(void){fprintf(stderr,"MOCK: %d buffers left, %d flips, screen at %ux%u\n",live,flips,cur.hdisplay,cur.vdisplay);}
