#ifndef CINE_DATA_H
#define CINE_DATA_H
#define CINE_BONES 17
enum { CL_IDLE, CL_TALK, CL_BIG, CL_LISTEN, CL_WALK, CL_RUN };   /* walk and run: Bony only */
extern const float cine_bonylo_stride[2];   /* metres covered by one walk / run cycle */
/* one detailed person (src/cine_mouse.c, src/cine_bony.c, cine_dutch.c from tools/bake_cine_human.py) */
typedef struct { int nv, nt; const short *pos; const signed char *nrm; const unsigned char *bw; const unsigned short *tri, *uv;
  const unsigned int *pal; const unsigned char *tex; const short *anim, *clip_start, *clip_len, *rest; } CineModel;
extern const CineModel cine_mouse, cine_bony, cine_bonylo, cine_dutch;   /* bonylo: the player in the street */
#endif
