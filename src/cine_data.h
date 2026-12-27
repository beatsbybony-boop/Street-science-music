#ifndef CINE_DATA_H
#define CINE_DATA_H
#define CINE_BONES 17
enum { CL_IDLE, CL_TALK, CL_BIG, CL_LISTEN };
extern const int cine_nv, cine_nt;
extern const short cine_pos[]; extern const signed char cine_nrm[]; extern const unsigned char cine_bw[];
extern const unsigned short cine_tri[], cine_uv[];
extern const unsigned int cine_pal[]; extern const unsigned char cine_tex[];
extern const short cine_anim[], cine_clip_start[], cine_clip_len[], cine_rest[];
#endif
