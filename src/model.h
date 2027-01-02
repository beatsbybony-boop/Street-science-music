#ifndef MODEL_H
#define MODEL_H
#include "gfx.h"
#include "mathx.h"
typedef struct { int n, cap; V3 *p; int8_t *nm; /* 4 bytes per vertex: normal xyz*127, specular*120 (-1 = unlit) */ uint32_t *c; float *uv; int tex; /* sheet for uv: texture id+1, 0 = the character skin */ /* u,v per vertex when the mesh is painted from a sheet, else NULL */ } Mesh;
void mesh_free(Mesh*m);
void m_box(Mesh*m,V3 c,V3 sz,uint32_t col);
void m_tube(Mesh*m,V3 a,V3 b,float r0,float r1,uint32_t col,int seg,float sq);
void m_blob(Mesh*m,V3 c,V3 r,uint32_t col,int nl,int nm);
void m_quad(Mesh*m,V3 a,V3 b,V3 c,V3 d,uint32_t col,float spec);
typedef struct { float z,hw,yb,yt; } Sec;
void m_loft(Mesh*m,const Sec*s,int n,int kind,uint32_t body,uint32_t glass,uint32_t roof,float spec);
void mesh_draw(const Mesh*m,const float*model,float amb,float tint_r,float tint_g,float tint_b);
extern V3 SUN;
/* 2 = full, 1 = near (normal play), 0 = far. Set before calling a builder. */
extern int mdl_detail;
extern int mdl_round;   /* set around wheel parts: stays round and closed at every detail level */
/* characters / vehicles */
enum { BONY_LEG_L, BONY_LEG_R, BONY_TORSO, BONY_ARM_L, BONY_ARM_R, BONY_SHIN_L, BONY_SHIN_R, BONY_FORE_L, BONY_FORE_R, BONY_N };
void mesh_trim(Mesh*m);
typedef struct { Mesh part[BONY_N]; } Humanoid;
void humanoid_skin(Humanoid*h,int tex);
typedef struct { float face_s, eye_v, shirt_top; int sleeves; } AtlasFit;   /* face scale (px per metre), eye row, shirt top row; long sleeves */
void humanoid_atlas(Humanoid*h,int tex,const AtlasFit*f);
void build_human(Humanoid*h,uint32_t jacket,uint32_t jacket_d,uint32_t pants,uint32_t skin,uint32_t hair,uint32_t cap,int bony);
void draw_human_down(const Humanoid*h,const float*M,float amb,float tr,float tg,float tb);
void draw_human(const Humanoid*h,V3 pos,float yaw,float walk,float amb,float tr,float tg,float tb,int running);
enum { CK_LOWRIDER, CK_SEDAN, CK_POLICE, CK_PICKUP, CK_COUNT };
/* extra body styles for build_car (visual only; physics kinds above are unchanged) */
enum { CKS_SUV=10, CKS_HATCH, CKS_VAN, CKS_WAGON };
/* clothing flags for build_human, set before calling it */
enum { HS_SHORT_SLEEVES=1, HS_SHORTS=2, HS_LONG_HAIR=4, HS_BALD=8, HS_HOODIE=16, HS_VEST=32, HS_GLASSES=64, HS_HAT=128, HS_BAG=256, HS_PACK=512, HS_TIE=1024, HS_FEM=2048 /* a woman's shape without the long hair */ };
extern uint32_t hum_acc, hum_shoe;
extern int hum_style;
typedef struct { Mesh body, wheel; float wheel_x, wheel_zf, wheel_zr, wheel_r, len, wid;
  Mesh skin, wheel_rl, wheel_rr; float rl_r, rr_r; /* sprint cars: UV-mapped panels and bigger rear tyres */ } CarModel;
void build_car(CarModel*c,int kind,uint32_t color,uint32_t trim);
/* textured street cars (src/car_tex.c): the body from its sheet, and wheels painted from the wheel sheet */
#include "car_tex.h"
void build_car_skin(CarModel*c,const CarSkin*s,int tex,int lod);
void build_car_wheel(Mesh*m,int face,float r,int lod,int tex);
void build_sprint_tyre(Mesh*m,int face,float r,float half_w,int lod,int tex);
void draw_car(const CarModel*c,V3 pos,float yaw,float roll,float pitch,float wheelspin,float steer,float amb,int lights,float glow);
#endif
