#include "gait_data.h"
#include <string.h>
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
void mesh_free(Mesh*m){ free(m->p);free(m->nm);free(m->c);free(m->uv);memset(m,0,sizeof*m); }
static void pv(Mesh*m,V3 p,V3 n,uint32_t c,float sp){ if(!m->p||m->n>=m->cap) return; m->p[m->n]=p;{ int8_t*q=&m->nm[m->n*4]; q[0]=(int8_t)lrintf(n.x*127); q[1]=(int8_t)lrintf(n.y*127); q[2]=(int8_t)lrintf(n.z*127); q[3]=sp<0?-1:(int8_t)lrintf(fminf(sp,1.0f)*120); } m->c[m->n]=c;m->n++; }
static void tri(Mesh*m,V3 a,V3 na,V3 b,V3 nb,V3 c,V3 nc,uint32_t col,float sp){ if(!need(m,3)) return; pv(m,a,na,col,sp);pv(m,b,nb,col,sp);pv(m,c,nc,col,sp); }
void m_quad(Mesh*m,V3 a,V3 b,V3 c,V3 d,uint32_t col,float sp){ V3 n=v3norm(v3cross(v3sub(b,a),v3sub(c,a))); tri(m,a,n,b,n,c,n,col,sp); tri(m,a,n,c,n,d,n,col,sp); }
static void quad_n(Mesh*m,V3 a,V3 b,V3 c,V3 d,V3 na,V3 nb,V3 nc,V3 nd,uint32_t col,float sp){ tri(m,a,na,b,nb,c,nc,col,sp); tri(m,a,na,c,nc,d,nd,col,sp); }
void m_box(Mesh*m,V3 c,V3 s,uint32_t col){ /* centred x/z, base at c.y */
  if(mdl_detail==0){ float ar=fmaxf(s.x*s.y,fmaxf(s.y*s.z,s.x*s.z)); if(ar<0.06f) return; }
  if((mdl_detail==1||mdl_detail==3) && ((s.x<0.025f && s.y<0.05f) || (s.y<0.025f && s.z<0.025f))) return;
  float x=s.x/2,z=s.z/2,h=s.y; V3 P[8]={v3(c.x-x,c.y,c.z-z),v3(c.x+x,c.y,c.z-z),v3(c.x+x,c.y,c.z+z),v3(c.x-x,c.y,c.z+z),v3(c.x-x,c.y+h,c.z-z),v3(c.x+x,c.y+h,c.z-z),v3(c.x+x,c.y+h,c.z+z),v3(c.x-x,c.y+h,c.z+z)};
  m_quad(m,P[3],P[2],P[6],P[7],col,0); m_quad(m,P[1],P[0],P[4],P[5],col,0); m_quad(m,P[0],P[3],P[7],P[4],col,0); m_quad(m,P[2],P[1],P[5],P[6],col,0); m_quad(m,P[4],P[7],P[6],P[5],col,0); m_quad(m,P[0],P[1],P[2],P[3],col,0); }
