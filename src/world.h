#ifndef WORLD_H
#define WORLD_H
#include "gfx.h"
#include "mathx.h"
#include "map_vec.h"
#include "tiles.h"
/* Map tile size is metric: the legacy raster is 2.4 m/tile, while the
 * isolated 5 km candidate declares its own 9.765625 m/tile scale. Keep
 * movement, vehicle dimensions, collision, terrain sampling and rendering
 * in metres by selecting the dataset's scale here. */
#ifndef TS
#ifdef MAP_METRES_PER_TILE
#define TS MAP_METRES_PER_TILE
#else
#define TS 2.4f
#endif
#endif
extern int tex_shadow, tex_font, tex_glow;
extern float daylight; extern int world_R; extern int world_builds; extern int world_fail; extern int world_fi[3]; extern int world_missing;                 /* 1 = day, 0 = night */
void world_init(void);
void world_draw(V3 eye, V3 fwd, float time_s);
float world_view_range(void);
void world_fog_range(float*n,float*f);
int  tile_building(int tx,int ty);
int  tile_water(int tx,int ty);
int  tile_road(int tx,int ty);
int  tile_walk(int tx,int ty);
const char *street_name_at(float x,float z);
int  solid_at(float x,float z);
int  business_front(const char*key,float*x,float*z);
/* Middle Road Speedway: the dirt oval in the map (centre and half-widths in metres), banked and walled after Port Royal Speedway */
#define OV_X 1055.0f
#define OV_Z 4075.0f
#define OV_A 42.0f
#define OV_B 80.0f
#define OV_WALL_OUT 7.8f   /* concrete wall, metres outside the racing centre line */
#define OV_WALL_IN  8.2f   /* barriers, metres inside it */
int   oval_offset(float x,float z,float*d,float*nx,float*nz);  /* near the oval: offset from the centre line (+ outward) and the outward direction */
float oval_bank(float x,float z);
int   oval_gap(float x,float z);   /* where the access road goes through the walls */
extern int oval_walls_off;         /* set while testing cars, which scrape along the walls instead of stopping dead */
float ground_y(float x,float z);
float surf_y(float x,float z,float y);   /* like ground_y, but something under a bridge stays under it */
void world_probe(float y);
float building_h(int tx,int ty);
void sky_color(uint32_t*top,uint32_t*horizon);
void draw_blob_shadow(V3 p,float r,float a);
void draw_text(int x,int y,const char*s,uint32_t col,int scale);
int  text_w(const char*s,int scale);
void draw_rect(float x,float y,float w,float h,uint32_t col);
void draw_poly_fan(float cx,float cy,float r,int n,uint32_t col,float a0,float a1);
void world_radar(float cx,float cy,float rad,V3 ctr,float yaw,float range);
int world_under_deck(float x,float z);
int world_prop_hit(float x,float z,float fx,float fz,float hl,float hw);
#endif
