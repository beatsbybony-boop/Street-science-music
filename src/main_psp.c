#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include "gfx.h"
#include "game.h"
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
  unsigned prev = 0; u64 last = sceKernelGetSystemTimeWide(); SceCtrlData pad;
  while (running) {
    sceCtrlPeekBufferPositive(&pad, 1); unsigned b = 0;
    if (pad.Buttons & PSP_CTRL_CROSS) b |= B_CROSS; if (pad.Buttons & PSP_CTRL_CIRCLE) b |= B_CIRCLE; if (pad.Buttons & PSP_CTRL_SQUARE) b |= B_SQUARE; if (pad.Buttons & PSP_CTRL_TRIANGLE) b |= B_TRI;
    if (pad.Buttons & PSP_CTRL_LTRIGGER) b |= B_L; if (pad.Buttons & PSP_CTRL_RTRIGGER) b |= B_R; if (pad.Buttons & PSP_CTRL_START) b |= B_START; if (pad.Buttons & PSP_CTRL_SELECT) b |= B_SELECT;
    if (pad.Buttons & PSP_CTRL_UP) b |= B_UP; if (pad.Buttons & PSP_CTRL_DOWN) b |= B_DOWN; if (pad.Buttons & PSP_CTRL_LEFT) b |= B_LEFT; if (pad.Buttons & PSP_CTRL_RIGHT) b |= B_RIGHT;
    float lx = ((int)pad.Lx - 128) / 128.0f, ly = ((int)pad.Ly - 128) / 128.0f; if (lx > -0.18f && lx < 0.18f) lx = 0; if (ly > -0.18f && ly < 0.18f) ly = 0;
    Pad p = { lx, ly, b, b & ~prev }; prev = b;
    u64 now = sceKernelGetSystemTimeWide(); float dt = (now - last) / 1000000.0f; last = now;
    game_frame(&p, dt);
  }
  sceKernelExitGame(); return 0;
}
