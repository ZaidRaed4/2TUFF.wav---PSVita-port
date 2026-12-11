#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include "app_main.h"
#include "audio.h"
#include "input.h"
#include "plat.h"

#define DATA_DIR "ux0:/data/2TUFFwav/"

unsigned int sceUserMainThreadStackSize = 1024 * 1024;
unsigned int _newlib_heap_size_user = 128 * 1024 * 1024;

_Static_assert(KEY_SELECT == SCE_CTRL_SELECT && KEY_START == SCE_CTRL_START, "pad");
_Static_assert(KEY_UP == SCE_CTRL_UP && KEY_DOWN == SCE_CTRL_DOWN, "pad");
_Static_assert(KEY_LEFT == SCE_CTRL_LEFT && KEY_RIGHT == SCE_CTRL_RIGHT, "pad");
_Static_assert(KEY_LTRIGGER == SCE_CTRL_LTRIGGER && KEY_RTRIGGER == SCE_CTRL_RTRIGGER, "pad");
_Static_assert(KEY_TRIANGLE == SCE_CTRL_TRIANGLE && KEY_CIRCLE == SCE_CTRL_CIRCLE, "pad");
_Static_assert(KEY_CROSS == SCE_CTRL_CROSS && KEY_SQUARE == SCE_CTRL_SQUARE, "pad");

static const char *const MUSIC_ROOTS[] = {
    "ux0:/music",
    "ux0:/data/2TUFFwav/music",
    "ux0:/pspemu/MUSIC",
    "uma0:/music"
};
#define NUM_MUSIC_ROOTS ((int)(sizeof(MUSIC_ROOTS) / sizeof(MUSIC_ROOTS[0])))

int main(void)
{
    plat_mkdir("ux0:/data");
    plat_mkdir("ux0:/data/2TUFFwav");
    plat_mkdir("ux0:/data/2TUFFwav/music");

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);

    if (app_init(DATA_DIR, MUSIC_ROOTS, NUM_MUSIC_ROOTS) < 0) {
        sceKernelExitProcess(1);
        return 1;
    }

    for (;;) {
        SceCtrlData pad = {0};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        if (audio_state() == AUDIO_PLAYING)
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        app_frame(pad.buttons & 0xFFFFu);
    }
}
