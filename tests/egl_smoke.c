/* Standalone graphics check. No game modules, loader service or game code. */
#include <switch.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "loading.h"
#include "util.h"
#include "android_native_unity.h"
#include "egl_startup.h"

#define DIR "sdmc:/switch/LethalCompany/"
static FILE *report;
void boot_timer_mark(const char *label) { debugLogNote("[probe] %s\n",label); }
ANativeWindow *android_native_window(void) {
    return (ANativeWindow *)nwindowGetDefault();
}
int debugLogNote(char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(report, fmt, ap);
    va_end(ap);
    fflush(report);
    fsync(fileno(report));
    return n;
}

static int failed(const char *operation) {
    debugLogNote("FAIL %s EGL error=0x%x\n",operation,lc_get_error());
    loading_end();
    return 1;
}

int main(void) {
    report = fopen(DIR "egl-smoke.log","w");
    if (!report) return 2;
    int with_loader = access(DIR "test-loader", F_OK)==0;
    debugLogNote("EGL smoke loader=%d\n",with_loader);
    lc_driver_log_begin();
    setenv("EGL_LOG_LEVEL","debug",1);
    if (with_loader) {
        loading_begin();
        if (!loading_visible()) return failed("software loader");
        loading_stage(BOOT_GRAPHICS);
        svcSleepThread(200000000);
    }
    EGLDisplay d=lc_get_display(EGL_DEFAULT_DISPLAY);
    if (d==EGL_NO_DISPLAY) return failed("eglGetDisplay");
    debugLogNote("display=%p\n",d);
    EGLint major,minor;
    if(!lc_initialize(d,&major,&minor)) return failed("eglInitialize");
    debugLogNote("EGL %d.%d initialized\n",major,minor);
    if(!eglBindAPI(EGL_OPENGL_ES_API)) return failed("eglBindAPI");
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
                    EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    EGLConfig c;
    EGLint count=0;
    if (!eglChooseConfig(d,attrs,&c,1,&count) || !count) return failed("eglChooseConfig");
    debugLogNote("config ready\n");
    loading_end();
    EGLSurface s=eglCreateWindowSurface(d,c,(EGLNativeWindowType)nwindowGetDefault(),NULL);
    if(s==EGL_NO_SURFACE) return failed("eglCreateWindowSurface");
    EGLint context_attrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,c,EGL_NO_CONTEXT,context_attrs);
    if(ctx==EGL_NO_CONTEXT) return failed("eglCreateContext");
    if(!eglMakeCurrent(d,s,s,ctx)) return failed("eglMakeCurrent");
    debugLogNote("GL %s / %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    glClearColor(0.9f,0.3f,0.1f,1);
    glClear(GL_COLOR_BUFFER_BIT);
    unsigned char pixel[4]={0};
    glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    debugLogNote("readback %u %u %u %u\n",pixel[0],pixel[1],pixel[2],pixel[3]);
    if (glGetError()!=GL_NO_ERROR || pixel[0]<195 || pixel[1]<55 || pixel[1]>105 || pixel[2]>45)
        return failed("readback");
    if(!eglSwapBuffers(d,s)) return failed("eglSwapBuffers");
    debugLogNote("PASS EGL GLES3 readback and swap\n");
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,ctx);
    eglDestroySurface(d,s);
    eglTerminate(d);
    fclose(report);
    return 0;
}
