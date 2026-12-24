/* Write the in-game sprint car as OBJ + MTL, with UVs on the painted panels.
   Build and run from the repository root:  sh tools/export_sprint.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sprint.h"
#define OUT "assets/vehicles/sprint-cars/model/"
static FILE*o,*mt; static int nv=1,nt=1; static uint32_t cols[64]; static int ncol;
static const char*mat(uint32_t c){ static char b[16]; int i; for(i=0;i<ncol;i++) if(cols[i]==c) break;
  snprintf(b,16,"col_%02x%02x%02x",c&255,(c>>8)&255,(c>>16)&255);
  if(i==ncol&&ncol<64){ cols[ncol++]=c; fprintf(mt,"newmtl %s\nKd %.3f %.3f %.3f\n",b,(c&255)/255.0,((c>>8)&255)/255.0,((c>>16)&255)/255.0); } return b; }
static void dump(const char*name,const Mesh*m,V3 at,int mirror){
  fprintf(o,"o %s\n",name); int textured=m->uv!=NULL; const char*last=""; static char keep[16];
  if(textured) fprintf(o,"usemtl livery\n");
  for(int i=0;i+2<m->n;i+=3){
    if(!textured){ const char*n=mat(m->c[i]); if(strcmp(n,keep)){ strcpy(keep,n); fprintf(o,"usemtl %s\n",n); } }
    for(int k=0;k<3;k++){ V3 p=m->p[i+k]; if(mirror){ p.x=-p.x; p.z=-p.z; } fprintf(o,"v %.4f %.4f %.4f\n",p.x+at.x,p.y+at.y,p.z+at.z);
      if(textured) fprintf(o,"vt %.5f %.5f\n",m->uv[(i+k)*2],1.0f-m->uv[(i+k)*2+1]); }
    if(textured){ fprintf(o,"f %d/%d %d/%d %d/%d\n",nv,nt,nv+1,nt+1,nv+2,nt+2); nt+=3; } else fprintf(o,"f %d %d %d\n",nv,nv+1,nv+2);
    nv+=3; }
  keep[0]=0; (void)last; }
int main(void){
  static CarModel c; mdl_detail=2; build_sprint(&c,RGBA(214,170,40,255));
  o=fopen(OUT "sprint-car.obj","w"); mt=fopen(OUT "sprint-car.mtl","w"); if(!o||!mt){ perror(OUT); return 1; }
  fprintf(o,"# Street Science sprint car. Metres, +Y up, +Z forward, car's right side is -X.\nmtllib sprint-car.mtl\n");
  fprintf(mt,"newmtl livery\nKd 1 1 1\nmap_Kd ../livery-red-white.png\n");
  dump("painted_panels",&c.skin,v3(0,0,0),0); dump("chassis_driver",&c.body,v3(0,0,0),0);
  float x=c.wheel_x-0.12f;
  dump("wheel_front_left",&c.wheel,v3(x,c.wheel_r,c.wheel_zf),0); dump("wheel_front_right",&c.wheel,v3(-x,c.wheel_r,c.wheel_zf),1);
  dump("wheel_rear_left",&c.wheel_rl,v3(x,c.rl_r,c.wheel_zr),0); dump("wheel_rear_right",&c.wheel_rr,v3(-x,c.rr_r,c.wheel_zr),1);
  fclose(o); fclose(mt); printf("vertices %d, painted triangles %d\n",nv-1,c.skin.n/3); return 0; }
