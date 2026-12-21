#include "model.h"
#include <stdlib.h>
V3 SUN={-0.45f,0.75f,-0.5f};
int mdl_detail=2;
#ifndef NPC_SIDES
#define NPC_SIDES 8
#endif
#ifndef NPC_LAT
#define NPC_LAT 6
#endif
#ifndef NPC_LON
#define NPC_LON 10
#endif
int hum_style=0; uint32_t hum_acc=0, hum_shoe=0;
static int need(Mesh*m,int k){ if(m->n+k>m->cap){ int nc=(m->cap?m->cap*2:256); while(nc<m->n+k)nc*=2;
    V3*np=realloc(m->p,nc*sizeof(V3)); if(!np){ mesh_free(m); return 0; } m->p=np;
    int8_t*nn=realloc(m->nm,nc*4); if(!nn){ mesh_free(m); return 0; } m->nm=nn;
    uint32_t*nc2=realloc(m->c,nc*4); if(!nc2){ mesh_free(m); return 0; } m->c=nc2;
    m->cap=nc; } return 1; }
void mesh_free(Mesh*m){ free(m->p);free(m->nm);free(m->c);memset(m,0,sizeof*m); }
static void pv(Mesh*m,V3 p,V3 n,uint32_t c,float sp){ if(!m->p||m->n>=m->cap) return; m->p[m->n]=p;{ int8_t*q=&m->nm[m->n*4]; q[0]=(int8_t)lrintf(n.x*127); q[1]=(int8_t)lrintf(n.y*127); q[2]=(int8_t)lrintf(n.z*127); q[3]=sp<0?-1:(int8_t)lrintf(fminf(sp,1.0f)*120); } m->c[m->n]=c;m->n++; }
static void tri(Mesh*m,V3 a,V3 na,V3 b,V3 nb,V3 c,V3 nc,uint32_t col,float sp){ if(!need(m,3)) return; pv(m,a,na,col,sp);pv(m,b,nb,col,sp);pv(m,c,nc,col,sp); }
void m_quad(Mesh*m,V3 a,V3 b,V3 c,V3 d,uint32_t col,float sp){ V3 n=v3norm(v3cross(v3sub(b,a),v3sub(c,a))); tri(m,a,n,b,n,c,n,col,sp); tri(m,a,n,c,n,d,n,col,sp); }
static void quad_n(Mesh*m,V3 a,V3 b,V3 c,V3 d,V3 na,V3 nb,V3 nc,V3 nd,uint32_t col,float sp){ tri(m,a,na,b,nb,c,nc,col,sp); tri(m,a,na,c,nc,d,nd,col,sp); }
void m_box(Mesh*m,V3 c,V3 s,uint32_t col){ /* centred x/z, base at c.y */
  if(mdl_detail==0){ float ar=fmaxf(s.x*s.y,fmaxf(s.y*s.z,s.x*s.z)); if(ar<0.06f) return; }
  if((mdl_detail==1||mdl_detail==3) && ((s.x<0.025f && s.y<0.05f) || (s.y<0.025f && s.z<0.025f))) return;
  float x=s.x/2,z=s.z/2,h=s.y; V3 P[8]={v3(c.x-x,c.y,c.z-z),v3(c.x+x,c.y,c.z-z),v3(c.x+x,c.y,c.z+z),v3(c.x-x,c.y,c.z+z),v3(c.x-x,c.y+h,c.z-z),v3(c.x+x,c.y+h,c.z-z),v3(c.x+x,c.y+h,c.z+z),v3(c.x-x,c.y+h,c.z+z)};
  m_quad(m,P[3],P[2],P[6],P[7],col,0); m_quad(m,P[1],P[0],P[4],P[5],col,0); m_quad(m,P[0],P[3],P[7],P[4],col,0); m_quad(m,P[2],P[1],P[5],P[6],col,0); m_quad(m,P[4],P[7],P[6],P[5],col,0); m_quad(m,P[0],P[1],P[2],P[3],col,0); }
void m_tube(Mesh*m,V3 p0,V3 p1,float r0,float r1,uint32_t col,int n,float sq){
  int caps=1; if(mdl_detail==1){ if(n>6)n=6; if(r0<0.05f){ n=3; caps=0; } } else if(mdl_detail==3){ if(n>NPC_SIDES)n=NPC_SIDES; if(r0<0.045f){ n=4; caps=0; } } else if(mdl_detail==0){ if(n>5)n=5; caps=0; }
  V3 ax=v3norm(v3sub(p1,p0)); V3 ref=fabsf(ax.z)<0.9f?v3(0,0,1):v3(1,0,0); V3 u=v3norm(v3cross(ax,ref)),w=v3cross(ax,u);
  for(int k=0;k<n;k++){ float t0=6.2831853f*k/n,t1=6.2831853f*(k+1)/n;
    V3 d0=v3add(v3mul(u,cosf(t0)),v3mul(w,sinf(t0)*sq)),d1=v3add(v3mul(u,cosf(t1)),v3mul(w,sinf(t1)*sq));
    V3 n0=v3norm(v3add(v3mul(u,cosf(t0)),v3mul(w,sinf(t0)/(sq>0.01f?sq:1)))),n1=v3norm(v3add(v3mul(u,cosf(t1)),v3mul(w,sinf(t1)/(sq>0.01f?sq:1))));
    V3 a=v3add(p0,v3mul(d0,r0)),b=v3add(p0,v3mul(d1,r0)),c=v3add(p1,v3mul(d1,r1)),d=v3add(p1,v3mul(d0,r1));
    quad_n(m,a,b,c,d,n0,n1,n1,n0,col,0.15f);
    /* end caps */
    if(caps){ tri(m,p0,v3mul(ax,-1),b,v3mul(ax,-1),a,v3mul(ax,-1),col,0); tri(m,p1,ax,d,ax,c,ax,col,0); } } }
