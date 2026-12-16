#pragma once
#include <EGL/egl.h>

void lc_driver_log_begin(void);
int lc_egl_ready(void);
EGLDisplay EGLAPIENTRY lc_get_display(EGLNativeDisplayType native);
EGLBoolean EGLAPIENTRY lc_initialize(EGLDisplay display,EGLint *major,EGLint *minor);
EGLint EGLAPIENTRY lc_get_error(void);
