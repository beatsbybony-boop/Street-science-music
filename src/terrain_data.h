/* Default flat terrain. tools/fetch_lewistown_dem.py replaces this with USGS data. */
#ifdef FRESH_MAP_CANDIDATE
#include "../build/terrain_data_candidate.h"
#else
#ifndef STREET_SCIENCE_TERRAIN_DATA_H
#define STREET_SCIENCE_TERRAIN_DATA_H
#define TERRAIN_GRID_W 129
#define TERRAIN_GRID_H 129
#define TERRAIN_BASE_ELEVATION_M 0.0f
#define TERRAIN_MAP_METERS 1228.80f
static const short terrain_elev_dm[TERRAIN_GRID_H][TERRAIN_GRID_W] = {{0}};
#endif
#endif
