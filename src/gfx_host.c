/* Host (Linux) software rasteriser used to preview the PSP renderer. Same API as gfx_psp.c */
#include "gfx.h"
#include "mathx.h"
#include <stdio.h>
#include <stdlib.h>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#define MAXTEX 128
#define SS 2
static uint32_t *fb; static float *zb;
static float P[16], Vw[16], M[16], PV[16];
static struct { int w,h,rep; uint32_t *px; } tx[MAXTEX]; static int ntx, cur=-1, fogon, mode2d, blend;
static float fnear, ffar; static uint32_t fcol;
static Vtx pool[600000]; static int pn;
int gfx_frame_tris, gfx_frame_calls, gfx_heap_kb;
static int zoff,zro; static float zbias;
void gfx_init(void){ fb=malloc(SCR_W*SCR_H*SS*SS*4); zb=malloc(SCR_W*SCR_H*SS*SS*4); if(!fb||!zb){ fprintf(stderr,"out of memory: framebuffer\n"); exit(1); } }
void gfx_begin(uint32_t c){ if(!fb||!zb) return; for(int i=0;i<SCR_W*SCR_H*SS*SS;i++){fb[i]=c;zb[i]=1e30f;} pn=0; gfx_frame_tris=0; gfx_frame_calls=0;
#if defined(__GLIBC__)
  gfx_heap_kb=mallinfo().uordblks/1024;
#else
  gfx_heap_kb=0;
#endif
  mat_id(M); mat_id(Vw); mat_id(P); fogon=0; mode2d=0; blend=0; cur=-1; }
