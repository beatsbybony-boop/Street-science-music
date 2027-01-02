/* Winged sprint car. Forward is +z, the car's right side is -x, the ground is y=0 (metres).
   Painted panels are UV-mapped to the 1024x1024 livery layout in assets/vehicles/sprint-cars. */
#include "sprint.h"
#include <stdlib.h>
#define SKIN_MAX 420
typedef struct { float x0,y0,x1,y1; } Rc;   /* pixels in the 1024 layout */
static const Rc WING={480,34,990,460}, SIDE={34,600,490,850}, NOSE={526,526,990,990}, FWING={40,60,460,200},
  STRIPE={40,280,164,520}, TAIL={200,300,360,442}, NOSE_R={40,870,480,1010};   /* stripes only, no number: hood, nose and tail tank */
/* corners as seen from outside: top-left, top-right, bottom-right, bottom-left */
static void panel(CarModel*c,V3 tl,V3 tr,V3 br,V3 bl,Rc r){
  Mesh*m=&c->skin; if(!m->uv||m->n+6>SKIN_MAX) return; int n=m->n;
  m_quad(m,bl,br,tr,tl,RGBA(255,255,255,255),0); if(m->n!=n+6) return;
  float u0=r.x0/1024,u1=r.x1/1024,v0=r.y0/1024,v1=r.y1/1024,uv[12]={u0,v1, u1,v1, u1,v0, u0,v1, u1,v0, u0,v0};
  for(int i=0;i<12;i++) m->uv[n*2+i]=uv[i]; }
/* far cars (mdl_detail 0) get three-sided tubes and no fiddly parts */
static void tube(Mesh*m,V3 a,V3 b,float r0,float r1,uint32_t col,int n,float sq){ m_tube(m,a,b,r0,r1,col,mdl_detail==0?3:n,sq); }
static void flat(Mesh*m,V3 a,V3 b,V3 c,V3 d,uint32_t col){ m_quad(m,a,b,c,d,col,0.15f); }
/* a tapering body section from z0 (half width w0, bottom b0, top t0) forward to z1; painted sides and top */
static void shell(CarModel*c,float z0,float w0,float b0,float t0,float z1,float w1,float b1,float t1,uint32_t dark){
  V3 A=v3(w0,b0,z0),B=v3(w0,t0,z0),C=v3(-w0,t0,z0),D=v3(-w0,b0,z0),E=v3(w1,b1,z1),F=v3(w1,t1,z1),G=v3(-w1,t1,z1),H=v3(-w1,b1,z1);
  panel(c,F,B,A,E,STRIPE);            /* left side (+x) */
  panel(c,C,G,H,D,STRIPE);            /* right side (-x) */
  panel(c,G,C,B,F,STRIPE);            /* top */
  flat(&c->body,A,D,H,E,dark); }
static void wheel(Mesh*m,float r,float w){
  uint32_t tyre=RGBA(30,30,32,255),wall=RGBA(46,46,48,255),rim=RGBA(196,200,206,255),hub=RGBA(214,170,40,255);
  mdl_round=2;   /* see-through hexagons otherwise */
  m_tube(m,v3(-w*0.5f,0,0),v3(w*0.5f,0,0),r,r,tyre,12,1.0f);
  if(mdl_detail==0){ m_tube(m,v3(w*0.5f,0,0),v3(w*0.5f+0.03f,0,0),r*0.5f,r*0.5f,rim,8,1.0f); mdl_round=0; return; }
  m_tube(m,v3(w*0.5f,0,0),v3(w*0.5f+0.012f,0,0),r*0.82f,r*0.82f,wall,12,1.0f);
  m_tube(m,v3(w*0.5f,0,0),v3(w*0.5f+0.03f,0,0),r*0.55f,r*0.55f,rim,12,1.0f);
  mdl_round=0;
  tube(m,v3(w*0.5f+0.03f,0,0),v3(w*0.5f+0.10f,0,0),r*0.16f,r*0.10f,hub,6,1.0f);
  m_box(m,v3(w*0.5f+0.032f,-0.025f,0),v3(0.012f,0.05f,r*0.95f),RGBA(60,62,66,255)); }
