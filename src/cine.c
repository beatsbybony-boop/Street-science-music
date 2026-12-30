/* Detailed cut-scene person: a skinned body driven by recorded movement (tools/bake_cine_human.py). */
#include <math.h>
#include <string.h>
#include "cine.h"
#include "gfx.h"
int cine_hi = 1;
#define MAXV 2000
/* joints of the body as it was built (metres, feet at 0, facing +z); read back from the first animation frame */
static const signed char PAR[CINE_BONES] = {-1,0,1,2,3, 2,5,6, 2,8,9, 0,11,12, 0,14,15};
static void qrot(const float *q, const float *v, float *o){
  float x=q[0],y=q[1],z=q[2],w=q[3];
  float tx=2*(y*v[2]-z*v[1]), ty=2*(z*v[0]-x*v[2]), tz=2*(x*v[1]-y*v[0]);
  o[0]=v[0]+w*tx+(y*tz-z*ty); o[1]=v[1]+w*ty+(z*tx-x*tz); o[2]=v[2]+w*tz+(x*ty-y*tx); }
static void qmul(const float *a, const float *b, float *o){
  float r[4]={a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1], a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
              a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3], a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};
  memcpy(o,r,sizeof r); }
static void qnorm(float *q){ float l=sqrtf(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]); if(l<1e-6f){ q[0]=q[1]=q[2]=0; q[3]=1; return; } for(int i=0;i<4;i++) q[i]/=l; }
static void mixq(float *a, const float *b, float k){ float d=a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3], s=d<0?-1.0f:1.0f; for(int i=0;i<4;i++) a[i]=a[i]*(1-k)+s*b[i]*k; qnorm(a); }
void cine_sample(const CineModel *m, Pose *p, int clip, float seconds){
  int n=m->clip_len[clip], start=m->clip_start[clip];
  float f=seconds*15.0f; int span=2*(n-1); f=fmodf(f,(float)span); if(f>n-1) f=span-f;   /* play forward, then back: no jumps */
  int i=(int)f; float k=f-i; int j=i+1<n?i+1:i;
  for(int b=0;b<CINE_BONES;b++){ const short *a=m->anim+((start+i)*CINE_BONES+b)*7, *c=m->anim+((start+j)*CINE_BONES+b)*7; float d[4];
    for(int q=0;q<4;q++){ p->q[b][q]=a[q]/32767.0f; d[q]=c[q]/32767.0f; } mixq(p->q[b],d,k);
    for(int q=0;q<3;q++) p->t[b][q]=(a[4+q]+(c[4+q]-a[4+q])*k)/8192.0f; } }
static void pose_mix(const CineModel *m, Pose *p, int fi, int fj, float k){
  for(int b=0;b<CINE_BONES;b++){ const short *a=m->anim+(fi*CINE_BONES+b)*7, *c=m->anim+(fj*CINE_BONES+b)*7; float d[4];
    for(int q=0;q<4;q++){ p->q[b][q]=a[q]/32767.0f; d[q]=c[q]/32767.0f; } mixq(p->q[b],d,k);
    for(int q=0;q<3;q++) p->t[b][q]=(a[4+q]+(c[4+q]-a[4+q])*k)/8192.0f; } }
void cine_sample_loop(const CineModel *m, Pose *p, int clip, float phase){
  int n=m->clip_len[clip], start=m->clip_start[clip]; float f=(phase-floorf(phase))*n; int i=(int)f%n; pose_mix(m,p,start+i,start+(i+1)%n,f-(int)f); }
void cine_lie(Pose *p){
  const float h=-0.70710678f; float qx[4]={h,0,0,0.70710678f};      /* a quarter turn about the sideways axis */
  for(int b=0;b<CINE_BONES;b++){ float r[4],t[3]; qmul(qx,p->q[b],r); memcpy(p->q[b],r,sizeof r); qrot(qx,p->t[b],t); t[1]+=0.14f; memcpy(p->t[b],t,sizeof t); } }