void (*gfx_idle)(unsigned);
void gfx_end(void){ if(gfx_idle) gfx_idle(1000000); }
void gfx_set_cam(const float*p,const float*v){ memcpy(P,p,64); memcpy(Vw,v,64); }
void gfx_model(const float*m){ memcpy(M,m,64); }
void gfx_fog(float n,float f,uint32_t c){ fogon=f>0; fnear=n; ffar=f; fcol=c; }
int gfx_tex_create(int w,int h,const uint32_t*px,int rep){ if(ntx>=MAXTEX||w<=0||h<=0||!px) return -1; uint32_t*m=malloc(w*h*4); if(!m) return -1; tx[ntx].w=w;tx[ntx].h=h;tx[ntx].rep=rep;tx[ntx].px=m;memcpy(tx[ntx].px,px,w*h*4);return ntx++; }
int gfx_tex_static(int w,int h,const uint32_t*px){ return gfx_tex_create(w,h,px,0); }
int gfx_tex_static16(int w,int h,const uint16_t*px){ uint32_t*m=malloc((size_t)w*h*4); if(!m) return -1; for(int i=0;i<w*h;i++){ unsigned v=px[i],r=v&31,g=(v>>5)&63,b=(v>>11)&31; m[i]=0xFF000000u|((b<<3|b>>2)<<16)|((g<<2|g>>4)<<8)|(r<<3|r>>2); } int id=gfx_tex_create(w,h,m,0); free(m); return id; }
int gfx_tex_static8(int w,int h,const uint8_t*px,const uint32_t*pal){ uint32_t*m=malloc((size_t)w*h*4); if(!m) return -1; for(int i=0;i<w*h;i++) m[i]=pal[px[i]]; int id=gfx_tex_create(w,h,m,0); free(m); return id; }
void gfx_tex_repeat(int id){ if(id>=0&&id<ntx) tx[id].rep=1; }
void gfx_tex_update8(int id,const uint8_t*px,const uint32_t*pal){ if(id<0||id>=ntx) return; for(int i=0;i<tx[id].w*tx[id].h;i++) tx[id].px[i]=pal[px[i]]; }
void gfx_tex(int id){ cur=(id>=0&&id<ntx)?id:-1; }
void gfx_blend(int on){ blend=on; }
static int cullon; void gfx_cull(int on){ cullon=on; }
void gfx_mode2d(int on){ mode2d=on; if(on){ mat_ortho(P,0,SCR_W,SCR_H,0,-1,1); mat_id(Vw); mat_id(M); } }
Vtx *gfx_alloc(int n){ if(n<=0||pn+n>600000) return NULL; Vtx*r=pool+pn; pn+=n; return r; }
typedef struct { float x,y,z,w,u,v,r,g,b,a; } PV4;
static void raster(PV4*a,PV4*b,PV4*c){
  float minx=fminf(a->x,fminf(b->x,c->x)),maxx=fmaxf(a->x,fmaxf(b->x,c->x)),miny=fminf(a->y,fminf(b->y,c->y)),maxy=fmaxf(a->y,fmaxf(b->y,c->y));
  int x0=(int)fmaxf(0,floorf(minx)),x1=(int)fminf(SCR_W*SS-1,ceilf(maxx)),y0=(int)fmaxf(0,floorf(miny)),y1=(int)fminf(SCR_H*SS-1,ceilf(maxy));
  float den=(b->y-c->y)*(a->x-c->x)+(c->x-b->x)*(a->y-c->y); if(fabsf(den)<1e-8f) return; if(cullon&&den>0) return;
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
    float px=x+0.5f,py=y+0.5f;
    float l0=((b->y-c->y)*(px-c->x)+(c->x-b->x)*(py-c->y))/den, l1=((c->y-a->y)*(px-c->x)+(a->x-c->x)*(py-c->y))/den, l2=1-l0-l1;
    if(l0<-1e-4f||l1<-1e-4f||l2<-1e-4f) continue;
    float z=l0*a->z+l1*b->z+l2*c->z; int i=y*SCR_W*SS+x; if(!mode2d && !zoff && z>=zb[i]) continue;
    /* perspective-correct */
    float iw=l0/a->w+l1/b->w+l2/c->w, k0=l0/a->w/iw,k1=l1/b->w/iw,k2=l2/c->w/iw;
    float r=k0*a->r+k1*b->r+k2*c->r,g=k0*a->g+k1*b->g+k2*c->g,bb=k0*a->b+k1*b->b+k2*c->b,al=k0*a->a+k1*b->a+k2*c->a;
    if(cur>=0){ float u=k0*a->u+k1*b->u+k2*c->u,v=k0*a->v+k1*b->v+k2*c->v; int w=tx[cur].w,h=tx[cur].h;
      if(tx[cur].rep){u-=floorf(u);v-=floorf(v);} else {u=fminf(fmaxf(u,0),0.9999f);v=fminf(fmaxf(v,0),0.9999f);}
      /* bilinear */ float fu=u*w-0.5f,fv=v*h-0.5f; int iu=(int)floorf(fu),iv=(int)floorf(fv); float du=fu-iu,dv=fv-iv; float acc[4]={0,0,0,0};
      for(int q=0;q<4;q++){ int uu=iu+(q&1),vv=iv+(q>>1); float wt=((q&1)?du:1-du)*((q>>1)?dv:1-dv);
        if(tx[cur].rep){uu=((uu%w)+w)%w;vv=((vv%h)+h)%h;} else {uu=uu<0?0:uu>=w?w-1:uu;vv=vv<0?0:vv>=h?h-1:vv;}
        uint32_t t=tx[cur].px[vv*w+uu]; acc[0]+=wt*(t&255);acc[1]+=wt*((t>>8)&255);acc[2]+=wt*((t>>16)&255);acc[3]+=wt*(t>>24); }
      r=r*acc[0]/255;g=g*acc[1]/255;bb=bb*acc[2]/255;al=al*acc[3]/255; }
    if(al<0.04f) continue;
    if(fogon && !mode2d){ float d=a->w*k0+b->w*k1+c->w*k2; float f=(d-fnear)/(ffar-fnear); f=f<0?0:f>1?1:f; float fr=(fcol&255)/255.f,fg=((fcol>>8)&255)/255.f,fb2=((fcol>>16)&255)/255.f; r=r*(1-f)+fr*f;g=g*(1-f)+fg*f;bb=bb*(1-f)+fb2*f; }
    uint32_t o=fb[i]; if(blend && al<0.999f){ float or_=(o&255)/255.f,og=((o>>8)&255)/255.f,ob=((o>>16)&255)/255.f; r=r*al+or_*(1-al);g=g*al+og*(1-al);bb=bb*al+ob*(1-al);} 
    int R=r*255>255?255:(int)(r*255),G=g*255>255?255:(int)(g*255),B=bb*255>255?255:(int)(bb*255); fb[i]=RGBA(R,G,B,255); if(!mode2d && !zoff && !zro) zb[i]=z; }
}
static int clipnear(PV4*in,int n,PV4*out){ int m=0; for(int i=0;i<n;i++){ PV4*a=&in[i],*b=&in[(i+1)%n]; int ia=a->w>0.1f, ib=b->w>0.1f; if(ia) out[m++]=*a; if(ia!=ib){ float t=(0.1f-a->w)/(b->w-a->w); PV4 r; float*pa=(float*)a,*pb=(float*)b,*pr=(float*)&r; for(int k=0;k<10;k++)pr[k]=pa[k]+(pb[k]-pa[k])*t; r.w=0.1f; out[m++]=r; } } return m; }
void gfx_tris(const Vtx*v,int n){
  if(!v||n<3) return; gfx_frame_calls++;
  float MV[16],MVP[16]; if(mode2d){ mat_id(MV); memcpy(MVP,P,64);} else { mat_mul(MV,Vw,M); { float Pb[16]; memcpy(Pb,P,64); if(zbias!=0){ for(int k=2;k<16;k+=4) Pb[k]-=zbias*Pb[k+1]; } mat_mul(MVP,Pb,MV);} } 
  for(int t=0;t+2<n;t+=3){ PV4 q[3],c[8],c2[8]; for(int k=0;k<3;k++){ const Vtx*s=&v[t+k]; float *m=MVP; float x=s->x,y=s->y,z=s->z;
      float cx=m[0]*x+m[4]*y+m[8]*z+m[12],cy=m[1]*x+m[5]*y+m[9]*z+m[13],cz=m[2]*x+m[6]*y+m[10]*z+m[14],cw=m[3]*x+m[7]*y+m[11]*z+m[15];
      q[k]=(PV4){cx,cy,cz,cw,s->u,s->v,(s->col&255)/255.f,((s->col>>8)&255)/255.f,((s->col>>16)&255)/255.f,(s->col>>24)/255.f}; }
    int m=clipnear(q,3,c); if(m<3) continue; gfx_frame_tris++;
    for(int k=0;k<m;k++){ float iw=1/c[k].w; float nx=c[k].x*iw,ny=c[k].y*iw,nz=c[k].z*iw; c2[k]=c[k]; c2[k].x=(nx*0.5f+0.5f)*SCR_W*SS; c2[k].y=(0.5f-ny*0.5f)*SCR_H*SS; c2[k].z=nz; }
    for(int k=1;k+1<m;k++) raster(&c2[0],&c2[k],&c2[k+1]); }
}
void host_save_ppm(const char*fn){ if(!fb) return; FILE*f=fopen(fn,"wb"); if(!f) return; fprintf(f,"P6\n%d %d\n255\n",SCR_W,SCR_H); for(int y=0;y<SCR_H;y++)for(int x=0;x<SCR_W;x++){ int r=0,g=0,b=0; for(int j=0;j<SS;j++)for(int i=0;i<SS;i++){ uint32_t p=fb[(y*SS+j)*SCR_W*SS+x*SS+i]; r+=p&255;g+=(p>>8)&255;b+=(p>>16)&255; } fputc(r/(SS*SS),f);fputc(g/(SS*SS),f);fputc(b/(SS*SS),f);} fclose(f); }

void gfx_depth_write(int on){ zoff=!on; zro=0; zbias=0; }
void gfx_depth_ro(float bias){ zoff=0; zro=1; zbias=bias; }
void gfx_static_ready(const Vtx*v,int n){ (void)v; (void)n; }
void gfx_static_tris(const Vtx*v,int n,float ox,float oz){ static Vtx t[3000];
  for(int a=0;a+2<n;a+=3000){ int k=n-a>3000?3000:n-a; for(int i=0;i<k;i++){ t[i]=v[a+i]; t[i].x+=ox; t[i].z+=oz; } gfx_tris(t,k); } }