void m_blob(Mesh*m,V3 c,V3 r,uint32_t col,int nl,int nm){
  if(mdl_detail==1){ if(nl>4)nl=4; if(nm>7)nm=7; } else if(mdl_detail==3){ if(nl>NPC_LAT)nl=NPC_LAT; if(nm>NPC_LON)nm=NPC_LON; } else if(mdl_detail==0){ nl=2; if(nm>5)nm=5; }
  for(int i=0;i<nl;i++){ float la0=-1.5707963f+3.1415926f*i/nl,la1=-1.5707963f+3.1415926f*(i+1)/nl;
    for(int k=0;k<nm;k++){ float lo0=6.2831853f*k/nm,lo1=6.2831853f*(k+1)/nm;
      #define BP(la,lo) v3(c.x+r.x*cosf(la)*cosf(lo),c.y+r.y*sinf(la),c.z+r.z*cosf(la)*sinf(lo))
      #define BN(la,lo) v3norm(v3(cosf(la)*cosf(lo)/r.x,sinf(la)/r.y,cosf(la)*sinf(lo)/r.z))
      if(i==0) tri(m,BP(la0,lo0),BN(la0,lo0),BP(la1,lo1),BN(la1,lo1),BP(la1,lo0),BN(la1,lo0),col,0.12f);
      else if(i==nl-1) tri(m,BP(la0,lo0),BN(la0,lo0),BP(la0,lo1),BN(la0,lo1),BP(la1,lo0),BN(la1,lo0),col,0.12f);
      else quad_n(m,BP(la0,lo0),BP(la0,lo1),BP(la1,lo1),BP(la1,lo0),BN(la0,lo0),BN(la0,lo1),BN(la1,lo1),BN(la1,lo0),col,0.12f); } } }
static uint32_t shadec(uint32_t c,float k){ int r=(c&255)*k,g=((c>>8)&255)*k,b=((c>>16)&255)*k; if(r>255)r=255;if(g>255)g=255;if(b>255)b=255; return RGBA(r,g,b,c>>24); }
void m_loft(Mesh*m,const Sec*s,int n,int kind,uint32_t body,uint32_t glass,uint32_t roof,float spec){
  V3 ring[16][7]; int np=6;
  for(int i=0;i<n;i++){ float z=s[i].z,hw=s[i].hw,yb=s[i].yb,yt=s[i].yt;
    if(kind==0){ V3 q[6]={v3(-hw,yb,z),v3(-hw,yt-0.14f,z),v3(-hw+0.12f,yt,z),v3(hw-0.12f,yt,z),v3(hw,yt-0.14f,z),v3(hw,yb,z)}; memcpy(ring[i],q,sizeof q);} 
    else { V3 q[6]={v3(-hw,yb,z),v3(-hw*0.9f,yt-0.12f,z),v3(-hw*0.72f,yt,z),v3(hw*0.72f,yt,z),v3(hw*0.9f,yt-0.12f,z),v3(hw,yb,z)}; memcpy(ring[i],q,sizeof q);} }
  V3 ctr=v3(0,kind==0?0.6f:1.2f,0);
  for(int i=0;i<n-1;i++) for(int e=0;e<np-1;e++){ V3 a=ring[i][e],b=ring[i][e+1],c=ring[i+1][e+1],d=ring[i+1][e];
      uint32_t col=kind==0?body:(e==2?roof:glass); V3 nn=v3norm(v3cross(v3sub(b,a),v3sub(d,a))); V3 mid=v3mul(v3add(v3add(a,b),v3add(c,d)),0.25f); V3 out=v3sub(mid,v3(ctr.x,ctr.y,mid.z)); if(v3dot(nn,out)<0)nn=v3mul(nn,-1);
      V3 A=a,B=b,C=c,D=d; if(v3dot(v3cross(v3sub(b,a),v3sub(d,a)),nn)<0){A=b;B=a;C=d;D=c;}
      quad_n(m,A,B,C,D,nn,nn,nn,nn,col,spec); }
  for(int k=0;k<2;k++){ int i=k?n-1:0; V3 nn=v3(0,0,k?1:-1); uint32_t col=kind==0?body:glass; for(int e=1;e+1<np;e++){ if(k) tri(m,ring[i][0],nn,ring[i][e],nn,ring[i][e+1],nn,col,0); else tri(m,ring[i][0],nn,ring[i][e+1],nn,ring[i][e],nn,col,0);} } }