void cine_blend(Pose *p, const Pose *from, float k){
  if(k>=1) return;
  for(int b=0;b<CINE_BONES;b++){ float q[4]; memcpy(q,from->q[b],sizeof q); mixq(q,p->q[b],k); memcpy(p->q[b],q,sizeof q); for(int i=0;i<3;i++) p->t[b][i]=from->t[b][i]+(p->t[b][i]-from->t[b][i])*k; } }
/* rest position of each joint of this person */
typedef float Rest[CINE_BONES][3];
static void rest_of(const CineModel *m, Rest R){ for(int b=0;b<CINE_BONES;b++) for(int i=0;i<3;i++) R[b][i]=m->rest[b*3+i]/8192.0f; }
static V3 joint_of(const Rest REST, const Pose *p, int b){ float o[3]; qrot(p->q[b],REST[b],o); return v3(o[0]+p->t[b][0],o[1]+p->t[b][1],o[2]+p->t[b][2]); }
V3 cine_joint(const CineModel *m, const Pose *p, int b){ Rest R; rest_of(m,R); return joint_of(R,p,b); }
void cine_level_head(const CineModel *m, Pose *p, float k){
  Rest R; rest_of(m,R); V3 j=joint_of(R,p,4); mixq(p->q[4],p->q[2],k); float o[3]; qrot(p->q[4],R[4],o); p->t[4][0]=j.x-o[0]; p->t[4][1]=j.y-o[1]; p->t[4][2]=j.z-o[2]; }
static void arc_q(V3 a, V3 b, float *q){ a=v3norm(a); b=v3norm(b); V3 c=v3cross(a,b); q[0]=c.x; q[1]=c.y; q[2]=c.z; q[3]=1.0f+v3dot(a,b); qnorm(q); }
/* turn one bone (and everything hanging from it) so that it points from its joint toward dir */
static void aim_bone(const Rest REST, Pose *p, int b, int child, V3 joint, V3 dir, float k){
  float cur[4]; memcpy(cur,p->q[b],sizeof cur); float rd[3]={REST[child][0]-REST[b][0],REST[child][1]-REST[b][1],REST[child][2]-REST[b][2]}, now[3]; qrot(cur,rd,now);
  float d[4], want[4]; arc_q(v3(now[0],now[1],now[2]),dir,d); qmul(d,cur,want); mixq(cur,want,k); memcpy(p->q[b],cur,sizeof cur);
  float o[3]; qrot(cur,REST[b],o); p->t[b][0]=joint.x-o[0]; p->t[b][1]=joint.y-o[1]; p->t[b][2]=joint.z-o[2]; }
void cine_reach(const CineModel *m, Pose *p, int right, V3 target, float k){
  Rest REST; rest_of(m,REST); int up=right?8:5, lo=up+1, hand=up+2;
  V3 s=joint_of(REST,p,up); float a=v3len(v3(REST[lo][0]-REST[up][0],REST[lo][1]-REST[up][1],REST[lo][2]-REST[up][2])), b=v3len(v3(REST[hand][0]-REST[lo][0],REST[hand][1]-REST[lo][1],REST[hand][2]-REST[lo][2]));
  V3 to=v3sub(target,s); float d=v3len(to); if(d>a+b-0.01f) d=a+b-0.01f; if(d<0.12f) d=0.12f; to=v3norm(to);
  float x=(a*a-b*b+d*d)/(2*d), h=sqrtf(fmaxf(0,a*a-x*x));
  V3 pole=v3(right?-0.6f:0.6f,-0.8f,0.1f); pole=v3norm(v3sub(pole,v3mul(to,v3dot(pole,to))));   /* elbow goes down and out */
  V3 elbow=v3add(s,v3add(v3mul(to,x),v3mul(pole,h))), end=v3add(s,v3mul(to,d));
  aim_bone(REST,p,up,lo,s,v3sub(elbow,s),k); V3 e=joint_of(REST,p,up); { float rd[3]={REST[lo][0]-REST[up][0],REST[lo][1]-REST[up][1],REST[lo][2]-REST[up][2]},o[3]; qrot(p->q[up],rd,o); e=v3(e.x+o[0],e.y+o[1],e.z+o[2]); }
  aim_bone(REST,p,lo,hand,e,v3sub(end,e),k);
  { float rd[3]={REST[hand][0]-REST[lo][0],REST[hand][1]-REST[lo][1],REST[hand][2]-REST[lo][2]},o[3],h2[3]; qrot(p->q[lo],rd,o); memcpy(p->q[hand],p->q[lo],sizeof p->q[0]); qrot(p->q[hand],REST[hand],h2);
    p->t[hand][0]=e.x+o[0]-h2[0]; p->t[hand][1]=e.y+o[1]-h2[1]; p->t[hand][2]=e.z+o[2]-h2[2]; } }
