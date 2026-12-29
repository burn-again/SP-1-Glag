/* SPDX-License-Identifier: MIT
 * One place in open water against its home, 24 s of each. Built as sweep.c is, and prints the same line.
 *   place SIDE HOME F1 F2 F3 F4 SEED    HOME 0..15, the sliders 0..1 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "qd_core.h"
#define NB 10
static uint32_t rs; static uint32_t rn(void){ rs^=rs<<13; rs^=rs>>17; rs^=rs<<5; return rs; }
static float rfl(void){ return (float)(rn()>>8)/16777216.0f; }
typedef struct { double e, band[NB]; int peak, quiet, blocks, clip; double plan, planmax; int lean, rest, water, stuck; double on; } acc;
static float bp[NB][2][4]; static float cf[NB][3];
static void bands_init(void){ for(int b=0;b<NB;b++){ double f=55.0*pow(2.0,b*0.8), w=2*M_PI*f/48000.0, q=1.4, al=sin(w)/(2*q), a0=1+al; cf[b][0]=al/a0; cf[b][1]=-2*cos(w)/a0; cf[b][2]=(1-al)/a0; } }
static void run(int ms, acc *a){
	static int16_t o[192]; const qd_view *q=qd_look(); double prev=0;
	for(int t=0;t<ms;t+=2){
		qd_render(o,96,1.0f);
		if(!a) continue;
		double e=0;
		for(int i=0;i<96;i++){ float x=(o[2*i]+o[2*i+1])*0.5f/32768.0f; e+=x*x; int p=abs(o[2*i])>abs(o[2*i+1])?abs(o[2*i]):abs(o[2*i+1]); if(p>a->peak)a->peak=p; a->clip+=p>=32700;
			for(int b=0;b<NB;b++){ float*s=bp[b][0]; float y=cf[b][0]*(x-s[1])-cf[b][1]*s[2]-cf[b][2]*s[3]; s[1]=s[0]; s[0]=x; s[3]=s[2]; s[2]=y; a->band[b]+=y*y; } }
		a->e+=e; a->blocks++; double c=q->cost; a->plan+=c; if(c>a->planmax)a->planmax=c; if(q->lean>a->lean)a->lean=q->lean; a->rest|=q->rest; if(q->water)a->water|=1<<q->water;
		double db=10*log10(e/96+1e-12); a->quiet+=db<-60; if(db>prev+6) a->on++; prev=prev*0.98+db*0.02;
	}
}
int main(int c,char**v){
	const int side=atoi(v[1]), sd=atoi(v[7]), n=1, k0=0; (void)c;
	bands_init();
	static const int HC[13]={0,2,3,4,5,6,7,8,9,10,11,12,15};
	for(int k=0;k<n;k++){
		rs=1u+(uint32_t)k0; for(int i=0;i<8;i++)rn();
		int h=atoi(v[2]);
		int m=2+(k/16)%3; if(k%5==0) m=1; int order[4]={0,1,2,3}; for(int i=3;i>0;i--){int j=rn()%(i+1),t=order[i];order[i]=order[j];order[j]=t;}
		memset(bp,0,sizeof bp);
		qd_init(sd);
		float f[4]; for(int j=0;j<4;j++){ f[j]=(h>>(3-j)&1)?1:0; qd_fader(j,f[j]); }
		if(!vw.playing) qd_play(1);
		run(3000,0);
		if(side){ qd_rock(3); int t=0; while(!sidec.on&&t<40000){run(100,0);t+=100;} if(!sidec.on){printf("noC %d\n",h);continue;} }
		run(6000,0);
		acc A={0}; run(24000,&A);
		float g[4]; for(int j=0;j<4;j++)g[j]=atof(v[3+j]);
		for(int s=0;s<=60;s++){ for(int j=0;j<4;j++)qd_fader(j,f[j]+(g[j]-f[j])*s/60.0f); run(50,0); }
		run(9000,0);
		acc B={0}; run(24000,&B);
		double la=10*log10(A.e/A.blocks/96+1e-12), lb=10*log10(B.e/B.blocks/96+1e-12), d=0,sa=1e-12,sb=1e-12;
		for(int b=0;b<NB;b++){sa+=A.band[b];sb+=B.band[b];}
		for(int b=0;b<NB;b++){ double x=10*log10(A.band[b]/sa+1e-5)-10*log10(B.band[b]/sb+1e-5); d+=x*x; }
		printf("%c %2d %d %.2f %.2f %.2f %.2f sd %d plan %.1f max %.1f home %.1f lev %.1f dlev %.1f peak %.1f clip %d quiet %.2f lean %d rest %d water %d novel %.1f on %.0f homeon %.0f\n", side?'C':'A',h,m,g[0],g[1],g[2],g[3],sd,B.plan/B.blocks,B.planmax,A.plan/A.blocks,lb,lb-la,20*log10(B.peak/32768.0+1e-9),B.clip,(double)B.quiet/B.blocks,B.lean,B.rest,B.water,sqrt(d/NB),B.on,A.on*2);
		fflush(stdout);
	}
	return 0;
}