void build_sprint(CarModel*c,uint32_t trim){
  uint32_t steel=RGBA(58,62,70,255),alum=RGBA(176,182,190,255),dark=RGBA(34,34,38,255),white=RGBA(226,228,232,255);
  Mesh*B=&c->body;
  c->skin.uv=malloc(SKIN_MAX*2*sizeof(float));
  /* frame rails, axles and bumpers */
  for(int s=-1;s<=1;s+=2){ float x=s*0.36f;
    tube(B,v3(x,0.34f,-1.55f),v3(x,0.34f,0.5f),0.05f,0.05f,trim,6,1.0f); tube(B,v3(x,0.34f,0.5f),v3(s*0.2f,0.36f,1.85f),0.05f,0.045f,trim,6,1.0f);
    /* nerf bar between the wheels */
    tube(B,v3(s*0.86f,0.42f,-0.38f),v3(s*0.86f,0.42f,0.72f),0.045f,0.045f,trim,6,1.0f);
    tube(B,v3(x,0.36f,-0.38f),v3(s*0.86f,0.42f,-0.38f),0.035f,0.035f,trim,5,1.0f); tube(B,v3(x,0.36f,0.72f),v3(s*0.86f,0.42f,0.72f),0.035f,0.035f,trim,5,1.0f); }
  tube(B,v3(-0.72f,0.33f,1.28f),v3(0.72f,0.33f,1.28f),0.04f,0.04f,alum,6,1.0f);
  tube(B,v3(-0.62f,0.48f,-0.95f),v3(0.62f,0.48f,-0.95f),0.075f,0.075f,alum,6,1.0f);
  tube(B,v3(-0.42f,0.40f,2.02f),v3(0.42f,0.40f,2.02f),0.035f,0.035f,trim,5,1.0f);
  tube(B,v3(-0.55f,0.62f,-1.92f),v3(0.55f,0.62f,-1.92f),0.04f,0.04f,trim,5,1.0f);
  for(int s=-1;s<=1;s+=2){ tube(B,v3(s*0.2f,0.36f,1.8f),v3(s*0.3f,0.40f,2.02f),0.025f,0.025f,trim,4,1.0f); tube(B,v3(s*0.3f,0.40f,-1.5f),v3(s*0.42f,0.62f,-1.92f),0.025f,0.025f,trim,4,1.0f); }
  /* exposed engine, injector stacks and headers */
  m_box(B,v3(0,0.42f,0.72f),v3(0.42f,0.36f,0.56f),steel); m_box(B,v3(0,0.78f,0.72f),v3(0.28f,0.10f,0.50f),alum);
  for(int k=0;k<4&&mdl_detail>0;k++){ float z=0.52f+k*0.13f; tube(B,v3(0,0.86f,z),v3(0,1.04f,z),0.035f,0.05f,alum,6,1.0f);
    for(int s=-1;s<=1;s+=2){ tube(B,v3(s*0.2f,0.68f,z),v3(s*0.48f,0.56f,z-0.05f),0.035f,0.035f,alum,5,1.0f); tube(B,v3(s*0.48f,0.56f,z-0.05f),v3(s*0.5f,0.34f,0.2f),0.035f,0.04f,alum,5,1.0f); } }
  /* hood and nose, cockpit sides, fuel tank tail */
  shell(c,0.99f,0.30f,0.38f,0.90f,1.45f,0.27f,0.36f,0.82f,dark);
  shell(c,1.45f,0.27f,0.36f,0.82f,1.85f,0.15f,0.36f,0.60f,dark);
  panel(c,v3(-0.15f,0.60f,1.85f),v3(0.15f,0.60f,1.85f),v3(0.15f,0.36f,1.85f),v3(-0.15f,0.36f,1.85f),STRIPE);
  for(int s=-1;s<=1;s+=2){ V3 a=v3(s*0.45f,0.82f,0.35f),b=v3(s*0.45f,0.90f,-0.85f),d=v3(s*0.45f,0.34f,-0.85f),e=v3(s*0.42f,0.34f,0.35f);
    if(s>0) panel(c,a,b,d,e,NOSE); else panel(c,b,a,e,d,NOSE_R); }
  flat(B,v3(-0.45f,0.34f,-0.85f),v3(0.45f,0.34f,-0.85f),v3(0.42f,0.34f,0.4f),v3(-0.42f,0.34f,0.4f),dark);
  shell(c,-1.72f,0.18f,0.66f,0.98f,-1.25f,0.36f,0.55f,1.18f,dark);
  shell(c,-1.25f,0.36f,0.55f,1.18f,-0.82f,0.40f,0.48f,1.02f,dark);
  panel(c,v3(0.18f,0.98f,-1.72f),v3(-0.18f,0.98f,-1.72f),v3(-0.18f,0.66f,-1.72f),v3(0.18f,0.66f,-1.72f),TAIL);   /* the number you follow */
  /* driver */
  m_box(B,v3(0,0.55f,-0.45f),v3(0.34f,0.55f,0.26f),dark);
  m_blob(B,v3(0,1.30f,-0.42f),v3(0.17f,0.18f,0.18f),white,5,8);
  m_box(B,v3(0,1.27f,-0.25f),v3(0.24f,0.07f,0.03f),RGBA(24,26,34,255));
  tube(B,v3(0,0.86f,0.12f),v3(0,1.04f,-0.04f),0.02f,0.02f,steel,4,1.0f);
  /* roll cage */
  for(int s=-1;s<=1;s+=2){ V3 fl=v3(s*0.42f,0.40f,0.28f),ft=v3(s*0.33f,1.58f,0.02f),rl=v3(s*0.44f,0.40f,-0.80f),rt=v3(s*0.36f,1.66f,-0.70f);
    tube(B,fl,ft,0.042f,0.042f,trim,6,1.0f); tube(B,rl,rt,0.042f,0.042f,trim,6,1.0f); tube(B,ft,rt,0.042f,0.042f,trim,6,1.0f); tube(B,v3(s*0.4f,0.9f,0.16f),v3(s*0.41f,0.95f,-0.75f),0.03f,0.03f,trim,4,1.0f);
    tube(B,ft,v3(s*0.36f,1.80f,0.06f),0.035f,0.035f,alum,4,1.0f); tube(B,rt,v3(s*0.36f,1.98f,-0.82f),0.035f,0.035f,alum,4,1.0f);
    tube(B,v3(s*0.34f,1.60f,0.0f),v3(s*0.14f,0.90f,1.0f),0.028f,0.028f,trim,4,1.0f); }
  tube(B,v3(-0.33f,1.58f,0.02f),v3(0.33f,1.58f,0.02f),0.04f,0.04f,trim,5,1.0f); tube(B,v3(-0.36f,1.66f,-0.70f),v3(0.36f,1.66f,-0.70f),0.04f,0.04f,trim,5,1.0f);
  /* top wing: leading edge low, trailing edge high, with tall sideboards */
  { float w=0.78f,zf=0.20f,yf=1.82f,zr=-1.15f,yr=2.10f,t=0.06f;
    panel(c,v3(w,yf+t,zf),v3(-w,yf+t,zf),v3(-w,yr+t,zr),v3(w,yr+t,zr),WING);
    flat(B,v3(-w,yf,zf),v3(w,yf,zf),v3(w,yr,zr),v3(-w,yr,zr),white);
    flat(B,v3(w,yf,zf),v3(-w,yf,zf),v3(-w,yf+t,zf),v3(w,yf+t,zf),trim);
    flat(B,v3(-w,yr,zr),v3(w,yr,zr),v3(w,yr+t+0.09f,zr-0.02f),v3(-w,yr+t+0.09f,zr-0.02f),trim);   /* wickerbill */
    for(int s=-1;s<=1;s+=2){ float x=s*(w+0.015f);
      V3 ft=v3(x,2.02f,0.34f),rt=v3(x,2.46f,-1.30f),rb=v3(x,1.84f,-1.22f),fb=v3(x,1.62f,0.38f);
      if(s>0) panel(c,ft,rt,rb,fb,SIDE); else panel(c,rt,ft,fb,rb,SIDE);
      float xi=s*(w-0.01f); V3 a=v3(xi,2.02f,0.34f),b=v3(xi,2.46f,-1.30f),d=v3(xi,1.84f,-1.22f),e=v3(xi,1.62f,0.38f);
      if(s>0) flat(B,b,a,e,d,dark); else flat(B,a,b,d,e,dark); } }
  /* front wing */
  { float w=0.62f; panel(c,v3(w,0.66f,1.98f),v3(-w,0.66f,1.98f),v3(-w,0.76f,1.55f),v3(w,0.76f,1.55f),FWING);
    flat(B,v3(-w,0.63f,1.98f),v3(w,0.63f,1.98f),v3(w,0.73f,1.55f),v3(-w,0.73f,1.55f),white);
    for(int s=-1;s<=1;s+=2){ float x=s*(w+0.01f); V3 a=v3(x,0.82f,2.02f),b=v3(x,0.90f,1.50f),d=v3(x,0.64f,1.52f),e=v3(x,0.56f,2.02f);
      if(s>0) panel(c,a,b,d,e,SIDE); else panel(c,b,a,e,d,SIDE);
      tube(B,v3(s*0.2f,0.55f,1.72f),v3(s*0.3f,0.69f,1.76f),0.02f,0.02f,alum,4,1.0f); } }
  /* staggered wheels: small fronts, big left rear, huge right rear (-x) */
  wheel(&c->wheel,0.33f,0.20f); wheel(&c->wheel_rl,0.42f,0.34f); wheel(&c->wheel_rr,0.52f,0.50f);
  c->wheel_x=0.90f; c->wheel_zf=1.28f; c->wheel_zr=-0.95f; c->wheel_r=0.33f; c->rl_r=0.42f; c->rr_r=0.52f; c->len=4.0f; c->wid=2.1f; }