void cine_draw(const CineModel *m, const Pose *p, V3 pos, float yaw, float amb, float tr, float tg, float tb){
  static float P[MAXV][3]; static uint32_t C[MAXV]; if(m->nv>MAXV) return;
  static const CineModel *had[4]; static int ids[4]; int k0=m==&cine_bony?0:m==&cine_dutch?2:m==&cine_bonylo?3:1;   /* one texture slot each */
  if(had[k0]!=m){ had[k0]=m; ids[k0]=gfx_tex_static8(256,256,m->tex,(const uint32_t*)m->pal); }
  int tex=ids[k0];
  float M[CINE_BONES][12], sy=sinf(yaw), cy=cosf(yaw);
  for(int b=0;b<CINE_BONES;b++){ float x=p->q[b][0],y=p->q[b][1],z=p->q[b][2],w=p->q[b][3];
    float r[9]={1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w), 2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w), 2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)};
    for(int i=0;i<3;i++){ M[b][i*4+0]=r[i*3+0]; M[b][i*4+1]=r[i*3+1]; M[b][i*4+2]=r[i*3+2]; M[b][i*4+3]=p->t[b][i]; } }
  V3 sun=v3norm(v3(0.35f,0.75f,0.55f));
  for(int i=0;i<m->nv;i++){ const short *s=m->pos+i*3; const signed char *nn=m->nrm+i*3; const unsigned char *bw=m->bw+i*3;
    float v[3]={s[0]/8192.0f,s[1]/8192.0f,s[2]/8192.0f}, o[3], n[3];
    const float *a=M[bw[0]], *b=M[bw[1]]; float wa=bw[2]/255.0f, wb=1-wa;
    for(int k=0;k<3;k++){ o[k]=wa*(a[k*4]*v[0]+a[k*4+1]*v[1]+a[k*4+2]*v[2]+a[k*4+3])+wb*(b[k*4]*v[0]+b[k*4+1]*v[1]+b[k*4+2]*v[2]+b[k*4+3]);
      n[k]=(a[k*4]*nn[0]+a[k*4+1]*nn[1]+a[k*4+2]*nn[2])/127.0f; }
    P[i][0]=pos.x+o[0]*cy+o[2]*sy; P[i][1]=pos.y+o[1]; P[i][2]=pos.z-o[0]*sy+o[2]*cy;
    float wx=n[0]*cy+n[2]*sy, wz=-n[0]*sy+n[2]*cy, lam=wx*sun.x+n[1]*sun.y+wz*sun.z; if(lam<0) lam=0;
    float L=amb*0.9f+0.55f*lam; int r=(int)(255*L*tr), g=(int)(255*L*tg), bl=(int)(255*L*tb);
    C[i]=RGBA(r>255?255:r,g>255?255:g,bl>255?255:bl,255); }
  Vtx *out=gfx_alloc(m->nt*3); if(!out) return;
  for(int i=0;i<m->nt*3;i++){ int k=m->tri[i]; out[i].u=m->uv[i*2]/32767.0f; out[i].v=m->uv[i*2+1]/32767.0f; out[i].col=C[k]; out[i].x=P[k][0]; out[i].y=P[k][1]; out[i].z=P[k][2]; }
  float I[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; gfx_model(I); gfx_tex(tex); gfx_tris(out,m->nt*3); gfx_tex(-1); }
