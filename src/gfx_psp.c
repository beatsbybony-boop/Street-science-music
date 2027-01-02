#include <math.h>
/* PSP backend (sceGu). Same API as gfx_host.c */
#include "prof.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include "gfx.h"
#define BUF_W 512
static unsigned int __attribute__((aligned(16))) list[65536];   /* 256 KB: a frame uses a few thousand words */
#define POOL_N 80000
static Vtx __attribute__((aligned(16))) pool[POOL_N]; /* one buffer: gfx_end waits for the GE before it is reused */
static int pn;
typedef struct { int w,h,rep; uint32_t *px;  int fmt16; const uint32_t *pal; } Tex;
static Tex tx[192]; static int ntx, cur=-1, mode2d;
int gfx_frame_tris, gfx_frame_calls, gfx_heap_kb;
void gfx_init(void){
  sceGuInit(); sceGuStart(GU_DIRECT,list);
  sceGuDrawBuffer(GU_PSM_8888,(void*)0,BUF_W);
  sceGuDispBuffer(SCR_W,SCR_H,(void*)0x88000,BUF_W);
  sceGuDepthBuffer((void*)0x110000,BUF_W);
  sceGuOffset(2048-(SCR_W/2),2048-(SCR_H/2));
  sceGuViewport(2048,2048,SCR_W,SCR_H);
  sceGuDepthRange(65535,0);
  sceGuScissor(0,0,SCR_W,SCR_H); sceGuEnable(GU_SCISSOR_TEST);
  sceGuDepthFunc(GU_GEQUAL); sceGuEnable(GU_DEPTH_TEST);
  sceGuShadeModel(GU_SMOOTH);
  sceGuDisable(GU_CULL_FACE);
  sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_CLIP_PLANES);
  sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);
  sceGuAlphaFunc(GU_GREATER,8,0xff); sceGuEnable(GU_ALPHA_TEST);
  sceGuTexFilter(GU_LINEAR,GU_LINEAR);
  sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
  sceGuFinish(); sceGuSync(0,0); sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);
}
#ifdef AUTOTEST
#include <stdio.h>
unsigned prof_us[PR_N]; static unsigned prof_last;
void prof_mark(int b){ unsigned t=sceKernelGetSystemTimeLow(); prof_us[b]+=t-prof_last; prof_last=t; }
void prof_reset(void){ for(int i=0;i<PR_N;i++) prof_us[i]=0; }
void prof_print(const char*tag,int n){ static const char*nm[PR_N]={"update","sky","world","build","ent","hud","gpu","vblank","trees","lamps","cars","peds","cam","ai","walk","spawn"}; if(n<1)n=1; printf("PROF %s ms:",tag); for(int i=0;i<PR_N;i++) printf(" %s %.1f",nm[i],prof_us[i]/1000.0f/n); printf("\n"); }
#endif
void gfx_begin(uint32_t c){
  pn=0; gfx_frame_tris=0; gfx_frame_calls=0; gfx_heap_kb=mallinfo().uordblks/1024; mode2d=0; cur=-1;
  sceGuStart(GU_DIRECT,list);
  sceGuClearColor(c); sceGuClearDepth(0);
  sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);
  sceGuDisable(GU_FOG); sceGuDisable(GU_BLEND); sceGuEnable(GU_DEPTH_TEST);
}
void (*gfx_idle)(unsigned); static unsigned vbl_at;
#define FRAME_US 16683u
void gfx_end(void){ /* sceGuSync below must stay: pool[] is single-buffered */ sceGuFinish(); PROF(PR_HUD);
  if(gfx_idle){ unsigned into=(sceKernelGetSystemTimeLow()-vbl_at)%FRAME_US,spare=into+3800<FRAME_US?FRAME_US-into-2800:0; gfx_idle(spare);   /* 0: this frame is already full */ PROF(PR_BUILD); }
  sceGuSync(0,0); PROF(PR_GPU); sceDisplayWaitVblankStart(); vbl_at=sceKernelGetSystemTimeLow(); sceGuSwapBuffers(); PROF(PR_VBL); }
