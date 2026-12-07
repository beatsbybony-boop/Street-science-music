#ifndef MATHX_H
#define MATHX_H
#include <math.h>
#include <string.h>
typedef struct { float x, y, z; } V3;
static inline V3 v3(float x,float y,float z){V3 r={x,y,z};return r;}
static inline V3 v3add(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static inline V3 v3sub(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static inline V3 v3mul(V3 a,float s){return v3(a.x*s,a.y*s,a.z*s);}
static inline float v3dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V3 v3cross(V3 a,V3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static inline float v3len(V3 a){return sqrtf(v3dot(a,a));}
static inline V3 v3norm(V3 a){float l=v3len(a);return l>1e-6f?v3mul(a,1/l):a;}
/* column-major 4x4 (OpenGL / PSP gum layout): m[col*4+row] */
static inline void mat_id(float*m){memset(m,0,64);m[0]=m[5]=m[10]=m[15]=1;}
static inline void mat_mul(float*o,const float*a,const float*b){float r[16];for(int c=0;c<4;c++)for(int rr=0;rr<4;rr++){float s=0;for(int k=0;k<4;k++)s+=a[k*4+rr]*b[c*4+k];r[c*4+rr]=s;}memcpy(o,r,64);}
static inline void mat_trans(float*m,float x,float y,float z){mat_id(m);m[12]=x;m[13]=y;m[14]=z;}
static inline void mat_roty(float*m,float a){mat_id(m);m[0]=cosf(a);m[8]=sinf(a);m[2]=-sinf(a);m[10]=cosf(a);}
static inline void mat_rotx(float*m,float a){mat_id(m);m[5]=cosf(a);m[9]=-sinf(a);m[6]=sinf(a);m[10]=cosf(a);}
static inline void mat_rotz(float*m,float a){mat_id(m);m[0]=cosf(a);m[4]=-sinf(a);m[1]=sinf(a);m[5]=cosf(a);}
static inline void mat_persp(float*m,float fovy,float asp,float n,float f){float t=1/tanf(fovy/2);memset(m,0,64);m[0]=t/asp;m[5]=t;m[10]=(f+n)/(n-f);m[11]=-1;m[14]=2*f*n/(n-f);}
static inline void mat_ortho(float*m,float l,float r,float b,float t,float n,float f){mat_id(m);m[0]=2/(r-l);m[5]=2/(t-b);m[10]=-2/(f-n);m[12]=-(r+l)/(r-l);m[13]=-(t+b)/(t-b);m[14]=-(f+n)/(f-n);}
static inline void mat_lookat(float*m,V3 e,V3 c,V3 up){V3 f=v3norm(v3sub(c,e)),s=v3norm(v3cross(f,up)),u=v3cross(s,f);mat_id(m);m[0]=s.x;m[4]=s.y;m[8]=s.z;m[1]=u.x;m[5]=u.y;m[9]=u.z;m[2]=-f.x;m[6]=-f.y;m[10]=-f.z;m[12]=-v3dot(s,e);m[13]=-v3dot(u,e);m[14]=v3dot(f,e);}
static inline V3 mat_pt(const float*m,V3 p){return v3(m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14]);}
static inline V3 mat_dir(const float*m,V3 p){return v3(m[0]*p.x+m[4]*p.y+m[8]*p.z,m[1]*p.x+m[5]*p.y+m[9]*p.z,m[2]*p.x+m[6]*p.y+m[10]*p.z);}
#endif
