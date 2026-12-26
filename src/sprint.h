#ifndef SPRINT_H
#define SPRINT_H
#include "model.h"
#define SPRINT_N 9
/* one sprint car: skin is UV-mapped to a livery atlas (skin.tex is set by the caller), body is flat colour */
void build_sprint(CarModel*c,uint32_t trim);
#endif
