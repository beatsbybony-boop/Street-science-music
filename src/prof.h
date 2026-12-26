/* Frame timing, only in AUTOTEST builds: PROF(n) charges the time since the previous mark to bucket n. */
#ifndef PROF_H
#define PROF_H
enum { PR_UPDATE, PR_SKY, PR_WORLD, PR_BUILD, PR_ENT, PR_HUD, PR_GPU, PR_VBL, PR_TREES, PR_LAMPS, PR_CARS, PR_PEDS, PR_CAM, PR_AI, PR_WALK, PR_SPAWN, PR_N };
#ifdef AUTOTEST
extern unsigned prof_us[PR_N];
void prof_mark(int bucket);
void prof_print(const char *tag, int frames);
void prof_reset(void);
#define PROF(n) prof_mark(n)
#else
#define PROF(n) ((void)0)
#endif
#endif