int mdl_round;
void m_tube(Mesh*m,V3 p0,V3 p1,float r0,float r1,uint32_t col,int n,float sq){
  int caps=1; if(mdl_detail==1){ if(n>6)n=6; if(r0<0.05f){ n=3; caps=0; } } else if(mdl_detail==3){ if(n>NPC_SIDES)n=NPC_SIDES; if(r0<0.045f){ n=4; caps=0; } } else if(mdl_detail==0){ if(n>5)n=5; caps=0; }
  if(mdl_round){ n=mdl_round>1?(mdl_detail==0?10:14):(mdl_detail==0?6:9); caps=1; }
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
static int skin_tex=-1;
void mesh_draw(const Mesh*m,const float*M,float amb,float tr,float tg,float tb){
  if(!m->n) return; Vtx*v=gfx_alloc(m->n); if(!v) return; gfx_model(M); gfx_tex(m->uv?(m->tex?m->tex-1:skin_tex):-1);
  /* dot(M*n,SUN) == dot(n,transpose(M)*SUN) */
  V3 ls=v3(M[0]*SUN.x+M[1]*SUN.y+M[2]*SUN.z, M[4]*SUN.x+M[5]*SUN.y+M[6]*SUN.z, M[8]*SUN.x+M[9]*SUN.y+M[10]*SUN.z);
  /* Thousands of vertices are lit here every frame, so the work is done in whole numbers: the light on each
     one is looked up from a small table of 33 brightness steps (scaled by 256). */
  int lx=(int)(ls.x*256.0f),ly=(int)(ls.y*256.0f),lz=(int)(ls.z*256.0f);   /* dot with the int8 normal is then lambert*127*256 */
  int fr[33],fg[33],fb[33],glint[33];
  for(int s=0;s<33;s++){ float lam=s/32.0f,k=(amb+0.8f*lam)*256.0f; fr[s]=(int)(k*tr); fg[s]=(int)(k*tg); fb[s]=(int)(k*tb); glint[s]=(int)(lam*lam*lam*lam*255.0f/120.0f*256.0f); }
  const int8_t*q=m->nm; const V3*p=m->p; const uint32_t*col=m->c;
  if(m->uv){ for(int i=0;i<m->n;i++,q+=4){ int s=(q[0]*lx+q[1]*ly+q[2]*lz)>>10; s=s<0?0:s>32?32:s; int r=(255*fr[s])>>8,g=(255*fg[s])>>8,b=(255*fb[s])>>8;
      v[i].u=m->uv[i*2]; v[i].v=m->uv[i*2+1]; v[i].col=RGBA(r>255?255:r,g>255?255:g,b>255?255:b,255); v[i].x=p[i].x; v[i].y=p[i].y; v[i].z=p[i].z; } }
  else for(int i=0;i<m->n;i++,q+=4){ uint32_t c=col[i]; int r=c&255,g=(c>>8)&255,b=(c>>16)&255,sp=q[3];
      if(sp>=0){ int s=(q[0]*lx+q[1]*ly+q[2]*lz)>>10; s=s<0?0:s>32?32:s; r=(r*fr[s])>>8; g=(g*fg[s])>>8; b=(b*fb[s])>>8;
        if(sp>0){ int add=(sp*glint[s])>>8; r+=add; g+=add; b+=add; }
        if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; }   /* a negative gloss means the part lights itself */
      v[i].u=v[i].v=0; v[i].col=RGBA(r,g,b,255); v[i].x=p[i].x; v[i].y=p[i].y; v[i].z=p[i].z; }
  gfx_tris(v,m->n); if(m->uv) gfx_tex(-1); }
/* ---------------- humanoid (feet at y=0, faces +z) ---------------- */
/* Lofted body parts: a stack of cross-section rings skinned into one smooth surface.
   y = height, x/z = ring centre, rx = half width, f/b = depth to the front/back, c = colour of the band above this ring. */
typedef struct { float y,x,z,rx,f,b; uint32_t c; } Ring;
#define KNEE_Y (-0.41f)
#define ELBOW_Y (-0.285f)
/* move every triangle at or below a joint into its own mesh so it can bend */
static void mesh_split(Mesh*src,Mesh*low,float y){ int keep=0; for(int i=0;i+2<src->n;i+=3){ int under=src->p[i].y<=y+0.002f&&src->p[i+1].y<=y+0.002f&&src->p[i+2].y<=y+0.002f;
    if(under){ if(!need(low,3)) under=0; else for(int k=0;k<3;k++){ int j=low->n++; low->p[j]=src->p[i+k]; low->c[j]=src->c[i+k]; memcpy(&low->nm[j*4],&src->nm[(i+k)*4],4); } }
    if(!under){ for(int k=0;k<3;k++){ int j=keep++; if(j!=i+k){ src->p[j]=src->p[i+k]; src->c[j]=src->c[i+k]; memcpy(&src->nm[j*4],&src->nm[(i+k)*4],4); } } } }
  src->n=keep; }
static void m_body(Mesh*m,const Ring*in,int nin,int sides){
  Ring r[16]; int n=0;
  for(int i=0;i<nin&&n<16;i++){ if(mdl_detail==0 && i!=0 && i!=nin-1 && (i&1) && in[i].c==in[i-1].c && fabsf(in[i].y-KNEE_Y)>0.001f && fabsf(in[i].y-ELBOW_Y)>0.001f) continue; r[n++]=in[i]; }
  if(mdl_detail==0){ if(sides>5) sides=5; } else if(mdl_detail!=2){ if(sides>NPC_SIDES+2) sides=NPC_SIDES+2; }
  V3 P[16][16],N[16][16];
  for(int i=0;i<n;i++)for(int k=0;k<sides;k++){ float a=6.2831853f*(k+0.5f)/sides,c=cosf(a),sn=sinf(a);
      float cx=(c<0?-1:1)*powf(fabsf(c),0.85f), cz=(sn<0?-1:1)*powf(fabsf(sn),0.85f);
      P[i][k]=v3(r[i].x+cx*r[i].rx, r[i].y, r[i].z+cz*(sn>0?r[i].f:r[i].b)); }
  for(int i=0;i<n;i++)for(int k=0;k<sides;k++){ V3 du=v3sub(P[i][(k+1)%sides],P[i][(k+sides-1)%sides]), dv=v3sub(P[i<n-1?i+1:i][k],P[i>0?i-1:i][k]);
      V3 nn=v3norm(v3cross(dv,du)); V3 out=v3sub(P[i][k],v3(r[i].x,r[i].y,r[i].z)); if(v3dot(nn,out)<0) nn=v3mul(nn,-1); N[i][k]=nn; }
  for(int i=0;i<n-1;i++)for(int k=0;k<sides;k++){ int j=(k+1)%sides; V3 A=P[i][k],B=P[i][j],C=P[i+1][j],D=P[i+1][k],na=N[i][k],nb=N[i][j],nc=N[i+1][j],nd=N[i+1][k];
      V3 g=v3cross(v3sub(C,A),v3sub(D,B)); if(v3dot(g,v3add(na,nc))<0){ V3 t=A;A=B;B=t; t=D;D=C;C=t; t=na;na=nb;nb=t; t=nd;nd=nc;nc=t; }
      quad_n(m,A,B,C,D,na,nb,nc,nd,r[i].c,0.06f); }
  for(int e=0;e<2;e++){ int i=e?n-1:0; V3 o=v3(r[i].x,r[i].y,r[i].z+(r[i].f-r[i].b)*0.5f),up=v3(0,e?1:-1,0); uint32_t col=e?r[n-2].c:r[0].c;
    for(int k=0;k<sides;k++){ V3 A=P[i][k],B=P[i][(k+1)%sides]; if(v3dot(v3cross(v3sub(A,o),v3sub(B,o)),up)<0){ V3 t=A;A=B;B=t; } tri(m,o,up,A,up,B,up,col,0); } } }
#define BODY(m,arr,sides) m_body(m,arr,(int)(sizeof(arr)/sizeof((arr)[0])),sides)
static void flat_tri(Mesh*m,V3 a,V3 b,V3 c,V3 out,uint32_t col){ V3 n=v3norm(v3cross(v3sub(b,a),v3sub(c,a))); if(v3dot(n,out)<0){ V3 t=b;b=c;c=t; n=v3mul(n,-1); } tri(m,a,n,b,n,c,n,col,0); }

static void face_q(Mesh*m,float x,float y,float z,float w,float h,uint32_t col){ if(!mdl_detail) return; V3 a=v3(x-w/2,y-h/2,z),b=v3(x+w/2,y-h/2,z),c=v3(x+w/2,y+h/2,z),d=v3(x-w/2,y+h/2,z); flat_tri(m,a,b,c,v3(0,0,1),col); flat_tri(m,a,c,d,v3(0,0,1),col); }
void build_human(Humanoid*h,uint32_t jacket,uint32_t jd,uint32_t pants,uint32_t skin,uint32_t hair,uint32_t cap,int bony){
  memset(h,0,sizeof*h);
  uint32_t shoe=hum_shoe?hum_shoe:RGBA(238,238,240,255), sole=RGBA(40,40,46,255), belt=RGBA(30,28,30,255);
  int fem=!bony&&(hum_style&(HS_LONG_HAIR|HS_FEM)), shorts=hum_style&HS_SHORTS, slv=hum_style&HS_SHORT_SLEEVES;
  float wst=fem?0.88f:1.0f, hip=fem?1.07f:1.0f, shl=fem?0.88f:1.0f;
  int ls=mdl_detail==2?12:8;
  for(int s=0;s<2;s++){ float sg=s?1.0f:-1.0f, x=sg*0.088f*hip; Mesh*L=&h->part[s?BONY_LEG_R:BONY_LEG_L]; /* coords relative to hip */
    uint32_t lo=shorts?skin:pants, sock=shorts?RGBA(232,232,236,255):pants, up=pants;
    Ring leg[]={ {-0.865f,x*1.16f,0,0.050f,0.052f,0.052f,sock}, {-0.79f,x*1.16f,0,0.048f,0.050f,0.054f,lo}, {-0.67f,x*1.14f,-0.008f,0.066f,0.056f,0.080f,lo},
      {-0.56f,x*1.12f,-0.006f,0.062f,0.058f,0.070f,lo}, {-0.465f,x*1.10f,0.004f,0.052f,0.060f,0.048f,lo}, {-0.41f,x*1.09f,0.004f,0.056f,0.062f,0.052f,up},
      {-0.29f,x*1.06f,0,0.070f,0.072f,0.068f,up}, {-0.15f,x*1.02f,0,0.083f,0.082f,0.086f,up}, {-0.04f,x,-0.006f,0.088f*hip,0.086f,0.098f*hip,up}, {0.03f,x*0.8f,-0.006f,0.062f,0.066f,0.078f,up} };
    BODY(L,leg,ls);
    Ring ft[]={ {-0.920f,x*1.17f,0.015f,0.062f,0.150f,0.068f,sole}, {-0.897f,x*1.17f,0.015f,0.064f,0.152f,0.070f,shoe}, {-0.868f,x*1.16f,0.012f,0.058f,0.120f,0.064f,shoe}, {-0.835f,x*1.16f,0,0.050f,0.062f,0.055f,shoe} };
    BODY(L,ft,ls); }
  Mesh*T=&h->part[BONY_TORSO]; /* pivot at hip */
  { Ring t[]={ {-0.085f,0,-0.004f,0.085f,0.070f,0.075f,pants}, {-0.035f,0,-0.006f,0.162f*hip,0.100f,0.122f*hip,pants}, {0.035f,0,-0.004f,0.166f*hip,0.102f,0.118f*hip,belt},
      {0.075f,0,0,0.152f*wst,0.100f*wst,0.100f*wst,jacket}, {0.17f,0,0,0.143f*wst,0.096f*wst,0.092f*wst,jacket}, {0.29f,0,0,0.160f*wst,0.108f,0.100f,jacket},
      {0.40f,0,0,0.186f*shl,fem?0.150f:0.130f,0.112f,jacket}, {0.485f,0,0,0.206f*shl,0.122f,0.116f,jacket}, {0.555f,0,-0.004f,0.224f*shl,0.098f,0.108f,jacket},
      {0.60f,0,-0.008f,0.190f*shl,0.078f,0.096f,jacket}, {0.638f,0,-0.008f,0.080f,0.052f,0.060f,shadec(jacket,0.8f)}, {0.668f,0,-0.004f,0.054f,0.050f,0.055f,shadec(jacket,0.8f)} };
    BODY(T,t,mdl_detail==2?14:12); }
  { Ring nk[]={ {0.645f,0,-0.004f,0.052f,0.052f,0.052f,shadec(skin,0.86f)}, {0.70f,0,0,0.047f,0.048f,0.050f,shadec(skin,0.86f)}, {0.755f,0,0,0.048f,0.048f,0.052f,skin} }; BODY(T,nk,ls); }
  { float w=fem?0.93f:1.0f;
    Ring hd[]={ {0.702f,0,0.040f,0.026f*w,0.042f,0.028f,skin}, {0.722f,0,0.018f,0.052f*w,0.078f,0.052f,skin}, {0.746f,0,0.010f,0.071f*w,0.092f,0.074f,skin}, {0.776f,0,0.008f,0.082f*w,0.096f,0.092f,skin},
      {0.812f,0,0.008f,0.088f*w,0.097f,0.104f,skin}, {0.848f,0,0.006f,0.090f*w,0.098f,0.108f,skin}, {0.884f,0,0.004f,0.084f*w,0.092f,0.100f,skin}, {0.914f,0,0,0.064f,0.070f,0.080f,skin}, {0.932f,0,0,0.028f,0.032f,0.038f,skin} };
    BODY(T,hd,mdl_detail==2?14:12); }
  for(int s=-1;s<=1;s+=2){ Ring ear[]={ {0.772f,s*0.086f,-0.004f,0.008f,0.012f,0.012f,shadec(skin,0.88f)}, {0.795f,s*0.093f,-0.008f,0.011f,0.018f,0.018f,shadec(skin,0.88f)}, {0.828f,s*0.090f,-0.008f,0.008f,0.014f,0.014f,shadec(skin,0.88f)} }; if(mdl_detail) BODY(T,ear,6); }
  /* face */
  for(int s=-1;s<=1;s+=2){ face_q(T,s*0.035f,0.801f,0.1045f,0.030f,0.015f,RGBA(232,228,224,255)); face_q(T,s*0.034f,0.801f,0.1062f,0.014f,0.015f,RGBA(40,26,18,255)); face_q(T,s*0.037f,0.824f,0.1045f,0.044f,0.010f,shadec(hair,0.8f)); }
  if(mdl_detail){ V3 br=v3(0,0.808f,0.104f),tip=v3(0,0.774f,0.123f),l=v3(-0.020f,0.764f,0.102f),r=v3(0.020f,0.764f,0.102f);
    flat_tri(T,br,tip,l,v3(-1,0,0.6f),shadec(skin,0.93f)); flat_tri(T,br,r,tip,v3(1,0,0.6f),shadec(skin,1.04f)); flat_tri(T,tip,r,l,v3(0,-1,0.3f),shadec(skin,0.7f)); }
  face_q(T,0,0.744f,0.1055f,0.046f,0.011f,shadec(skin,0.6f));
  /* hair follows the skull; the front stays inside the head so the forehead shows */
  if(!(hum_style&HS_BALD)){ Ring hr[]={ {0.768f,0,-0.012f,0.060f,0.010f,0.095f,hair}, {0.808f,0,-0.010f,0.096f,0.040f,0.108f,hair}, {0.852f,0,-0.004f,0.101f,0.094f,0.112f,hair}, {0.884f,0,0.002f,0.096f,0.100f,0.108f,hair}, {0.918f,0,0,0.076f,0.084f,0.094f,hair}, {0.948f,0,-0.004f,0.038f,0.046f,0.054f,hair} }; BODY(T,hr,mdl_detail==2?14:12); }
  if(fem&&(hum_style&HS_LONG_HAIR)){ Ring lh[]={ {0.56f,0,-0.095f,0.085f,0.022f,0.030f,hair}, {0.66f,0,-0.082f,0.108f,0.036f,0.046f,hair}, {0.76f,0,-0.062f,0.110f,0.050f,0.062f,hair}, {0.86f,0,-0.040f,0.098f,0.050f,0.072f,hair} }; BODY(T,lh,ls); }
  if(hum_style&HS_HOODIE){ Ring hood[]={ {0.50f,0,-0.108f,0.070f,0.020f,0.026f,jd}, {0.58f,0,-0.115f,0.118f,0.040f,0.046f,jacket}, {0.66f,0,-0.085f,0.108f,0.040f,0.048f,jacket}, {0.70f,0,-0.060f,0.070f,0.020f,0.030f,jacket} }; BODY(T,hood,ls);
    m_box(T,v3(0,0.14f,0.099f*wst),v3(0.19f,0.085f,0.016f),jd); }
  m_box(T,v3(0,0.040f,0.104f*hip),v3(0.044f,0.040f,0.012f),RGBA(206,176,84,255));
  if(hum_style&HS_TIE){ uint32_t wh=RGBA(236,236,240,255), tc=RGBA(120,20,26,255);
    flat_tri(T,v3(-0.055f,0.625f,0.082f),v3(0.055f,0.625f,0.082f),v3(0,0.45f,0.140f),v3(0,0,1),wh);
    V3 a=v3(-0.012f,0.60f,0.098f),b=v3(0.012f,0.60f,0.098f),c=v3(0.024f,0.40f,fem?0.158f:0.138f),d=v3(-0.024f,0.40f,fem?0.158f:0.138f),e=v3(0,0.22f,0.112f);
    flat_tri(T,a,b,c,v3(0,0,1),tc); flat_tri(T,a,c,d,v3(0,0,1),tc); flat_tri(T,d,c,e,v3(0,0,1),tc); }
  if(!bony&&(hum_style&HS_GLASSES)){ uint32_t gl=RGBA(16,16,20,255); for(int s=-1;s<=1;s+=2){ m_box(T,v3(s*0.038f,0.789f,0.111f),v3(0.050f,0.030f,0.010f),gl); m_box(T,v3(s*0.078f,0.806f,0.060f),v3(0.030f,0.009f,0.100f),gl); } m_box(T,v3(0,0.806f,0.113f),v3(0.030f,0.009f,0.008f),gl); }
  if(!bony&&(hum_style&HS_HAT)){ uint32_t rim=shadec(hum_acc,0.75f); Ring hat[]={ {0.848f,0,0.002f,0.106f,0.112f,0.118f,rim}, {0.874f,0,0.002f,0.105f,0.111f,0.117f,hum_acc}, {0.920f,0,0,0.088f,0.094f,0.104f,hum_acc}, {0.962f,0,-0.004f,0.040f,0.046f,0.052f,hum_acc} }; BODY(T,hat,12); }
  if(bony){ uint32_t red=RGBA(200,40,44,255); Ring hat[]={ {0.850f,0,0.002f,0.107f,0.113f,0.119f,red}, {0.880f,0,0.002f,0.106f,0.112f,0.118f,cap}, {0.925f,0,0,0.092f,0.098f,0.108f,cap}, {0.962f,0,-0.004f,0.048f,0.054f,0.060f,cap} }; BODY(T,hat,14);
    m_box(T,v3(0,0.862f,0.145f),v3(0.150f,0.016f,0.085f),cap); }
  if(bony||(hum_style&HS_PACK)){ uint32_t pc=bony?RGBA(44,66,156,255):hum_acc, st=shadec(pc,0.65f);
    Ring pk[]={ {0.17f,0,-0.150f,0.105f,0.050f,0.040f,pc}, {0.24f,0,-0.165f,0.135f,0.075f,0.070f,pc}, {0.42f,0,-0.175f,0.138f,0.070f,0.072f,pc}, {0.52f,0,-0.165f,0.112f,0.060f,0.056f,pc}, {0.56f,0,-0.150f,0.060f,0.030f,0.030f,pc} }; BODY(T,pk,ls);
    for(int s=-1;s<=1;s+=2){ m_tube(T,v3(s*0.105f,0.33f,0.118f),v3(s*0.120f,0.52f,0.118f),0.016f,0.016f,st,5,1); m_tube(T,v3(s*0.120f,0.52f,0.118f),v3(s*0.120f,0.625f,0.01f),0.016f,0.016f,st,5,1); m_tube(T,v3(s*0.120f,0.625f,0.01f),v3(s*0.105f,0.50f,-0.14f),0.016f,0.016f,st,5,1); }
    if(bony) m_box(T,v3(0,0.42f,-0.252f),v3(0.12f,0.07f,0.014f),RGBA(245,215,60,255)); }
  for(int s=0;s<2;s++){ float sg=s?1.0f:-1.0f; Mesh*A=&h->part[s?BONY_ARM_R:BONY_ARM_L]; /* pivot at shoulder */
    uint32_t lo=slv?skin:jacket, cuff=slv?skin:jd, hem=slv?shadec(jacket,0.8f):jacket; float th=fem?0.86f:1.0f;
    Ring ar[]={ {-0.545f,sg*0.050f,0.012f,0.028f*th,0.030f*th,0.030f*th,cuff}, {-0.50f,sg*0.048f,0.010f,0.032f*th,0.033f*th,0.033f*th,lo}, {-0.38f,sg*0.042f,0.004f,0.046f*th,0.046f*th,0.046f*th,lo},
      {-0.285f,sg*0.036f,-0.004f,0.038f*th,0.040f*th,0.040f*th,lo}, {-0.20f,sg*0.030f,0,0.048f*th,0.050f*th,0.050f*th,lo}, {-0.165f,sg*0.028f,0,0.051f*th,0.053f*th,0.053f*th,hem},
      {-0.14f,sg*0.026f,0,0.051f*th,0.054f*th,0.054f*th,jacket}, {-0.03f,sg*0.010f,0,0.060f*th,0.064f*th,0.064f*th,jacket}, {0.022f,-sg*0.006f,0,0.054f*th,0.058f*th,0.060f*th,jacket}, {0.052f,-sg*0.032f,0,0.028f,0.034f,0.036f,jacket} };
    BODY(A,ar,ls);
    float hx=sg*0.052f;
    Ring hn[]={ {-0.655f,hx,0.022f,0.010f,0.018f,0.018f,skin}, {-0.63f,hx,0.020f,0.018f,0.032f,0.030f,skin}, {-0.595f,hx,0.016f,0.022f,0.038f,0.034f,skin}, {-0.555f,hx-sg*0.002f,0.012f,0.022f,0.028f,0.028f,skin}, {-0.535f,hx-sg*0.002f,0.012f,0.023f,0.025f,0.025f,skin} };
    BODY(A,hn,6); if(mdl_detail) m_tube(A,v3(hx-sg*0.008f,-0.57f,0.038f),v3(hx-sg*0.022f,-0.625f,0.056f),0.014f,0.009f,skin,5,1);
    if(s==1&&!bony&&(hum_style&HS_BAG)){ uint32_t bc=hum_acc; m_tube(A,v3(hx,-0.63f,0.02f),v3(hx,-0.73f,0.02f),0.012f,0.012f,shadec(bc,0.6f),4,1);
      Ring bag[]={ {-0.93f,hx+0.02f,0.02f,0.040f,0.125f,0.125f,shadec(bc,0.8f)}, {-0.90f,hx+0.02f,0.02f,0.052f,0.140f,0.140f,bc}, {-0.76f,hx+0.01f,0.02f,0.042f,0.115f,0.115f,bc}, {-0.725f,hx,0.02f,0.022f,0.085f,0.085f,bc} }; BODY(A,bag,8); } }
  /* fabric: per-vertex brightness noise and darker waist/hem so cloth does not read as flat plastic */
  for(int pi=0;pi<BONY_N;pi++){ Mesh*m=&h->part[pi]; if(!m->p) continue; for(int i=0;i<m->n;i++){ V3 q=m->p[i]; unsigned hh=((unsigned)(int)(q.x*517.f)*73856093u)^((unsigned)(int)(q.y*911.f)*19349663u)^((unsigned)(int)(q.z*733.f)*83492791u); float nz=((hh>>8)&255)/255.0f-0.5f; float k=1.0f+nz*0.07f;
      if(pi==BONY_TORSO){ float t=(q.y+0.02f)/0.4f; if(t<0)t=0; if(t>1)t=1; if(q.y>0.076f&&q.y<0.62f) k*=0.9f+0.1f*t; } else if(pi==BONY_LEG_L||pi==BONY_LEG_R){ if(q.y<-0.76f) k*=0.94f; }
      uint32_t c=m->c[i]; int r=(int)((c&255)*k),g=(int)(((c>>8)&255)*k),b=(int)(((c>>16)&255)*k); if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; m->c[i]=RGBA(r,g,b,c>>24); } }
  for(int k=0;k<2;k++){ mesh_split(&h->part[BONY_LEG_L+k],&h->part[BONY_SHIN_L+k],KNEE_Y); mesh_split(&h->part[BONY_ARM_L+k],&h->part[BONY_FORE_L+k],ELBOW_Y); } }
/* Same front/back sheet layout as tools/export_character.py: keep the two in step. */
void humanoid_skin(Humanoid*h,int tex){
  if(tex<0) return; skin_tex=tex;
  float y0=1e9f,y1=-1e9f; float off[BONY_N][2];
  for(int k=0;k<BONY_N;k++){ off[k][0]=0; off[k][1]=0.92f; if(k==BONY_ARM_L||k==BONY_FORE_L){ off[k][0]=-0.215f; off[k][1]=1.47f; } if(k==BONY_ARM_R||k==BONY_FORE_R){ off[k][0]=0.215f; off[k][1]=1.47f; }
    for(int i=0;i<h->part[k].n;i++){ float y=h->part[k].p[i].y+off[k][1]; y0=fminf(y0,y); y1=fmaxf(y1,y); } }
  float S=930.0f/(y1-y0);
  for(int k=0;k<BONY_N;k++){ Mesh*m=&h->part[k]; if(!m->n) continue; m->uv=malloc(m->n*2*sizeof(float)); if(!m->uv) continue;
    int arm=k==BONY_ARM_L||k==BONY_ARM_R||k==BONY_FORE_L||k==BONY_FORE_R, torso=k==BONY_TORSO;
    for(int i=0;i+2<m->n;i+=3){ float sx=0,sz=0,nz=0; for(int j=0;j<3;j++){ sx+=m->p[i+j].x+off[k][0]; sz+=m->p[i+j].z; nz+=m->nm[(i+j)*4+2]; }
      int r=m->c[i]&255,g=(m->c[i]>>8)&255,b=(m->c[i]>>16)&255;
      int pack=torso&&sz/3<-0.08f&&((abs(r-44)<=3&&abs(g-66)<=3&&abs(b-156)<=3)||(abs(r-28)<=3&&abs(g-42)<=3&&abs(b-101)<=3));
      float spread=torso?0:(arm?0.075f:0.012f)*(sx<0?-1.0f:1.0f);
      for(int j=0;j<3;j++){ float x=m->p[i+j].x+off[k][0]+spread,y=m->p[i+j].y+off[k][1],u,v;
        if(pack){ u=1320-x*S*1.5f; v=512-(y-1.30f)*S*1.5f; }
        else { u=nz>=0?300+x*S:860-x*S; v=970-(y-y0)*S; }
        m->uv[(i+j)*2]=u/1536.0f; m->uv[(i+j)*2+1]=v/1024.0f; } } } }
/* A photo atlas (1254 px square: face, back of head, shirt front and back, trousers front and back, an arm, a boot)
   projected onto the everyday body from the front and the back. */
static float within(float v,float a,float b){ return v<a?a:v>b?b:v; }
void humanoid_atlas(Humanoid*h,int tex,const AtlasFit*f){
  if(tex<0) return;
  for(int k=0;k<BONY_N;k++){ Mesh*m=&h->part[k]; if(!m->n) continue; free(m->uv); m->uv=malloc(m->n*2*sizeof(float)); if(!m->uv) continue; m->tex=tex+1;
    int arm=k==BONY_ARM_L||k==BONY_ARM_R||k==BONY_FORE_L||k==BONY_FORE_R, torso=k==BONY_TORSO;
    for(int i=0;i+2<m->n;i+=3){ float cy=0,nz=0; for(int j=0;j<3;j++){ cy+=m->p[i+j].y/3; nz+=m->nm[(i+j)*4+2]; }
      int front=nz>=0;
      for(int j=0;j<3;j++){ float x=m->p[i+j].x,y=m->p[i+j].y,z=m->p[i+j].z,u,v;
        if(arm){ if((f->sleeves==1&&cy>-0.285f)||(f->sleeves==2&&cy>-0.15f)){ u=within(1090+x*700,950,1232); v=within(560-y*500,520,745); }   /* cloth from the back of the jacket */
                 else { u=within(628+(0.05f-y)*865,620,1236); v=within(846+z*850,800,895); } }
        else if(torso&&cy>0.636f){ if(front){ u=within(305+x*f->face_s,14,594); v=within(f->eye_v+(0.801f-y)*f->face_s,10,604); }
                                   else { u=within(906-x*2900,626,1186); v=within(9+(0.95f-y)*1560,10,452); } }
        else if(torso&&cy>0.075f){ u=front?within(770+x*690,620,918):within(1090-x*690,944,1238); v=within(f->shirt_top+(0.66f-y)*490,f->shirt_top,756); }
        else if(!torso&&cy<-0.83f){ u=within(690+z*920,618,816); v=within(1086+(-0.835f-y)*1600,1084,1222); }   /* boot, seen from the side */
        else { u=front?within(162+x*780,16,308):within(462-x*720,330,595); v=within(630+(0.075f-y)*660,630,1234); }
        m->uv[(i+j)*2]=u/1254.0f; m->uv[(i+j)*2+1]=v/1254.0f; } } } }
/* rotate about a horizontal axis through (0,y,z) of the parent frame */
static void joint(float*out,const float*parent,float y,float z,float ang){ float A[16],R[16],B[16],T1[16]; mat_trans(A,0,y,z); mat_rotx(R,ang); mat_trans(B,0,-y,-z); mat_mul(T1,parent,A); mat_mul(T1,T1,R); mat_mul(out,T1,B); }
/* pose from joint angles: hip[] and arm[] swing (positive = behind), knee[] and elbow[] bends */
static void human_pose(const Humanoid*h,const float*M0,const float*hip,const float*knee,const float*arm,const float*elbow,float lean_a,float amb,float tr,float tg,float tb){
  float hipm[16],T[16],lean[16],torso[16],P[16],R[16],U[16],V[16],big[16];
  mat_id(big); big[0]=big[5]=big[10]=1.1f; mat_mul(T,M0,big); memcpy(big,T,sizeof big); M0=big;   /* chunkier people, as on the PSP games */
  mat_trans(T,0,0.92f,0); mat_mul(hipm,M0,T); mat_rotx(lean,lean_a); mat_mul(torso,hipm,lean);
  mesh_draw(&h->part[BONY_TORSO],torso,amb,tr,tg,tb);
  for(int s=0;s<2;s++){ float side=s?1.0f:-1.0f;
    mat_rotx(R,hip[s]); mat_mul(U,hipm,R); mesh_draw(&h->part[BONY_LEG_L+s],U,amb,tr,tg,tb);
    joint(V,U,-0.41f,0.050f,knee[s]); mesh_draw(&h->part[BONY_SHIN_L+s],V,amb,tr,tg,tb);
    mat_trans(P,side*0.215f,1.47f-0.92f,0); mat_mul(U,torso,P); mat_rotx(R,arm[s]); mat_mul(U,U,R); mesh_draw(&h->part[BONY_ARM_L+s],U,amb,tr,tg,tb);
    joint(V,U,-0.285f,-0.035f,-elbow[s]); mesh_draw(&h->part[BONY_FORE_L+s],V,amb,tr,tg,tb); } }
/* lying on the ground: the same joints, limbs straight */
void draw_human_down(const Humanoid*h,const float*M,float amb,float tr,float tg,float tb){ static const float hp[2]={0.12f,-0.12f},kn[2]={0.15f,0.5f},ar[2]={-0.11f,0.11f},el[2]={0.2f,0.6f}; human_pose(h,M,hp,kn,ar,el,0.0f,amb,tr,tg,tb); }
/* walk: stride phase in radians (one cycle = 2 pi); 0 = standing, and the swing grows in over the first radian */
void draw_human(const Humanoid*h,V3 pos,float yaw,float walk,float amb,float tr,float tg,float tb,int run){
  float M0[16],R[16],T[16]; float gait=fabsf(walk); if(gait>1) gait=1;
  float f=walk/6.2831853f; f=(f-floorf(f))*GAIT_KEYS; int i=(int)f%GAIT_KEYS,j=(i+1)%GAIT_KEYS; float k=f-(int)f;
  float v[9]; for(int n=0;n<9;n++) v[n]=(gait_data[run?1:0][i][n]*(1-k)+gait_data[run?1:0][j][n]*k)*gait;
  float hip[2]={v[0],v[1]},knee[2]={v[2]+0.04f,v[3]+0.04f},arm[2]={v[4],v[5]},elbow[2]={v[6]+0.12f,v[7]+0.12f};
  float drop=0; for(int s=0;s<2;s++){ float d=0.41f*cosf(hip[s])+0.41f*cosf(hip[s]+knee[s]); if(d>drop) drop=d; }
  float bob=(drop-0.82f)*1.1f; if(run) bob+=0.06f*fabsf(sinf(walk))*gait;      /* the lower foot stays on the ground; a run also leaves it */
  mat_trans(T,pos.x,pos.y+bob,pos.z); mat_roty(R,yaw); mat_mul(M0,T,R);
  human_pose(h,M0,hip,knee,arm,elbow,v[8]+0.03f,amb,tr,tg,tb); }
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
  mdl_round=1; m_tube(W,v3(-0.15f,0,0),v3(0.15f,0,0),wr,wr,RGBA(18,18,22,255),14,1); m_tube(W,v3(0.13f,0,0),v3(0.17f,0,0),wr*0.7f,wr*0.7f,RGBA(214,216,224,255),14,1); mdl_round=0; m_tube(W,v3(0.16f,0,0),v3(0.19f,0,0),wr*0.25f,wr*0.25f,RGBA(255,255,255,255),8,1);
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
static int mesh_exact(Mesh*m,int n,int tex){ memset(m,0,sizeof*m); m->p=malloc(n*sizeof(V3)); m->nm=malloc((size_t)n*4); m->uv=malloc((size_t)n*2*sizeof(float)); if(!m->p||!m->nm||!m->uv){ mesh_free(m); return 0; } m->n=m->cap=n; m->tex=tex+1; return 1; }
static void set_v(Mesh*m,int i,V3 p,V3 n,float u,float v){ m->p[i]=p; m->nm[i*4]=(int8_t)lrintf(n.x*127); m->nm[i*4+1]=(int8_t)lrintf(n.y*127); m->nm[i*4+2]=(int8_t)lrintf(n.z*127); m->nm[i*4+3]=0; m->uv[i*2]=u/256.0f; m->uv[i*2+1]=v/256.0f; }
/* wheel axis along x, outer face toward +x. The face is a 64px square at (fu,fv) of the sheet, the tread a strip from
   row tv0 to tv1; th is the sheet's height */
static void wheel_mesh(Mesh*m,float r,float w,float fu,float fv,float tv0,float tv1,int th,int lod,int tex){
  int seg=lod?8:14, i=0; if(!mesh_exact(m,seg*12,tex)) return;
  float cu=fu+32.0f, cv=fv+32.0f, k2=256.0f/th;
  for(int k=0;k<seg;k++){ float a=6.2831853f*k/seg, b=6.2831853f*(k+1)/seg, ca=cosf(a),sa=sinf(a),cb=cosf(b),sb=sinf(b);
    V3 A=v3(w,sa*r,ca*r),B=v3(w,sb*r,cb*r),C=v3(-w,sb*r,cb*r),D=v3(-w,sa*r,ca*r),X=v3(1,0,0),na=v3(0,sa,ca),nb=v3(0,sb,cb);
    set_v(m,i++,v3(w,0,0),X,cu,cv*k2); set_v(m,i++,A,X,cu-ca*31,(cv-sa*31)*k2); set_v(m,i++,B,X,cu-cb*31,(cv-sb*31)*k2);
    float u0=1+254.0f*k/seg, u1=1+254.0f*(k+1)/seg, va=(tv0+0.7f)*k2, vb=(tv1-0.7f)*k2;
    set_v(m,i++,A,na,u0,va); set_v(m,i++,B,nb,u1,va); set_v(m,i++,C,nb,u1,vb);
    set_v(m,i++,A,na,u0,va); set_v(m,i++,C,nb,u1,vb); set_v(m,i++,D,na,u0,vb);
    V3 Y=v3(-1,0,0); set_v(m,i++,v3(-w,0,0),Y,254,254); set_v(m,i++,D,Y,254,254); set_v(m,i++,C,Y,254,254); } }
void build_car_wheel(Mesh*m,int face,float r,int lod,int tex){ wheel_mesh(m,r,0.12f,(face%4)*64,(face/4)*64,192+face*6,198+face*6,256,lod,tex); }
void build_sprint_tyre(Mesh*m,int face,float r,float w,int lod,int tex){ wheel_mesh(m,r,w,face*64,0,64+face*16,80+face*16,128,lod,tex); }
void build_car_skin(CarModel*c,const CarSkin*s,int tex,int lod){
  memset(c,0,sizeof*c); const CarVtx*q=s->mesh[lod]; if(!mesh_exact(&c->body,s->n[lod],tex)) return;
  for(int i=0;i<s->n[lod];i++,q++) set_v(&c->body,i,v3(q->x*0.001f,q->y*0.001f,q->z*0.001f),v3(q->nx/127.0f,q->ny/127.0f,q->nz/127.0f),q->u,q->v);
  c->wheel_x=s->wheel_x; c->wheel_zf=s->wheel_zf; c->wheel_zr=s->wheel_zr; c->wheel_r=s->wheel_r; c->len=s->len; c->wid=s->wid; }
void draw_car(const CarModel*c,V3 pos,float yaw,float roll,float pitch,float spin,float steer,float amb,int lights,float glow){
  float T[16],R[16],Rr[16],Rp[16],M0[16],M[16]; mat_trans(T,pos.x,pos.y,pos.z); mat_roty(R,yaw); mat_rotz(Rr,roll); mat_rotx(Rp,pitch);
  mat_mul(M0,T,R); mat_mul(M0,M0,Rp); mat_mul(M0,M0,Rr);
  mesh_draw(&c->body,M0,amb,1,1,1); if(c->skin.n&&c->skin.uv) mesh_draw(&c->skin,M0,amb,1,1,1);
  for(int i=0;i<4;i++){ int front=i<2, right=i&1; float W1[16],S[16],Sp[16],A[16],B[16],Fl[16]; const Mesh*wm=&c->wheel; float wr=c->wheel_r; if(!front&&c->rr_r>0){ wm=right?&c->wheel_rl:&c->wheel_rr; wr=right?c->rl_r:c->rr_r; }
    V3 p=v3(right?c->wheel_x-0.12f:-(c->wheel_x-0.12f),wr,front?c->wheel_zf:c->wheel_zr);
    mat_trans(W1,p.x,p.y,p.z); mat_roty(S,front?steer:0); mat_rotx(Sp,spin); mat_mul(A,W1,S); mat_mul(B,A,Sp);
    if(!right){ mat_roty(Fl,3.14159265f); mat_mul(B,A,Fl); mat_mul(B,B,Sp); }
    mat_mul(M,M0,B); mesh_draw(wm,M,amb,1,1,1); } }

void mesh_trim(Mesh*m){ if(!m->p||m->cap<=m->n||m->n<=0) return; int n=m->n; V3*p=realloc(m->p,n*sizeof(V3)); if(p) m->p=p; int8_t*q=realloc(m->nm,n*4); if(q) m->nm=q; uint32_t*c=realloc(m->c,n*sizeof(uint32_t)); if(c) m->c=c; m->cap=n; }
