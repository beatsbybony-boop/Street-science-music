/* textured street cars: data made by tools/gen_car_tex.py */
#ifndef CAR_TEX_H
#define CAR_TEX_H
#include <stdint.h>
typedef struct { int16_t x,y,z; uint8_t u,v; int8_t nx,ny,nz; } CarVtx;   /* millimetres, sheet pixels, unit normal * 127 */
typedef struct { const uint8_t*px; const uint32_t*const*pal; const CarVtx*mesh[2]; int n[2]; float wheel_x,wheel_zf,wheel_zr,wheel_r,len,wid; int wheel,colours; } CarSkin;
enum { CARTEX_SEDAN, CARTEX_COUPE, CARTEX_PICKUP, CARTEX_TROOPER, CARTEX_POLICE, CARTEX_SUV, CARTEX_BEETLE, CARTEX_LOWRIDER, CARTEX_WAGON, CARTEX_RIVIERA, CARTEX_VAN, CARTEX_CANDY, CARTEX_N };
extern const CarSkin car_skins[CARTEX_N];
/* pal[0] is the sheet as drawn; the rest are repaints */
extern const uint8_t ct_wheels[]; extern const uint32_t ct_wheels_pal[256];
extern const uint8_t ct_tyres[]; extern const uint32_t ct_tyres_pal[256];   /* sprint car wheels, 256x128 */
#endif
