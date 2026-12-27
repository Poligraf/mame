/* PC test: feeds every game size (stdin: "name w h hz upright") to the CRT timing code and checks the rules. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../../src/osd/sdl/crttiming.h"
int main(void)
{
	/* the box's own CRT mode, from its device tree; the clock the hardware gives for 7840 is tested as well */
	crt_timing st[2] = {{7840,384,416,444,496,224,232,233,245},{7843,384,416,444,496,224,232,233,245}};
	long pll[3] = {594000000,297000000,400000000};
	crt_options op[3] = {{50,100,0,0},{50,92,-6,5},{57,100,9,-9}};
	char n[64]; int w,h,up,s,o,i,bad=0,num=0,exact=0,slower=0,shrunk=0; double hz, lo=1e9, hi=0, flo=1e9, fhi=0;
	while (scanf("%63s %d %d %lf %d", n,&w,&h,&hz,&up)==5) for (s=0;s<2;s++) for (o=0;o<3;o++) {
		crt_layout l; const char *e=NULL; double hf,vf; int ok=0;
		memset(&l,0,sizeof l);
		if (crt_make(&st[s],pll,3,w,h,hz,up,&op[o],&l)) { printf("FAIL %s %dx%d %.2f: no mode\n",n,w,h,hz); bad++; continue; }
		hf=crt_hfreq(&l.t); vf=crt_vfreq(&l.t);
		for (i=0;i<3;i++) if (pll[i]%(l.t.clock*1000L)==0) ok=1;
		if (!ok) e="clock not exact";
		if (fabs(hf/crt_hfreq(&st[s])-1)>0.01) e="line frequency";
		if (vf<op[o].minhz-0.6||vf>65.5) e="refresh";
		if (!l.shrunk && !(h==768&&w==224&&l.h==256&&l.w==224) && (l.h%h||l.w%w||l.h/h!=l.w/w)) e="not 1:1";
		if (l.shrunk && h<=244 && w<=1024) e="shrunk without need";
		if (!l.shrunk && l.t.vd<h && h!=768) e="lines lost";
		if (h==768 && w==224 && l.shrunk) e="Galaxian shrunk";
		if (l.x<0||l.x+l.w>l.t.hd||l.h!=l.t.vd) e="outside the mode";
		if (!(l.t.hd<l.t.hss&&l.t.hss<l.t.hse&&l.t.hse<l.t.ht)) e="h order";
		if (!(l.t.vd+CRT_VFRONT<=l.t.vss&&l.t.vse+CRT_VBACK<=l.t.vt&&l.t.vse-l.t.vss==3)) e="v order";
		if (!crt_safe(&l.t)) e="the gate refuses it";
		if (e) { if (bad++<20) printf("FAIL %s %dx%d %.2f up %d opt %d: %s (clock %d h %d %d %d %d v %d %d %d %d)\n",n,w,h,hz,up,o,e,l.t.clock,l.t.hd,l.t.hss,l.t.hse,l.t.ht,l.t.vd,l.t.vss,l.t.vse,l.t.vt); }
		if (s==0&&o==0) { num++; if (l.shrunk) shrunk++; else if (hz<=65&&hz>=50&&fabs(vf-hz)>0.5) slower++; else exact++;
			lo=fmin(lo,hf); hi=fmax(hi,hf); flo=fmin(flo,vf); fhi=fmax(fhi,vf);
			if (strstr(" sf2 mslug kof98 mk2 pacman 1942 galaga dkong simpsons tmnt ssriders outrun nbajam dino ddonpach asteroid shinobi ",n)&&strlen(n)>2)
				printf("%-9s %3dx%-3d %5.2f Hz -> %3dx%-3d clock %5d h %d %d %d v %d %d %d  %.3f kHz %.2f Hz%s\n",n,w,h,hz,l.t.hd,l.t.vd,l.t.clock,l.t.hss,l.t.hse,l.t.ht,l.t.vss,l.t.vse,l.t.vt,hf/1000,vf,l.shrunk?" SHRUNK":""); }
	}
	printf("%d games: %d at full lines and own speed, %d at full lines with a slower refresh, %d shrunk\nline %.3f-%.3f kHz, refresh %.2f-%.2f Hz\n%s\n",num,exact,slower,shrunk,lo/1000,hi/1000,flo,fhi,bad?"TESTS FAILED":"tests ok");
	return bad!=0;
}
