/* Retire the CPU framebuffer and its VI2/GPU session before opening EGL. */
#include <switch.h>
#include <png.h>
#include <stdatomic.h>
#include "loading.h"
#include "loading_icon.h"
#include "util.h"

static Framebuffer fb;
static Thread painter;
static Mutex transition;
static atomic_bool visible, stop;
static atomic_int phase;
static bool has_thread;
static Result release_result;
static uint64_t start_tick;
static uint32_t icon[288*270];
static unsigned icon_w,icon_h;
static int previous=-1;
static uint64_t changed_at;

uint64_t loading_elapsed(void) {
    return armTicksToNs(armGetSystemTick()-start_tick)/1000000ull;
}
int loading_visible(void) { return atomic_load(&visible); }

/* framebufferClose retires images. nwindowReleaseVi2Layer also closes the
 * CPU window's client and its GPU session. Both steps precede EGL startup. */
static void release_layer(void) {
    release_result=nwindowReleaseVi2Layer(nwindowGetDefault());
    debugLogNote("[loader] VI2 layer release rc=0x%x\n",release_result);
}

static void paint(void) {
    int current=atomic_load(&phase);
    uint64_t ms=loading_elapsed();
    if(current!=previous) { changed_at=ms; previous=current; }
    u32 pitch=0;
    uint32_t *rgba=framebufferBegin(&fb,&pitch);
    if(!rgba) return;
    boot_view_draw(rgba,pitch,icon,icon_w,icon_h,(BootPhase)current,ms,ms-changed_at);
    framebufferEnd(&fb);
}
static void animate(void *unused) {
    (void)unused;
    while(!atomic_load(&stop)){
        svcSleepThread(100000000ull);
        if(!atomic_load(&stop)) paint();
    }
}

void loading_begin(void) {
    start_tick=armGetSystemTick();
    png_image png={.version=PNG_IMAGE_VERSION};
    if(png_image_begin_read_from_memory(&png,loading_png,sizeof loading_png)) {
        png.format=PNG_FORMAT_RGBA;
        if(png.width<=288 && png.height<=270 &&
           png_image_finish_read(&png,NULL,icon,0,NULL)){
            icon_w=png.width; icon_h=png.height;
        }
    }
    png_image_free(&png);
    Result rc=framebufferCreate(&fb,nwindowGetDefault(),1280,720,PIXEL_FORMAT_RGBA_8888,2);
    if(R_FAILED(rc)) {
        debugLogNote("[loader] framebuffer unavailable rc=%x\n",rc);
        release_layer();
        return;
    }
    rc=framebufferMakeLinear(&fb);
    if(R_FAILED(rc)){
        framebufferClose(&fb);
        release_layer();
        debugLogNote("[loader] linear framebuffer unavailable rc=%x\n",rc);
        return;
    }
    atomic_store(&visible,true);
    paint();
    rc=threadCreate(&painter,animate,NULL,NULL,0x10000,0x30,-2);
    if(R_SUCCEEDED(rc)){
        rc=threadStart(&painter);
        has_thread=R_SUCCEEDED(rc);
        if(!has_thread) threadClose(&painter);
    }
    debugLogNote("[loader] 1280x720 icon=%ux%u animation=%s rc=%x\n",
                 icon_w,icon_h,has_thread?"on":"off",rc);
}

void loading_stage(BootPhase next) {
    mutexLock(&transition);
    if((int)next>atomic_load(&phase) && next<BOOT_COUNT) {
        atomic_store(&phase,next);
        if(loading_visible() && !has_thread) paint();
    }
    mutexUnlock(&transition);
}

uint32_t loading_end(void) {
    mutexLock(&transition);
    if(loading_visible()) {
        atomic_store(&stop,true);
        if(has_thread) {
            threadWaitForExit(&painter);
            threadClose(&painter);
        }
        /* A fast transition can fall between animation ticks. */
        if(previous!=BOOT_GRAPHICS && atomic_load(&phase)==BOOT_GRAPHICS) paint();
        framebufferClose(&fb);
        release_layer();
        atomic_store(&visible,false);
        debugLogNote("[loader] display released at %llu ms\n",(unsigned long long)loading_elapsed());
    }
    mutexUnlock(&transition);
    return release_result;
}

void loading_scene_pixels(uint32_t *pixels,uint64_t elapsed) {
    boot_view_draw(pixels,1280*4,icon,icon_w,icon_h,BOOT_MENU,elapsed,0);
}