void mesh_draw(const Mesh*m,const float*M,float amb,float tr,float tg,float tb){
  if(!m->n) return; Vtx*v=gfx_alloc(m->n); if(!v) return; gfx_model(M); gfx_tex(-1);
  /* dot(M*n,SUN) == dot(n,transpose(M)*SUN) */
  V3 ls=v3(M[0]*SUN.x+M[1]*SUN.y+M[2]*SUN.z, M[4]*SUN.x+M[5]*SUN.y+M[6]*SUN.z, M[8]*SUN.x+M[9]*SUN.y+M[10]*SUN.z);
  for(int i=0;i<m->n;i++){ const int8_t*q=&m->nm[i*4]; float lam=(q[0]*ls.x+q[1]*ls.y+q[2]*ls.z)*(1.0f/127.0f); if(lam<0)lam=0; uint32_t c=m->c[i]; float sp=q[3]<0?-1.0f:q[3]*(1.0f/120.0f);
    float k=amb+0.8f*lam, r=(c&255)*k*tr,g=((c>>8)&255)*k*tg,b=((c>>16)&255)*k*tb;
    if(sp<0){ r=(c&255);g=((c>>8)&255);b=((c>>16)&255); } else if(sp>0){ float s=sp*255*lam*lam*lam*lam; r+=s;g+=s;b+=s; }
    v[i].x=m->p[i].x;v[i].y=m->p[i].y;v[i].z=m->p[i].z;v[i].u=v[i].v=0; v[i].col=RGBA(r>255?255:(int)r,g>255?255:(int)g,b>255?255:(int)b,255); }
  gfx_tris(v,m->n); }
