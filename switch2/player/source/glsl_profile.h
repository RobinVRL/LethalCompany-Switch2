#pragma once
#include <string.h>

/* Unity's packed GLES stages include a profile-dependent macro. The ES
 * 3.00 compiler cannot accept explicit locations for ordinary uniforms.
 * Keep the 3.10/3.20 paths and already-specialized stages unchanged. */
static inline int lc_gles300_profile(char *source) {
    const char key[]="#define UNITY_SUPPORTS_UNIFORM_LOCATION 1";
    const char *version=strstr(source,"#version");
    if(!version || strncmp(version,"#version 300 es",15)!=0) return 0;
    if(strstr(source,"GL_EXT_explicit_uniform_location")) return 0;
    char *macro=strstr(source,key);
    if(!macro) return 0;
    char *last=macro+sizeof key-2;
    if(last[1] && last[1]!='\n' && last[1]!='\r') return 0;
    *last='0';
    return 1;
}
