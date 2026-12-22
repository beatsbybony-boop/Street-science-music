/* writes the player's mesh in its rest pose: part, then 3 lines of x y z colour nx ny nz per triangle */
#include <stdio.h>
#include <stdint.h>
#include "model.h"
extern int mdl_detail;
#define C(r,g,b) (0xff000000u|((b)<<16)|((g)<<8)|(r))
int main(void){ Humanoid h; mdl_detail=2; hum_style=HS_HOODIE;
  build_human(&h,C(40,40,46),C(28,28,32),C(44,56,88),C(170,124,96),C(28,22,20),C(22,22,26),1);   /* same call as game_init */
  for(int k=0;k<BONY_N;k++){ float ox=0,oy=0.92f; if(k==BONY_ARM_L||k==BONY_FORE_L){ox=-0.215f;oy=1.47f;} if(k==BONY_ARM_R||k==BONY_FORE_R){ox=0.215f;oy=1.47f;}
    Mesh*m=&h.part[k]; for(int i=0;i<m->n;i++) printf("%d %f %f %f %u %d %d %d\n",k,m->p[i].x+ox,m->p[i].y+oy,m->p[i].z,m->c[i],m->nm[i*4],m->nm[i*4+1],m->nm[i*4+2]); }
  return 0; }