/* ---------------- humanoid (feet at y=0, faces +z) ---------------- */
void build_human(Humanoid*h,uint32_t jacket,uint32_t jd,uint32_t pants,uint32_t skin,uint32_t hair,uint32_t cap,int bony){
  memset(h,0,sizeof*h); uint32_t shoe=hum_shoe?hum_shoe:RGBA(238,238,240,255), sole=RGBA(40,40,46,255), pl=shadec(pants,0.9f);
  for(int s=0;s<2;s++){ float sx=s?0.11f:-0.11f; Mesh*L=&h->part[s?BONY_LEG_R:BONY_LEG_L]; /* pivot at hip (0,0.92,0): coords relative to hip */
    m_tube(L,v3(sx,0,0),v3(sx*1.1f,-0.42f,0.02f),0.10f,0.082f,pants,10,1);
    m_tube(L,v3(sx*1.1f,-0.42f,0.02f),v3(sx*1.15f,-0.80f,0),0.082f,0.062f,(hum_style&HS_SHORTS)?skin:pl,10,1);
    m_tube(L,v3(sx*1.15f,-0.78f,0),v3(sx*1.15f,-0.86f,0),0.072f,0.072f,(hum_style&HS_SHORTS)?RGBA(236,236,238,255):shadec(pants,0.6f),8,1);
    m_blob(L,v3(sx*1.15f,-0.89f,0.06f),v3(0.075f,0.045f,0.14f),shoe,5,10);
    m_box(L,v3(sx*1.15f,-0.92f,0.06f),v3(0.15f,0.02f,0.27f),sole); }
  Mesh*T=&h->part[BONY_TORSO]; /* pivot at hip (0,0.92,0) */
  m_blob(T,v3(0,0.0f,0),v3(0.20f,0.10f,0.12f),pants,5,12);
  m_tube(T,v3(0,0.0f,0),v3(0,0.11f,0),0.20f,0.20f,RGBA(30,30,36,255),12,0.62f);
  m_tube(T,v3(0,-0.02f,0),v3(0,0.18f,0),0.205f,0.205f,jd,14,0.6f);
  m_tube(T,v3(0,0.14f,0),v3(0,0.58f,0),0.205f,0.23f,jacket,14,0.58f);
  m_box(T,v3(0,0.005f,0.122f),v3(0.045f,0.05f,0.02f),RGBA(206,176,84,255));
  m_blob(T,v3(0,0.60f,0),v3(0.25f,0.10f,0.14f),jacket,5,14);
  m_tube(T,v3(0,0.64f,0),v3(0,0.74f,0),0.14f,0.09f,jd,12,0.9f);
  m_blob(T,v3(0,0.76f,0),v3(0.07f,0.08f,0.07f),shadec(skin,0.85f),4,8);
  m_blob(T,v3(0,0.93f,0.0f),v3(0.115f,0.135f,0.125f),skin,8,14);
  if(!(hum_style&HS_BALD)) m_blob(T,v3(0,0.98f,-0.015f),v3(0.12f,0.12f,0.13f),hair,6,14);
  if(hum_style&HS_LONG_HAIR) m_blob(T,v3(0,0.84f,-0.075f),v3(0.125f,0.2f,0.09f),hair,6,12);
  if(hum_style&HS_HOODIE){ m_blob(T,v3(0,0.70f,-0.10f),v3(0.17f,0.09f,0.11f),jacket,5,12); m_box(T,v3(0,0.2f,0.205f),v3(0.26f,0.1f,0.03f),jd); }
  m_blob(T,v3(-0.115f,0.92f,0),v3(0.02f,0.045f,0.035f),shadec(skin,0.85f),4,6); m_blob(T,v3(0.115f,0.92f,0),v3(0.02f,0.045f,0.035f),shadec(skin,0.85f),4,6);
  /* face: eyes, brows, nose, mouth (front, +z) */
  m_box(T,v3(-0.045f,0.945f,0.115f),v3(0.04f,0.018f,0.02f),RGBA(250,250,250,255)); m_box(T,v3(0.045f,0.945f,0.115f),v3(0.04f,0.018f,0.02f),RGBA(250,250,250,255));
  m_box(T,v3(-0.045f,0.947f,0.124f),v3(0.018f,0.014f,0.012f),RGBA(30,20,16,255)); m_box(T,v3(0.045f,0.947f,0.124f),v3(0.018f,0.014f,0.012f),RGBA(30,20,16,255));
  m_box(T,v3(-0.045f,0.972f,0.118f),v3(0.055f,0.012f,0.02f),shadec(hair,0.8f)); m_box(T,v3(0.045f,0.972f,0.118f),v3(0.055f,0.012f,0.02f),shadec(hair,0.8f));
  m_box(T,v3(0,0.905f,0.125f),v3(0.03f,0.04f,0.03f),shadec(skin,0.9f)); m_box(T,v3(0,0.862f,0.115f),v3(0.07f,0.012f,0.02f),RGBA(110,50,48,255));
  if(hum_style&HS_TIE){ m_box(T,v3(0,0.62f,0.145f),v3(0.16f,0.12f,0.02f),RGBA(240,240,244,255)); m_box(T,v3(0,0.3f,0.24f),v3(0.02f,0.45f,0.02f),RGBA(120,20,26,255)); } m_box(T,v3(-0.12f,0.12f,0.215f),v3(0.07f,0.1f,0.02f),shadec(jd,0.8f)); m_box(T,v3(0.12f,0.12f,0.215f),v3(0.07f,0.1f,0.02f),shadec(jd,0.8f));
  if(!bony&&(hum_style&HS_GLASSES)){ uint32_t gl=RGBA(16,16,20,255); m_box(T,v3(-0.052f,0.928f,0.122f),v3(0.075f,0.05f,0.02f),gl); m_box(T,v3(0.052f,0.928f,0.122f),v3(0.075f,0.05f,0.02f),gl); m_box(T,v3(0,0.945f,0.126f),v3(0.03f,0.012f,0.016f),gl); }
  if(!bony&&(hum_style&HS_HAT)){ m_blob(T,v3(0,1.0f,-0.005f),v3(0.126f,0.085f,0.138f),hum_acc,5,12); m_tube(T,v3(0,0.968f,-0.003f),v3(0,0.99f,-0.003f),0.124f,0.126f,shadec(hum_acc,0.8f),12,1.1f); }
  if(!bony&&(hum_style&HS_PACK)){ m_blob(T,v3(0,0.38f,-0.17f),v3(0.14f,0.2f,0.07f),hum_acc,5,10); for(int s=-1;s<=1;s+=2) m_tube(T,v3(s*0.11f,0.6f,-0.04f),v3(s*0.12f,0.22f,-0.12f),0.02f,0.02f,shadec(hum_acc,0.7f),5,1); }
  if(bony){ m_tube(T,v3(0,1.03f,0),v3(0,1.10f,0),0.14f,0.125f,cap,14,1.0f); m_tube(T,v3(0,0.99f,0),v3(0,1.03f,0),0.14f,0.14f,RGBA(200,40,44,255),14,1.0f);
    m_box(T,v3(0,1.0f,0.14f),v3(0.2f,0.018f,0.15f),cap); /* brim */
    m_blob(T,v3(0,0.36f,-0.19f),v3(0.15f,0.22f,0.08f),RGBA(44,66,156,255),6,12); m_blob(T,v3(0,0.28f,-0.25f),v3(0.09f,0.07f,0.03f),RGBA(30,44,110,255),4,8);
    m_blob(T,v3(0,0.5f,-0.17f),v3(0.1f,0.06f,0.03f),RGBA(245,215,60,255),4,8);
    for(int s=-1;s<=1;s+=2) m_tube(T,v3(s*0.11f,0.58f,-0.1f),v3(s*0.12f,0.2f,-0.14f),0.02f,0.02f,RGBA(24,34,90,255),6,1); }
  else if(!(hum_style&HS_BALD)){ m_tube(T,v3(0,1.0f,0),v3(0,1.07f,0),0.125f,0.115f,hair,12,1.0f); }
  for(int s=0;s<2;s++){ float sx=s?1:-1; Mesh*A=&h->part[s?BONY_ARM_R:BONY_ARM_L]; /* pivot at shoulder (±0.29,1.5,0) */
    m_tube(A,v3(0,0,0),v3(sx*0.04f,-0.28f,0),0.075f,0.065f,jacket,10,1); m_tube(A,v3(sx*0.04f,-0.28f,0),v3(sx*0.03f,-0.52f,0.02f),0.065f,0.052f,(hum_style&HS_SHORT_SLEEVES)?skin:jacket,10,1);
    if(!(hum_style&HS_SHORT_SLEEVES)) m_tube(A,v3(sx*0.03f,-0.50f,0.02f),v3(sx*0.03f,-0.56f,0.02f),0.06f,0.06f,jd,10,1); m_blob(A,v3(sx*0.03f,-0.62f,0.025f),v3(0.045f,0.065f,0.05f),skin,5,8);
    if(s==1&&!bony&&(hum_style&HS_BAG)){ m_tube(A,v3(0.03f,-0.64f,0.025f),v3(0.03f,-0.76f,0.03f),0.012f,0.012f,shadec(hum_acc,0.6f),4,1); m_box(A,v3(0.03f,-0.96f,0.03f),v3(0.07f,0.2f,0.26f),hum_acc); } }
  /* fabric: per-vertex brightness noise and darker waist/hem so cloth does not read as flat plastic */
  for(int pi=0;pi<BONY_N;pi++){ Mesh*m=&h->part[pi]; if(!m->p) continue; for(int i=0;i<m->n;i++){ V3 q=m->p[i]; unsigned hh=((unsigned)(int)(q.x*517.f)*73856093u)^((unsigned)(int)(q.y*911.f)*19349663u)^((unsigned)(int)(q.z*733.f)*83492791u); float nz=((hh>>8)&255)/255.0f-0.5f; float k=1.0f+nz*0.09f;
      if(pi==BONY_TORSO){ float t=(q.y+0.02f)/0.4f; if(t<0)t=0; if(t>1)t=1; if(q.y<0.62f) k*=0.86f+0.14f*t; } else if(pi==BONY_LEG_L||pi==BONY_LEG_R){ if(q.y>-0.12f) k*=0.88f; else if(q.y<-0.76f) k*=0.93f; }
      uint32_t c=m->c[i]; int r=(int)((c&255)*k),g=(int)(((c>>8)&255)*k),b=(int)(((c>>16)&255)*k); if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; m->c[i]=RGBA(r,g,b,c>>24); } } }
