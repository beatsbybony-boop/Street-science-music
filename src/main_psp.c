#include <math.h>
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include "prof.h"
#include "gfx.h"
#include "game.h"
#include "world.h"
#include "audio.h"
#include <stdio.h>
#include <malloc.h>
#include <stdlib.h>
PSP_MODULE_INFO("StreetSciencePSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);
static int running = 1;
static int exit_cb(int a, int b, void *c) { running = 0; return 0; }
static int cb_thread(SceSize args, void *argp) { int id = sceKernelCreateCallback("exit", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }
static void setup_callbacks(void) { int t = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, NULL); if (t >= 0) sceKernelStartThread(t, 0, NULL); }
int main(int argc, char **argv) {
  setup_callbacks(); scePowerSetClockFrequency(333, 333, 166);
  sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
  gfx_init(); game_init();
#if !defined(AUTOTEST) || AUTOTEST == 6
  audio_init(argc > 0 ? argv[0] : NULL);
#endif
  { void *m = malloc(24 * 1024 * 1024); extern int cine_hi; cine_hi = m != NULL; free(m); }   /* only a PSP-2000 or later (or an emulator) can spare this */
#ifndef AUTOTEST
  game_open_menu();
#endif
#ifdef AUTOTEST
  extern int world_missing, world_missing_near;
  int frame = 0, slow = 0; u64 t0 = 0; float worst = 0;
  { int lo = 0, hi = 40000; while (lo < hi) { int mid = (lo + hi + 1) / 2; void *volatile p = malloc(mid * 1024); if (p) { free(p); lo = mid; } else hi = mid - 1; }
    printf("loaded: heap in use %d KB, largest free block %d KB\n", mallinfo().uordblks/1024, lo); }
#endif
  unsigned prev = 0; u64 last = sceKernelGetSystemTimeWide(); SceCtrlData pad;
  while (running) {
    sceCtrlPeekBufferPositive(&pad, 1); unsigned b = 0;
    if (pad.Buttons & PSP_CTRL_CROSS) b |= B_CROSS; if (pad.Buttons & PSP_CTRL_CIRCLE) b |= B_CIRCLE; if (pad.Buttons & PSP_CTRL_SQUARE) b |= B_SQUARE; if (pad.Buttons & PSP_CTRL_TRIANGLE) b |= B_TRI;
    if (pad.Buttons & PSP_CTRL_LTRIGGER) b |= B_L; if (pad.Buttons & PSP_CTRL_RTRIGGER) b |= B_R; if (pad.Buttons & PSP_CTRL_START) b |= B_START; if (pad.Buttons & PSP_CTRL_SELECT) b |= B_SELECT;
    if (pad.Buttons & PSP_CTRL_UP) b |= B_UP; if (pad.Buttons & PSP_CTRL_DOWN) b |= B_DOWN; if (pad.Buttons & PSP_CTRL_LEFT) b |= B_LEFT; if (pad.Buttons & PSP_CTRL_RIGHT) b |= B_RIGHT;
    float lx = ((int)pad.Lx - 128) / 128.0f, ly = ((int)pad.Ly - 128) / 128.0f; if (lx > -0.18f && lx < 0.18f) lx = 0; if (ly > -0.18f && ly < 0.18f) ly = 0;
#ifdef AUTOTEST
    lx = 0; ly = 0; b = 0;
    if (frame == 0) { game_debug_set_time(13.0f); if (AUTOTEST == 1) game_debug_teleport(1018.6f, 1042.0f, 2.21f); if (AUTOTEST == 3) game_debug_set_time(20.0f); if (AUTOTEST == 4) game_debug_open_trade_at(0);
#ifdef SPOT
      if (AUTOTEST == 5) { static const float L[12][2] = {{700,700},{1300,700},{1600,900},{500,1100},{1500,1300},{800,1400},{1200,1500},{1000,600},{1400,1100},{650,1250},{1100,800},{950,1300}}; game_debug_set_time(13.0f); game_debug_teleport(L[SPOT][0], L[SPOT][1], 1.0f); }
#endif
    }
    if (AUTOTEST == 9) {   /* whole-map sweep: look one way, then the other, at every square of town */
      static int sn; static int spot, n, sslow, holes, fails, bad, spots, worst_tris; static float sworst; static u64 st;
      if (n == 0) { if (!game_debug_sweep(spot)) { printf("SWEEP DONE: %d spots, %d with faults\n", spots, bad); running = 0; } fails = world_fail; sslow = 0; sworst = 0; holes = 0; worst_tris = 0; game_debug_set_time(13.0f); }
      else { float d = (sceKernelGetSystemTimeWide() - st) / 1000000.0f; if ((n > 45 && n <= 60) || n > 75) { if (d > 0.025f) sslow++; if (d > sworst) sworst = d; } if (gfx_frame_tris > worst_tris) worst_tris = gfx_frame_tris; }
      st = sceKernelGetSystemTimeWide();
      if (n == 1) { prof_reset(); sn = 0; } sn++;
      if (n == 60) { holes += world_missing; game_debug_turn(3.14159f); }
      if (n == 90) { holes += world_missing; int f = world_fail - fails; spots++;
        if (f || holes || sslow > 3) { bad++; int tx = 0, tz = 0; float px, pz; game_debug_get_position(&px, &pz); tx = (int)px; tz = (int)pz;
          printf("SPOT %d at %d,%d: build fails %d, missing %d, slow frames %d of 30, worst %.0f ms, tris %d\n", spot, tx, tz, f, holes, sslow, sworst * 1000.0f, worst_tris); prof_print("spot", sn); }
        spot++; n = -1; }
      n++;
    }
    if (AUTOTEST == 10 && frame >= 3) {   /* drive fast (40 m/s) across town and count blocks that are late */
      static const float W[6][2] = {{2546,2605},{3600,2605},{3600,1700},{2200,1700},{2200,3200},{3200,3200}};
      static int leg, late, late_near, most; static float along;
      float dx = W[leg+1][0]-W[leg][0], dz = W[leg+1][1]-W[leg][1], len = sqrtf(dx*dx+dz*dz);
      along += 40.0f/60.0f; if (along >= len && leg < 4) { along -= len; leg++; dx = W[leg+1][0]-W[leg][0]; dz = W[leg+1][1]-W[leg][1]; len = sqrtf(dx*dx+dz*dz); }
      float t = along < len ? along/len : 1.0f;
      game_debug_fly(W[leg][0]+dx*t, W[leg][1]+dz*t, atan2f(dx, dz));
      if (frame > 60) { if (world_missing) late++; if (world_missing_near) late_near++; if (world_missing > most) most = world_missing; }
      if (frame == 3599) printf("FAST DRIVE: %d of %d frames had a block missing, %d within 120 m, most %d\n", late, frame-60, late_near, most);
    }
    if (AUTOTEST == 11 && frame == 3) { extern int cine_hi; printf("CINE detail %s\n", cine_hi ? "high" : "low"); game_debug_scene(); }
    if (AUTOTEST == 11 && frame == 120) { extern void game_debug_scene2(void); game_debug_scene2(); }
    if (AUTOTEST == 2) { if (frame == 3) game_debug_enter_car(); if (frame > 6) { b = B_CROSS; ly = -1; if (frame > 160) lx = 0.25f; } }
    if (AUTOTEST == 4) { if (frame == 5) b = B_TRI; if (frame == 150) { game_debug_open_trade_at(1); game_debug_trade_message("NEW DAY","TOWN IS FLOODED WITH WEED. DIRT CHEAP.",NULL); } }
    if (AUTOTEST == 6 && frame == 120) game_debug_enter_car(); if (AUTOTEST == 6 && frame > 126) { b = B_CROSS; ly = -1; if (frame > 300) lx = 0.25f; }
    if (AUTOTEST == 7 && frame == 3) game_debug_race();
    if (AUTOTEST == 8) { if (frame == 10) b = B_START; if (frame == 14) b = B_DOWN; if (frame == 18) b = B_CROSS; if (frame == 80 || frame == 120) b = B_R; }   /* pause, open the map, zoom in twice */
    if (frame == 30) { t0 = sceKernelGetSystemTimeWide(); prof_reset(); }
    if (AUTOTEST != 9 && frame >= (AUTOTEST == 10 ? 3600 : AUTOTEST == 6 || AUTOTEST == 7 ? 900 : 180)) { float secs = (sceKernelGetSystemTimeWide() - t0) / 1000000.0f; printf("freemem %d KB maxfree %d KB\n", (int)(sceKernelTotalFreeMemSize()/1024), (int)(sceKernelMaxFreeMemSize()/1024)); prof_print("avg", frame - 30); printf("builds %d fail %d path %d bytes %d cache %d\n", world_builds, world_fail, world_fi[0], world_fi[1], world_fi[2]); printf("AUTOTEST %d: %d frames in %.2f emulated s (%.1f fps), slow frames %d, worst %.1f ms, heap used %d KB, tris %d, calls %d\n", AUTOTEST, frame - 30, secs, (frame - 30) / secs, slow, worst * 1000.0f, mallinfo().uordblks/1024, gfx_frame_tris, gfx_frame_calls); running = 0; }
    frame++;
#endif
    float rx = 0, ry = 0; int rs = (pad.Rsrv[0] | pad.Rsrv[1]) != 0; if (rs) { rx = ((int)pad.Rsrv[0] - 128) / 128.0f; ry = ((int)pad.Rsrv[1] - 128) / 128.0f; if (rx > -0.25f && rx < 0.25f) rx = 0; if (ry > -0.25f && ry < 0.25f) ry = 0; }
    Pad p = { lx, ly, b, b & ~prev, rx, ry, rs }; prev = b;
    u64 now = sceKernelGetSystemTimeWide(); float dt = (now - last) / 1000000.0f; last = now;
    { int vf = (int)(dt * 60.0f + 0.5f); if (vf < 1) vf = 1; dt = vf / 60.0f; }   /* whole video frames: raw timer noise made walking judder */
#ifdef AUTOTEST
    if (frame > 31) { if (dt > worst) worst = dt; if (dt > 0.025f) slow++; } /* slow = missed a 60 Hz refresh */
    if (AUTOTEST == 10 || AUTOTEST == 5) {   /* which part of the frame the late ones spent their time in */
      static unsigned snap[PR_N], sum[PR_N]; static int n;
      if (frame > (AUTOTEST == 5 ? 31 : 61) && dt > 0.025f) { if (AUTOTEST == 5) printf("LATE AT frame %d: build %.1f ai %.1f world %.1f ent %.1f cars %.1f peds %.1f walk %.1f spawn %.1f vbl %.1f\n", frame, (prof_us[PR_BUILD]-snap[PR_BUILD])/1000.0f, (prof_us[PR_AI]-snap[PR_AI])/1000.0f, (prof_us[PR_WORLD]-snap[PR_WORLD])/1000.0f, (prof_us[PR_ENT]-snap[PR_ENT])/1000.0f, (prof_us[PR_CARS]-snap[PR_CARS])/1000.0f, (prof_us[PR_PEDS]-snap[PR_PEDS])/1000.0f, (prof_us[PR_WALK]-snap[PR_WALK])/1000.0f, (prof_us[PR_SPAWN]-snap[PR_SPAWN])/1000.0f, (prof_us[PR_VBL]-snap[PR_VBL])/1000.0f); for (int i = 0; i < PR_N; i++) sum[i] += prof_us[i] - snap[i]; n++; }
      for (int i = 0; i < PR_N; i++) snap[i] = prof_us[i];
      if (frame == (AUTOTEST == 5 ? 179 : 3599) && n) { static const char *nm[PR_N] = {"update","sky","world","build","ent","hud","gpu","vblank","trees","lamps","cars","peds","cam","ai","walk","spawn"}; printf("LATE FRAMES %d ms:", n); for (int i = 0; i < PR_N; i++) printf(" %s %.1f", nm[i], sum[i] / 1000.0f / n); printf("\n"); }
    }
    dt = 1.0f / 30.0f;
#endif
    game_frame(&p, dt);
  }
  sceKernelExitGame(); return 0;
}