static float curP[16];
static void set_proj(float bias){ float b[16]; memcpy(b,curP,64); if(bias!=0) for(int k=2;k<16;k+=4) b[k]-=bias*b[k+1]; sceGuSetMatrix(GU_PROJECTION,(const ScePspFMatrix4*)b); }
/* The GE keeps only 24 bits of a float.  Out at 3000 m that is 6 cm steps, which mangles anything small (faces,
 * people, cars).  So it never sees map positions: everything is handed over measured from a point by the camera. */
static float org[3]; static int model_plain=1;
static void load_model(const float*m){ float r[16]; memcpy(r,m,64); r[12]-=org[0]; r[13]-=org[1]; r[14]-=org[2]; sceGuSetMatrix(GU_MODEL,(const ScePspFMatrix4*)r); }
void gfx_set_cam(const float*p,const float*v){
  float r[16]; memcpy(r,v,64); memcpy(curP,p,64); set_proj(0);
  for(int k=0;k<3;k++) org[k]=floorf(-(v[k*4]*v[12]+v[k*4+1]*v[13]+v[k*4+2]*v[14])+0.5f);   /* the eye */
  for(int i=0;i<3;i++) r[12+i]=v[12+i]+v[i]*org[0]+v[4+i]*org[1]+v[8+i]*org[2];
  sceGuSetMatrix(GU_VIEW,(const ScePspFMatrix4*)r);
}
void gfx_model(const float*m){ model_plain=1; for(int i=0;i<16;i++) if(m[i]!=((i%5)==0?1.0f:0.0f)){ model_plain=0; break; } load_model(m); }
void gfx_fog(float n,float f,uint32_t c){ if(f>0){ sceGuFog(n,f,c); sceGuEnable(GU_FOG);} else sceGuDisable(GU_FOG); }
int gfx_tex_create(int w,int h,const uint32_t*px,int rep){
  if(ntx>=192||w<=0||h<=0||!px) return -1;
  Tex*t=&tx[ntx]; t->w=w;t->h=h;t->rep=rep; t->px=(uint32_t*)memalign(16,w*h*4); if(!t->px) return -1; memcpy(t->px,px,w*h*4);
  sceKernelDcacheWritebackRange(t->px,w*h*4); return ntx++; }
int gfx_tex_static(int w,int h,const uint32_t*px){
  if(ntx>=192||!px) return -1;
  Tex*t=&tx[ntx]; t->w=w;t->h=h;t->rep=0; t->px=(uint32_t*)px; sceKernelDcacheWritebackRange(t->px,w*h*4); return ntx++; }
int gfx_tex_static16(int w,int h,const uint16_t*px){
  if(ntx>=192||!px) return -1;
  Tex*t=&tx[ntx]; t->w=w;t->h=h;t->rep=0; t->px=(uint32_t*)px; t->fmt16=1; sceKernelDcacheWritebackRange((void*)px,w*h*2); return ntx++; }
int gfx_tex_static8(int w,int h,const uint8_t*px,const uint32_t*pal){
  if(ntx>=192||!px||!pal) return -1;
  Tex*t=&tx[ntx]; t->w=w;t->h=h;t->rep=0; t->px=(uint32_t*)px; t->pal=pal; sceKernelDcacheWritebackRange((void*)px,w*h); sceKernelDcacheWritebackRange((void*)pal,1024); return ntx++; }