void draw_human(const Humanoid*h,V3 pos,float yaw,float walk,float amb,float tr,float tg,float tb,int run){
  float M0[16],R[16],T[16],X[16],M[16]; float sw=sinf(walk)*(run?0.9f:0.6f); float bob=fabsf(cosf(walk))*0.03f*(run?1.5f:1);
  mat_trans(T,pos.x,pos.y+bob,pos.z); mat_roty(R,yaw); mat_mul(M0,T,R);
  float lean[16]; mat_rotx(lean,run?0.10f:0.03f);
  for(int i=0;i<BONY_N;i++){ float P[16],Rx[16],U[16]; V3 piv; float ang=0;
    switch(i){case BONY_LEG_L: piv=v3(0,0.92f,0); ang=sw; break; case BONY_LEG_R: piv=v3(0,0.92f,0); ang=-sw; break;
      case BONY_TORSO: piv=v3(0,0.92f,0); ang=0; break; case BONY_ARM_L: piv=v3(-0.29f,1.50f,0); ang=-sw*0.9f; break; default: piv=v3(0.29f,1.50f,0); ang=sw*0.9f; }
    mat_trans(P,piv.x,piv.y,piv.z); if(i==BONY_TORSO){ memcpy(Rx,lean,64);} else mat_rotx(Rx,ang);
    mat_mul(U,P,Rx); if(i==BONY_ARM_L||i==BONY_ARM_R){ /* arms hang from torso lean too */ float tl[16],P0[16]; mat_trans(P0,0,0.92f,0); mat_mul(tl,P0,lean); float t2[16],iP[16]; mat_trans(iP,piv.x,piv.y-0.92f,piv.z); mat_mul(t2,iP,Rx); mat_mul(U,tl,t2); }
    mat_mul(M,M0,U); mesh_draw(&h->part[i],M,amb,tr,tg,tb); } }
