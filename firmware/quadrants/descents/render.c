/* SPDX-License-Identifier: MIT
 * Renders one descent on the computer: ./render N SEED OUT writes OUT.wav (48 kHz), OUT.bars and OUT.notes.
 * gcc -O2 -std=gnu99 -w -o render render.c -lm (after engine.patch) */
#include <stdio.h>
#include <stdlib.h>
#define GL_DEMO_PIECES
#define GL_NOTE_LOG
#include "../qd_glag.c"
#include "descent.h"
static void wavh(FILE*f,uint32_t n){uint32_t v;uint16_t s;fwrite("RIFF",1,4,f);v=36+n*4;fwrite(&v,4,1,f);fwrite("WAVEfmt ",1,8,f);v=16;fwrite(&v,4,1,f);s=1;fwrite(&s,2,1,f);s=2;fwrite(&s,2,1,f);v=48000;fwrite(&v,4,1,f);v=192000;fwrite(&v,4,1,f);s=4;fwrite(&s,2,1,f);s=16;fwrite(&s,2,1,f);fwrite("data",1,4,f);v=n*4;fwrite(&v,4,1,f);}
int main(int c,char**a){ int n=atoi(a[1]); uint32_t seed=(uint32_t)strtoul(a[2],0,10); const char*o=a[3]; static int16_t b[192];
 gl_init(1234); gl_rv_fixed(1); gl_out_fixed(1); ds_start(n,seed); gl_nlog(1);
 char fn[200]; snprintf(fn,200,"%s.wav",o); FILE*f=fopen(fn,"wb"); wavh(f,0); snprintf(fn,200,"%s.bars",o); FILE*g=fopen(fn,"w"); uint32_t N=0; int ls=-1,lb=-1; float e=0;
 while(N<500*360){ ds_tick(); gl_render(b,96,0.8f); fwrite(b,4,96,f); N++;
  if(D.st!=ls||D.bar!=lb){ls=D.st;lb=D.bar;fprintf(g,"%.3f %d %d %.1f prog %d.%d root %d v %d %d %d %d m %d%d%d%d\n",N*.002,D.st,D.bar,gl_tempo_bpm(P.g[GP_TEMPO])*cp2_tk,prog_x,prog_i,root_pc,P.voice[0],P.voice[1],P.voice[2],P.voice[3],cp2_mute[0],cp2_mute[1],cp2_mute[2],cp2_mute[3]);}
  if(D.st==DS_END){e+=.002f;if(e>12)break;} }
 fseek(f,0,SEEK_SET); wavh(f,N*96); fclose(f); fclose(g); snprintf(fn,200,"%s.notes",o); g=fopen(fn,"w"); for(int i=0;i<gl_nlog_n();i++) fprintf(g,"%u %u\n",gl_nlog_t()[i],gl_nlog_i()[i]); fclose(g); printf("%s %.0fs notes %d\n",D.d->name,N*.002,gl_nlog_n()); return 0; }
