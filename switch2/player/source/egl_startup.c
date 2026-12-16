/* Shared by the standalone graphics test and Unity's EGL imports. */
#include <stdio.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "config.h"
#include "loading.h"
#include "egl_startup.h"
#include "util.h"
#include "android_native_unity.h"

extern void boot_timer_mark(const char *label);
static atomic_bool ready;
static bool have_log;
#define DRIVER_LOG DATA_ROOT "/graphics.log"

void lc_driver_log_begin(void) {
    /* OunceVK writes device-enumeration and Zink failures to stderr. */
    have_log=freopen(DRIVER_LOG,"w",stderr)!=NULL;
    if(have_log) setvbuf(stderr,NULL,_IONBF,0);
    else debugLogNote("[gfx] could not open graphics.log\n");
}

static void log_failure(void) {
    if(!have_log) return;
    fflush(stderr);
    FILE *f=fopen(DRIVER_LOG,"r");
    if(!f) return;
    char line[320];
    for(int i=0;i<12 && fgets(line,sizeof line,f);i++)
        debugLogNote("[driver] %s",line);
    fclose(f);
}

int lc_egl_ready(void) { return atomic_load(&ready); }

static bool handoff(void) {
    loading_stage(BOOT_GRAPHICS);
    int was_visible=loading_visible();
    if(loading_end()!=0) {
        debugLogNote("[gfx] VI2 handoff failed before EGL\n");
        return false;
    }
    if(was_visible) android_native_window();
    return true;
}

EGLDisplay EGLAPIENTRY lc_get_display(EGLNativeDisplayType native) {
    if(!handoff()) return EGL_NO_DISPLAY;
    EGLDisplay d=eglGetDisplay(native);
    debugLogNote("[gfx] eglGetDisplay(%p) -> %p\n",(void *)native,(void *)d);
    if(d==EGL_NO_DISPLAY) log_failure();
    return d;
}

EGLBoolean EGLAPIENTRY lc_initialize(EGLDisplay d,EGLint *major,EGLint *minor) {
    if(!handoff()) return EGL_FALSE;
    boot_timer_mark("EGL initialization entered");
    EGLBoolean ok=eglInitialize(d,major,minor);
    boot_timer_mark(ok ? "EGL initialized" : "EGL initialization failed");
    if(ok) atomic_store(&ready,true);
    else log_failure();
    return ok;
}

EGLint EGLAPIENTRY lc_get_error(void) {
    /* Only consume the thread's error when the caller requests it. */
    EGLint error=eglGetError();
    if(error!=EGL_SUCCESS) debugLogNote("[gfx] eglGetError=0x%x\n",(unsigned)error);
    return error;
}
