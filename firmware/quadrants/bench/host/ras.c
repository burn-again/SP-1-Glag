#include <stdio.h>
#include <stdlib.h>
#include "lab.h"
int main(int c,char**v){lab_seed(atoi(v[2]));lab_init();lab_load(atoi(v[1]));for(int i=0;i<4&&c>3+i;i++)if(atof(v[3+i])>=0)lab_fader(i,atof(v[3+i]));float l[N],r[N];for(int s=0;s<14;s++){printf("%3d ",s*4);for(int b=0;b<2000;b+=25){int q=0;for(int k=0;k<25;k++){lab_block(l,r);q|=lab_seen();}putchar(q&8?'#':q&1?'O':q&2?'o':q&4?'.':q&16?'n':' ');}puts("");}}
