#include <stdio.h>
#include "lab.h"
int main(){for(int s=0;s<6;s++){for(int m=0;m<8;m++)printf("%d ",(s==1&&m>6)||(s==2&&m>6)||(s==3&&m>4)||(s==4&&m>5)||(s==5&&m>5)?0:lab_ram(s,m));puts("");}}