void gfx_tex_repeat(int id){ if(id>=0&&id<ntx) tx[id].rep=1; }
void gfx_tex_update8(int id,const uint8_t*px,const uint32_t*pal){ if(id<0||id>=ntx) return; tx[id].px=(uint32_t*)px; sceKernelDcacheWritebackRange((void*)px,tx[id].w*tx[id].h); sceKernelDcacheWritebackRange((void*)pal,1024); sceGuTexFlush(); }
void gfx_tex(int id){
  cur=id;
  if(id<0||id>=ntx){ sceGuDisable(GU_TEXTURE_2D); return; }
  Tex*t=&tx[id]; sceGuEnable(GU_TEXTURE_2D);
  if(t->pal){ sceGuClutMode(GU_PSM_8888,0,0xff,0); sceGuClutLoad(256/8,t->pal); }
  sceGuTexMode(t->pal?GU_PSM_T8:t->fmt16?GU_PSM_5650:GU_PSM_8888,0,0,0);
  sceGuTexImage(0,t->w,t->h,t->w,t->px);
  sceGuTexWrap(t->rep?GU_REPEAT:GU_CLAMP, t->rep?GU_REPEAT:GU_CLAMP);
}
void gfx_blend(int on){ if(on) sceGuEnable(GU_BLEND); else sceGuDisable(GU_BLEND); }
void gfx_mode2d(int on){ mode2d=on; if(on){ sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_FOG);
    static float p[16],i[16]; memset(p,0,64); p[0]=2.0f/SCR_W; p[5]=-2.0f/SCR_H; p[10]=-1; p[12]=-1; p[13]=1; p[15]=1;
    memset(i,0,64); i[0]=i[5]=i[10]=i[15]=1; gfx_set_cam(p,i); gfx_model(i); }
  else sceGuEnable(GU_DEPTH_TEST); }
Vtx *gfx_alloc(int n){ if(n<=0||pn+n>POOL_N) return NULL; Vtx*r=&pool[pn]; pn+=n; return r; }
void gfx_tris(const Vtx*v,int n){
  if(!v||n<3) return; n-=n%3; gfx_frame_tris+=n/3;
  const Vtx *src=v; uintptr_t a=(uintptr_t)v,b0=(uintptr_t)&pool[0],b1=(uintptr_t)&pool[0]+sizeof(pool);
  int shift=model_plain&&(org[0]!=0||org[1]!=0||org[2]!=0);   /* loose triangles in map positions: take the origin off here */
  if(a<b0||a>=b1||a+(uintptr_t)n*sizeof(Vtx)>b1){ Vtx*d=gfx_alloc(n); if(!d) return; memcpy(d,v,n*sizeof(Vtx)); src=d; }
  if(shift){ Vtx*d=(Vtx*)src; for(int i=0;i<n;i++){ d[i].x-=org[0]; d[i].y-=org[1]; d[i].z-=org[2]; }   /* a pool triangle is drawn once */
    static const float I[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; sceGuSetMatrix(GU_MODEL,(const ScePspFMatrix4*)I); }
  sceKernelDcacheWritebackRange((void*)src,n*sizeof(Vtx));
  sceGuDrawArray(GU_TRIANGLES,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,n,0,src); gfx_frame_calls++;
  if(shift){ static const float I[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; load_model(I); }
}

void gfx_cull(int on){ if(on){ sceGuFrontFace(GU_CCW); sceGuEnable(GU_CULL_FACE); } else sceGuDisable(GU_CULL_FACE); }
void gfx_depth_ro(float bias){ sceGuEnable(GU_DEPTH_TEST); sceGuDepthMask(1); set_proj(bias); }
void gfx_depth_write(int on){ set_proj(0); sceGuDepthMask(on?0:1); if(on) sceGuEnable(GU_DEPTH_TEST); else sceGuDisable(GU_DEPTH_TEST); }
void gfx_static_ready(const Vtx*v,int n){ if(v&&n>0) sceKernelDcacheWritebackRange((void*)v,n*sizeof(Vtx)); }
void gfx_static_tris(const Vtx*v,int n,float ox,float oz){
  if(!v||n<3) return; n-=n%3; gfx_frame_tris+=n/3;
  { float M[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, ox,0,oz,1}; load_model(M); }
  while(n>0){ int k=n>65532?65532:n; sceGuDrawArray(GU_TRIANGLES,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,k,0,v); gfx_frame_calls++; v+=k; n-=k; }
  model_plain=1;   /* whoever draws next loads its own matrix: one fewer per block */
}