/* ---------------- vehicles (rear -z, nose +z, wheels y=r) ---------------- */
void build_car(CarModel*c,int kind,uint32_t col,uint32_t trim){
  memset(c,0,sizeof*c); uint32_t glass=RGBA(24,32,62,255), dk=shadec(col,0.7f), chrome=RGBA(200,204,214,255);
  Sec body_lr[]={{-2.3f,0.86f,0.30f,0.72f},{-2.15f,0.98f,0.26f,0.88f},{-1.2f,1.0f,0.25f,0.95f},{0.6f,1.0f,0.25f,0.95f},{1.6f,0.98f,0.25f,0.88f},{2.1f,0.94f,0.26f,0.80f},{2.32f,0.86f,0.30f,0.66f}};
  Sec cab_lr[]={{-1.35f,0.86f,0.93f,0.95f},{-1.0f,0.80f,0.93f,1.42f},{0.15f,0.78f,0.93f,1.50f},{0.75f,0.80f,0.93f,1.30f},{1.15f,0.84f,0.93f,0.95f}};
  Sec body_sd[]={{-2.2f,0.80f,0.32f,0.85f},{-2.05f,0.90f,0.28f,0.98f},{-1.0f,0.92f,0.27f,1.02f},{0.9f,0.92f,0.27f,1.02f},{1.7f,0.90f,0.27f,0.95f},{2.1f,0.85f,0.28f,0.80f},{2.22f,0.78f,0.32f,0.70f}};
  Sec cab_sd[]={{-1.4f,0.82f,1.0f,1.02f},{-1.05f,0.76f,1.0f,1.58f},{0.35f,0.74f,1.0f,1.62f},{0.95f,0.78f,1.0f,1.4f},{1.25f,0.84f,1.0f,1.02f}};
  Sec body_pk[]={{-2.35f,0.92f,0.40f,1.0f},{-2.2f,1.0f,0.34f,1.1f},{0.2f,1.02f,0.34f,1.1f},{1.6f,1.0f,0.34f,1.0f},{2.2f,0.92f,0.36f,0.86f},{2.35f,0.86f,0.4f,0.74f}};
  Sec cab_pk[]={{0.1f,0.9f,1.1f,1.12f},{0.45f,0.82f,1.1f,1.85f},{1.2f,0.8f,1.1f,1.9f},{1.55f,0.86f,1.1f,1.5f},{1.8f,0.9f,1.1f,1.1f}};
  Sec body_suv[]={{-2.3f,0.88f,0.34f,0.95f},{-2.2f,0.96f,0.30f,1.08f},{-1.0f,0.98f,0.28f,1.12f},{1.0f,0.98f,0.28f,1.12f},{1.8f,0.96f,0.28f,1.08f},{2.2f,0.90f,0.32f,0.98f},{2.32f,0.84f,0.38f,0.88f}};
  Sec cab_suv[]={{-2.15f,0.90f,1.08f,1.10f},{-2.0f,0.86f,1.08f,1.82f},{0.5f,0.86f,1.12f,1.86f},{1.1f,0.86f,1.12f,1.62f},{1.5f,0.90f,1.12f,1.14f}};
  Sec body_hb[]={{-2.3f,0.80f,0.32f,0.82f},{-2.2f,0.90f,0.28f,0.94f},{-1.0f,0.92f,0.27f,0.98f},{1.0f,0.92f,0.27f,0.98f},{1.8f,0.90f,0.27f,0.92f},{2.2f,0.84f,0.30f,0.84f},{2.3f,0.78f,0.34f,0.78f}};
  Sec cab_hb[]={{-2.25f,0.80f,0.94f,0.96f},{-2.1f,0.80f,0.94f,1.52f},{0.2f,0.80f,0.98f,1.58f},{0.95f,0.82f,0.98f,1.40f},{1.35f,0.86f,0.98f,1.00f}};
  Sec body_van[]={{-2.3f,0.90f,0.34f,1.0f},{-2.2f,0.98f,0.30f,1.1f},{-1.0f,1.0f,0.28f,1.14f},{1.2f,1.0f,0.28f,1.1f},{2.0f,0.96f,0.30f,0.98f},{2.3f,0.88f,0.36f,0.88f}};
  Sec cab_van[]={{-2.2f,0.92f,1.1f,1.14f},{-2.1f,0.90f,1.1f,1.96f},{0.8f,0.90f,1.12f,1.98f},{1.5f,0.92f,1.02f,1.5f},{1.95f,0.94f,0.98f,1.02f}};
  Sec cab_wg[]={{-2.15f,0.84f,0.94f,0.98f},{-2.0f,0.82f,0.94f,1.5f},{0.4f,0.82f,0.98f,1.56f},{1.0f,0.84f,0.98f,1.38f},{1.4f,0.88f,0.98f,1.0f}};
  Mesh*B=&c->body; float wz=1.45f,wr=0.42f,wx=0.98f; float zsc=1.0f; int style=kind>=CKS_SUV;
  if(kind==CK_LOWRIDER){ m_loft(B,body_lr,7,0,col,glass,col,0.5f); m_loft(B,cab_lr,5,1,col,glass,shadec(col,0.8f),0.9f); c->len=4.6f; }
  else if(kind==CK_PICKUP){ m_loft(B,body_pk,6,0,col,glass,col,0.4f); m_loft(B,cab_pk,5,1,col,glass,col,0.7f); wz=1.55f;wr=0.5f; c->len=4.7f;
    m_box(B,v3(0,1.1f,-1.35f),v3(1.9f,0.05f,1.8f),RGBA(60,60,64,255)); /* bed floor */ m_box(B,v3(-0.95f,1.1f,-1.35f),v3(0.06f,0.4f,1.8f),dk); m_box(B,v3(0.95f,1.1f,-1.35f),v3(0.06f,0.4f,1.8f),dk); m_box(B,v3(0,1.1f,-2.3f),v3(1.9f,0.4f,0.06f),dk); }
  else if(kind==CKS_SUV){ m_loft(B,body_suv,7,0,col,glass,col,0.5f); m_loft(B,cab_suv,5,1,col,glass,col,0.8f); wr=0.47f; c->len=4.7f; }
  else if(kind==CKS_HATCH){ m_loft(B,body_hb,7,0,col,glass,col,0.45f); m_loft(B,cab_hb,5,1,col,glass,col,0.8f); zsc=0.88f; c->len=4.0f; }
  else if(kind==CKS_WAGON){ m_loft(B,body_sd,7,0,col,glass,col,0.45f); m_loft(B,cab_wg,5,1,col,glass,col,0.8f); zsc=1.02f; c->len=4.6f; }
  else if(kind==CKS_VAN){ m_loft(B,body_van,6,0,col,glass,col,0.45f); m_loft(B,cab_van,5,1,col,glass,col,0.7f); wr=0.45f; zsc=1.06f; c->len=4.9f; }
  else { m_loft(B,body_sd,7,0,col,glass,col,0.45f); m_loft(B,cab_sd,5,1,col,glass,kind==CK_POLICE?RGBA(240,240,244,255):shadec(col,0.85f),0.8f); c->len=4.5f; }
  { uint32_t bc=(kind==CK_LOWRIDER)?chrome:shadec(col,0.85f); m_box(B,v3(0,0.28f,-2.36f),v3(1.9f,0.15f,0.12f),bc); m_box(B,v3(0,0.28f,2.30f),v3(1.8f,0.15f,0.12f),bc); m_box(B,v3(0,0.17f,2.32f),v3(1.7f,0.05f,0.1f),RGBA(28,28,32,255)); m_box(B,v3(0,0.17f,-2.38f),v3(1.8f,0.05f,0.1f),RGBA(28,28,32,255)); }
  m_box(B,v3(0,0.45f,-2.34f),v3(0.5f,0.2f,0.03f),RGBA(235,235,225,255));
  for(int s=-1;s<=1;s+=2){ m_box(B,v3(s*0.68f,0.6f,-2.30f),v3(0.5f,0.17f,0.06f),RGBA(255,50,56,255)); 
    m_box(B,v3(s*0.6f,0.6f,2.30f),v3(0.34f,0.2f,0.05f),RGBA(255,246,200,255)); m_box(B,v3(s*0.35f,0.17f,-2.38f),v3(0.12f,0.12f,0.2f),RGBA(90,90,100,255)); }
  if(kind==CK_POLICE){ m_box(B,v3(0,1.62f,0),v3(1.4f,0.1f,0.4f),RGBA(30,30,36,255)); m_box(B,v3(-0.4f,1.7f,0),v3(0.6f,0.1f,0.34f),RGBA(255,40,40,255)); m_box(B,v3(0.4f,1.7f,0),v3(0.6f,0.1f,0.34f),RGBA(60,110,255,255));
    m_box(B,v3(-0.99f,0.5f,0.2f),v3(0.04f,0.45f,1.3f),RGBA(240,240,244,255)); m_box(B,v3(0.99f,0.5f,0.2f),v3(0.04f,0.45f,1.3f),RGBA(240,240,244,255)); }
  /* grille, mirrors, door seams, headlight rims */
  m_box(B,v3(0,0.5f,2.31f),v3(0.9f,0.22f,0.04f),RGBA(30,30,34,255)); for(int k=-3;k<=3;k++) m_box(B,v3(k*0.12f,0.5f,2.335f),v3(0.03f,0.2f,0.02f),chrome);
  for(int sx=-1;sx<=1;sx+=2){ m_box(B,v3(sx*0.98f,1.12f,0.75f),v3(0.14f,0.1f,0.16f),dk); m_box(B,v3(sx*1.005f,0.5f,0.1f),v3(0.01f,0.5f,0.02f),RGBA(10,10,14,255)); m_box(B,v3(sx*1.005f,0.5f,-0.9f),v3(0.01f,0.5f,0.02f),RGBA(10,10,14,255)); m_box(B,v3(sx*1.005f,0.76f,-0.4f),v3(0.01f,0.04f,0.22f),chrome); m_box(B,v3(sx*0.6f,0.6f,2.335f),v3(0.4f,0.24f,0.01f),RGBA(60,60,64,255)); }
  if(kind==CK_LOWRIDER){ m_box(B,v3(0,0.62f,-2.34f),v3(1.9f,0.04f,0.02f),chrome); }
  /* Mid-2000s street-car detailing: door handles, side mouldings, mirror housings,
     window pillars and rocker trim. Kept as simple PSP-friendly geometry. */
  for(int sx=-1;sx<=1;sx+=2){
    /* front/rear door gaps and handles */
    m_box(B,v3(sx*1.012f,0.78f,-0.43f),v3(0.018f,0.018f,0.22f),chrome);
    m_box(B,v3(sx*1.012f,0.78f,0.88f),v3(0.018f,0.018f,0.18f),chrome);
    /* continuous lower body moulding catches light along the sill */
    m_box(B,v3(sx*1.006f,0.39f,-0.12f),v3(0.025f,0.055f,1.72f),dk);
    m_box(B,v3(sx*1.02f,0.405f,-0.12f),v3(0.012f,0.012f,1.62f),trim?trim:chrome);
    /* mirror stem and housing */
    m_tube(B,v3(sx*0.94f,1.10f,0.98f),v3(sx*1.10f,1.17f,1.02f),0.035f,0.035f,dk,6,1);
    m_box(B,v3(sx*1.12f,1.18f,1.03f),v3(0.12f,0.09f,0.19f),dk);
    m_box(B,v3(sx*1.185f,1.19f,1.03f),v3(0.012f,0.045f,0.13f),chrome);
    /* window beltline and B-pillar definition */
    m_box(B,v3(sx*0.94f,0.99f,-0.18f),v3(0.025f,0.025f,1.82f),chrome);
    m_box(B,v3(sx*0.82f,1.28f,-0.40f),v3(0.025f,0.36f,0.055f),dk);
  }
  /* front/rear plate recesses and lamp separation */
  m_box(B,v3(0,0.47f,-2.425f),v3(0.52f,0.12f,0.018f),RGBA(32,34,38,255));
  m_box(B,v3(0,0.47f,-2.438f),v3(0.40f,0.075f,0.012f),RGBA(210,214,205,255));
  m_box(B,v3(0,0.47f,2.405f),v3(0.48f,0.12f,0.018f),RGBA(32,34,38,255));

  /* Hood character lines, recessed front corner lamps and low-profile
   * windshield wipers add readable close-range detail without new textures.
   * Their placement follows the existing sloped bonnet and cab geometry. */
  for(int sx=-1;sx<=1;sx+=2){
    m_tube(B,v3(sx*0.58f,0.875f,1.55f),v3(sx*0.58f,0.785f,2.13f),0.018f,0.012f,dk,5,1.0f);
    m_box(B,v3(sx*0.72f,0.49f,2.355f),v3(0.22f,0.10f,0.025f),RGBA(236,224,184,255));
    m_box(B,v3(sx*0.72f,0.49f,2.372f),v3(0.12f,0.045f,0.012f),RGBA(248,246,220,255));
  }
  for(int sx=-1;sx<=1;sx+=2){
    m_tube(B,v3(sx*0.10f,1.255f,1.105f),v3(sx*0.56f,1.255f,1.105f),0.018f,0.012f,RGBA(24,28,34,255),5,1.0f);
    m_tube(B,v3(sx*0.10f,1.265f,1.095f),v3(sx*0.10f,1.285f,1.12f),0.014f,0.014f,chrome,5,1.0f);
  }
  /* trim stripe */
  if(trim){ m_box(B,v3(0,0.97f,1.0f),v3(0.5f,0.02f,1.0f),trim); }
  if(zsc!=1.0f){ for(int i=0;i<B->n;i++) B->p[i].z*=zsc; wz*=zsc; }
  c->wheel_x=wx; c->wheel_zf=wz; c->wheel_zr=-wz; c->wheel_r=wr; c->wid=2.0f;
  Mesh*W=&c->wheel; /* wheel axis along x, centred at origin */
  m_tube(W,v3(-0.15f,0,0),v3(0.15f,0,0),wr,wr,RGBA(18,18,22,255),14,1); m_tube(W,v3(0.13f,0,0),v3(0.17f,0,0),wr*0.7f,wr*0.7f,RGBA(214,216,224,255),14,1); m_tube(W,v3(0.16f,0,0),v3(0.19f,0,0),wr*0.25f,wr*0.25f,RGBA(255,255,255,255),8,1);
  m_tube(W,v3(-0.17f,0,0),v3(-0.13f,0,0),wr*0.7f,wr*0.7f,RGBA(214,216,224,255),14,1); /* spokes */ for(int k=0;k<5 && mdl_detail>1;k++){ float a=k*6.2831853f/5; m_box(W,v3(0.175f,sinf(a)*wr*0.35f-0.01f,cosf(a)*wr*0.35f),v3(0.01f,0.02f,wr*0.5f),RGBA(120,124,134,255)); m_blob(W,v3(0.185f,sinf(a)*wr*0.23f,cosf(a)*wr*0.23f),v3(0.018f,0.025f,0.025f),RGBA(205,208,214,255),4,6); }
  /* Wheel-arch lips follow the tyre radius instead of leaving a hard,
   * rectangular body edge above each wheel. A thin dark inner return reads
   * as the shadowed wheel well; the outer lip catches a restrained highlight. */
  for(int sx=-1;sx<=1;sx+=2) for(int wi=0;wi<2;wi++){
    float wz0=wi? -wz:wz;
    int arc=mdl_detail==2?12:6;
    for(int k=0;k<arc && mdl_detail>0;k++){
      float a0=3.14159265f*k/arc, a1=3.14159265f*(k+1)/arc;
      V3 p0=v3(sx*1.005f,wr+0.015f+sinf(a0)*0.445f,wz0+cosf(a0)*0.445f);
      V3 p1=v3(sx*1.005f,wr+0.015f+sinf(a1)*0.445f,wz0+cosf(a1)*0.445f);
      m_tube(B,p0,p1,0.035f,0.035f,dk,6,1.0f);
      V3 q0=v3(sx*1.012f,p0.y+0.025f,p0.z),q1=v3(sx*1.012f,p1.y+0.025f,p1.z);
      if(mdl_detail==2) m_tube(B,q0,q1,0.012f,0.012f,chrome,5,1.0f);
    }
  }
}
void draw_car(const CarModel*c,V3 pos,float yaw,float roll,float pitch,float spin,float steer,float amb,int lights,float glow){
  float T[16],R[16],Rr[16],Rp[16],M0[16],M[16]; mat_trans(T,pos.x,pos.y,pos.z); mat_roty(R,yaw); mat_rotz(Rr,roll); mat_rotx(Rp,pitch);
  mat_mul(M0,T,R); mat_mul(M0,M0,Rp); mat_mul(M0,M0,Rr);
  mesh_draw(&c->body,M0,amb,1,1,1);
  for(int i=0;i<4;i++){ int front=i<2, right=i&1; float W1[16],S[16],Sp[16],A[16],B[16],Fl[16]; V3 p=v3(right?c->wheel_x-0.12f:-(c->wheel_x-0.12f),c->wheel_r,front?c->wheel_zf:c->wheel_zr);
    mat_trans(W1,p.x,p.y,p.z); mat_roty(S,front?steer:0); mat_rotx(Sp,spin); mat_mul(A,W1,S); mat_mul(B,A,Sp);
    if(!right){ mat_roty(Fl,3.14159265f); mat_mul(B,A,Fl); mat_mul(B,B,Sp); }
    mat_mul(M,M0,B); mesh_draw(&c->wheel,M,amb,1,1,1); } }

void mesh_trim(Mesh*m){ if(!m->p||m->cap<=m->n||m->n<=0) return; int n=m->n; V3*p=realloc(m->p,n*sizeof(V3)); if(p) m->p=p; int8_t*q=realloc(m->nm,n*4); if(q) m->nm=q; uint32_t*c=realloc(m->c,n*sizeof(uint32_t)); if(c) m->c=c; m->cap=n; }
