#ifndef GFX_H
#define GFX_H
#include <stdint.h>
typedef struct { float u, v; uint32_t col; float x, y, z; } Vtx;
#define RGBA(r,g,b,a) ((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|((uint32_t)(a)<<24))
#define SCR_W 480
#define SCR_H 272
void gfx_init(void);
void gfx_begin(uint32_t clear);
void gfx_end(void);
void gfx_set_cam(const float *proj, const float *view);
void gfx_model(const float *m);
void gfx_fog(float znear, float zfar, uint32_t col);   /* zfar<=0 disables */
int  gfx_tex_create(int w, int h, const uint32_t *rgba, int repeat);
int  gfx_tex_static(int w, int h, const uint32_t *rgba);   /* like gfx_tex_create (clamped) but uses the pixels where they are: 16-byte aligned, never freed */
int  gfx_tex_static16(int w, int h, const uint16_t *px565);   /* the same for 16-bit 5650 pixels */
int  gfx_tex_static8(int w, int h, const uint8_t *idx, const uint32_t *pal);   /* 8-bit pixels with a 256-colour palette; both 16-byte aligned, never freed */
void gfx_tex(int id);                                   /* -1 = untextured */
void gfx_tex_update8(int id, const uint8_t *idx, const uint32_t *pal);   /* the pixels of a gfx_tex_static8 texture were rewritten */
void gfx_tris(const Vtx *v, int n);                     /* n vertices (3 per tri) */
void gfx_mode2d(int on);                                /* pixel coords, no depth */
void gfx_blend(int on);
Vtx *gfx_alloc(int n);                                  /* per-frame scratch vertices; NULL if the pool is full */
void gfx_depth_write(int on);
void gfx_cull(int on);                                  /* drop back faces (walls are wound to face outward) */
void gfx_depth_ro(float bias);                          /* depth test without writing; bias (NDC) pulls toward the camera. gfx_depth_write() ends it */
void gfx_static_ready(const Vtx *v, int n);             /* call once after filling a long-lived buffer */
void gfx_static_tris(const Vtx *v, int n, float ox, float oz);   /* draw it without copying; positions are from (ox,0,oz) */
extern int gfx_frame_tris;
extern int gfx_frame_calls;
extern int gfx_heap_kb;
#endif
extern void (*gfx_idle)(unsigned spare_us);   /* work to do while the graphics chip finishes the frame */
void gfx_tex_repeat(int id);   /* tile it instead of clamping at the edges */
