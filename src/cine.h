#ifndef CINE_H
#define CINE_H
#include "world.h"
#include "cine_data.h"
extern int cine_hi;   /* 1 = enough memory for detailed cut-scene people (emulator, PSP-2000 and later) */
/* a pose is 17 bones of rotation (x,y,z,w) and offset (x,y,z) */
typedef struct { float q[CINE_BONES][4], t[CINE_BONES][3]; } Pose;
void cine_sample(const CineModel *m, Pose *p, int clip, float seconds);
void cine_sample_loop(const CineModel *m, Pose *p, int clip, float phase);   /* a looping cycle; phase 0..1 */
void cine_lie(Pose *p);                                                    /* flat on the ground, face up */
void cine_blend(Pose *p, const Pose *from, float k);           /* k = 0 keeps from, 1 keeps p */
void cine_reach(const CineModel *m, Pose *p, int right, V3 target, float k);       /* bring a hand to a point (body space) */
V3   cine_joint(const CineModel *m, const Pose *p, int bone);                      /* where a joint is, in body space */
void cine_level_head(const CineModel *m, Pose *p, float k);  /* lift a bowed head toward the line of the chest */
void cine_draw(const CineModel *m, const Pose *p, V3 pos, float yaw, float amb, float tr, float tg, float tb);
#endif
