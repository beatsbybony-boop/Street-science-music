#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include "gfx.h"
#include "game.h"
#include <stdio.h>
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
#ifdef AUTOTEST
  int frame = 0; u64 t0 = sceKernelGetSystemTimeWide();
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
    if (frame == 0) { game_debug_set_time(AUTOTEST == 1 ? 17.7f : 18.4f); if (AUTOTEST == 1) game_debug_teleport(227, 129, 1.57f); if (AUTOTEST == 2) { game_debug_teleport(190, 262, 3.14f); } }
    if (AUTOTEST == 2) { if (frame == 3) game_debug_enter_car(); if (frame > 6) { b = B_CROSS; ly = -1; lx = (frame > 70) ? 0.5f : 0.0f; } }
    if (AUTOTEST == 1 && frame > 10) { ly = -1; b = B_CROSS; }
    if (AUTOTEST == 3 && frame == 5) game_debug_open_trade();
    int endf = AUTOTEST == 3 ? 30 : 160;
    if (frame >= endf) { float secs = (sceKernelGetSystemTimeWide() - t0) / 1000000.0f; printf("AUTOTEST %d done: %d frames in %.2f s (%.1f fps)\n", AUTOTEST, frame, secs, frame / secs); running = 0; }
    frame++;
#endif
    Pad p = { lx, ly, b, b & ~prev }; prev = b;
    u64 now = sceKernelGetSystemTimeWide(); float dt = (now - last) / 1000000.0f; last = now;
#ifdef AUTOTEST
    dt = 1.0f / 30.0f;
#endif
    game_frame(&p, dt);
  }
  sceKernelExitGame(); return 0;
}
