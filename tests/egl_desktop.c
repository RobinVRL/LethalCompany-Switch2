/* Actual EGL entry points on desktop ANGLE. VI2 calls use the handoff trace. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EGL_EGL_PROTOTYPES 0
#define EGL_NO_PLATFORM_SPECIFIC_TYPES 1
#include <EGL/egl.h>
#define GL_GLES_PROTOTYPES 0
#include <GLES3/gl3.h>
#include "glsl_profile.h"
#define TEST_REAL_VIEW 1
#define main test_handoff
#include "handoff.c"
#undef main
#undef RGB
#include "../switch2/player/source/loading_view.c"
static PFNGLBINDBUFFERPROC glBindBuffer;
static PFNGLBINDFRAMEBUFFERPROC glBindFramebuffer;
static PFNGLBINDTEXTUREPROC glBindTexture;
static PFNGLBLITFRAMEBUFFERPROC glBlitFramebuffer;
static PFNGLCHECKFRAMEBUFFERSTATUSPROC glCheckFramebufferStatus;
static PFNGLDELETEFRAMEBUFFERSPROC glDeleteFramebuffers;
static PFNGLDELETETEXTURESPROC glDeleteTextures;
static PFNGLFRAMEBUFFERTEXTURE2DPROC glFramebufferTexture2D;
static PFNGLGENFRAMEBUFFERSPROC glGenFramebuffers;
static PFNGLGENTEXTURESPROC glGenTextures;
static PFNGLGETINTEGERVPROC glGetIntegerv;
static PFNGLPIXELSTOREIPROC glPixelStorei;
static PFNGLREADPIXELSPROC glReadPixels;
static PFNGLTEXIMAGE2DPROC glTexImage2D;
static PFNGLTEXPARAMETERIPROC glTexParameteri;
static PFNGLTEXSUBIMAGE2DPROC glTexSubImage2D;
static void load_scene_api(HMODULE gl){
    glBindBuffer=(PFNGLBINDBUFFERPROC)GetProcAddress(gl,"glBindBuffer");assert(glBindBuffer);
    glBindFramebuffer=(PFNGLBINDFRAMEBUFFERPROC)GetProcAddress(gl,"glBindFramebuffer");assert(glBindFramebuffer);
    glBindTexture=(PFNGLBINDTEXTUREPROC)GetProcAddress(gl,"glBindTexture");assert(glBindTexture);
    glBlitFramebuffer=(PFNGLBLITFRAMEBUFFERPROC)GetProcAddress(gl,"glBlitFramebuffer");assert(glBlitFramebuffer);
    glCheckFramebufferStatus=(PFNGLCHECKFRAMEBUFFERSTATUSPROC)GetProcAddress(gl,"glCheckFramebufferStatus");assert(glCheckFramebufferStatus);
    glDeleteFramebuffers=(PFNGLDELETEFRAMEBUFFERSPROC)GetProcAddress(gl,"glDeleteFramebuffers");assert(glDeleteFramebuffers);
    glDeleteTextures=(PFNGLDELETETEXTURESPROC)GetProcAddress(gl,"glDeleteTextures");assert(glDeleteTextures);
    glFramebufferTexture2D=(PFNGLFRAMEBUFFERTEXTURE2DPROC)GetProcAddress(gl,"glFramebufferTexture2D");assert(glFramebufferTexture2D);
    glGenFramebuffers=(PFNGLGENFRAMEBUFFERSPROC)GetProcAddress(gl,"glGenFramebuffers");assert(glGenFramebuffers);
    glGenTextures=(PFNGLGENTEXTURESPROC)GetProcAddress(gl,"glGenTextures");assert(glGenTextures);
    glGetIntegerv=(PFNGLGETINTEGERVPROC)GetProcAddress(gl,"glGetIntegerv");assert(glGetIntegerv);
    glPixelStorei=(PFNGLPIXELSTOREIPROC)GetProcAddress(gl,"glPixelStorei");assert(glPixelStorei);
    glReadPixels=(PFNGLREADPIXELSPROC)GetProcAddress(gl,"glReadPixels");assert(glReadPixels);
    glTexImage2D=(PFNGLTEXIMAGE2DPROC)GetProcAddress(gl,"glTexImage2D");assert(glTexImage2D);
    glTexParameteri=(PFNGLTEXPARAMETERIPROC)GetProcAddress(gl,"glTexParameteri");assert(glTexParameteri);
    glTexSubImage2D=(PFNGLTEXSUBIMAGE2DPROC)GetProcAddress(gl,"glTexSubImage2D");assert(glTexSubImage2D);
}
#include "../switch2/player/source/scene_screen.h"

static int verify_launch_background(HMODULE gl) {
    load_scene_api(gl);
    const float blue[4]={49.f/255,77.f/255,121.f/255,0};
    const float other[4]={.5f,.3f,.1f,1};
    assert(!launch_backdrop(other,2000,64,64));
    glPixelStorei(GL_UNPACK_ROW_LENGTH,37);
    glPixelStorei(GL_PACK_SKIP_ROWS,1);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,3);
    assert(launch_backdrop(blue,9000,64,64));
    assert(launch_backdrop(blue,9010,64,64));
    assert(launch_backdrop(blue,9900,64,64));
    unsigned char rgba[12]={0};
    assert(scene_colors(64,64,rgba));
    GLint v=0;
    glGetIntegerv(GL_UNPACK_ROW_LENGTH,&v);assert(v==37);
    glGetIntegerv(GL_PACK_SKIP_ROWS,&v);assert(v==1);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&v);assert(v==3);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&v);assert(!v);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&v);assert(!v);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    launch_screen_release();
    if(rgba[0]!=10 || rgba[1]!=8 || rgba[2]!=12 || rgba[4]<23 || rgba[4]>40 || rgba[8]<23) {
        printf("Unexpected backdrop corner %u %u %u center=%u top=%u\n",rgba[0],rgba[1],rgba[2],rgba[4],rgba[8]);
        return 0;
    }
    puts("PASS blue camera replacement, non-blue passthrough, pixel readback and GL state restoration");
    return 1;
}

#define DATA_ROOT "build/tests"
static PFNEGLGETDISPLAYPROC nativeDisplay;
static PFNEGLINITIALIZEPROC eglInitialize;
static PFNEGLGETERRORPROC eglGetError;
static EGLDisplay EGLAPIENTRY eglGetDisplay(EGLNativeDisplayType d) {
    assert(!strcmp(events,"OBWTBCRG"));
    mark('D');
    return nativeDisplay(d);
}
#include "../switch2/player/source/egl_startup.c"
ANativeWindow *android_native_window(void){
    assert(!loading_visible());
    mark('G');
    return (ANativeWindow*)&window;
}
void boot_timer_mark(const char *msg){puts(msg);}
#define LOAD(name,T,lib) T name=(T)GetProcAddress(lib,#name);assert(name)
static int check_material_pixels(HMODULE gl,GLuint prog,const char *name) {
    const int mesh=!strcmp(name,"Surface") || !strcmp(name,"Unlit");
    LOAD(glClearColor,PFNGLCLEARCOLORPROC,gl);
    LOAD(glClear,PFNGLCLEARPROC,gl);
    LOAD(glUniform1f,PFNGLUNIFORM1FPROC,gl);
    LOAD(glUniform3f,PFNGLUNIFORM3FPROC,gl);
    LOAD(glEnable,PFNGLENABLEPROC,gl);
    LOAD(glDisable,PFNGLDISABLEPROC,gl);
    LOAD(glBlendFunc,PFNGLBLENDFUNCPROC,gl);
    LOAD(glUseProgram,PFNGLUSEPROGRAMPROC,gl);
    LOAD(glGetUniformLocation,PFNGLGETUNIFORMLOCATIONPROC,gl);
    LOAD(glGetAttribLocation,PFNGLGETATTRIBLOCATIONPROC,gl);
    LOAD(glGenBuffers,PFNGLGENBUFFERSPROC,gl);
    LOAD(glDeleteBuffers,PFNGLDELETEBUFFERSPROC,gl);
    LOAD(glBufferData,PFNGLBUFFERDATAPROC,gl);
    LOAD(glEnableVertexAttribArray,PFNGLENABLEVERTEXATTRIBARRAYPROC,gl);
    LOAD(glDisableVertexAttribArray,PFNGLDISABLEVERTEXATTRIBARRAYPROC,gl);
    LOAD(glVertexAttribPointer,PFNGLVERTEXATTRIBPOINTERPROC,gl);
    LOAD(glVertexAttrib4f,PFNGLVERTEXATTRIB4FPROC,gl);
    LOAD(glUniform4fv,PFNGLUNIFORM4FVPROC,gl);
    LOAD(glDrawArrays,PFNGLDRAWARRAYSPROC,gl);
    LOAD(glGetError,PFNGLGETERRORPROC,gl);
    const GLfloat transform[]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, tint[]={1,1,1,1};
    const GLfloat quad[]={-1,-1,1,-1,-1,1,1,1};
    const GLubyte texel[]={255,103,45,255};
    GLuint tex=0,buf=0;
    glUseProgram(prog);
    glUniform4fv(glGetUniformLocation(prog,"hlslcc_mtx4x4unity_ObjectToWorld[0]"),4,transform);
    glUniform4fv(glGetUniformLocation(prog,"hlslcc_mtx4x4unity_MatrixVP[0]"),4,transform);
    glUniform4fv(glGetUniformLocation(prog,"_Color"),1,tint);
    glGenTextures(1,&tex);
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,texel);
    GLint pos=glGetAttribLocation(prog,"in_POSITION0"),col=glGetAttribLocation(prog,"in_COLOR0");
    if (pos<0) return 0;
    GLint normal=glGetAttribLocation(prog,"in_NORMAL0");
    if(normal>=0) glVertexAttrib4f((GLuint)normal,0,0,1,0);
    glUniform4fv(glGetUniformLocation(prog,"hlslcc_mtx4x4unity_WorldToObject[0]"),4,transform);
    if(col>=0)
    glVertexAttrib4f((GLuint)col,1,1,1,1);
    glGenBuffers(1,&buf);
    glBindBuffer(GL_ARRAY_BUFFER,buf);
    glBufferData(GL_ARRAY_BUFFER,sizeof quad,quad,GL_STATIC_DRAW);
    glVertexAttribPointer((GLuint)pos,2,GL_FLOAT,GL_FALSE,0,NULL);
    glEnableVertexAttribArray((GLuint)pos);
    GLubyte pixels[12]={0};
    int ok=1;
    if(mesh) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        const float alpha[]={0.f,0.27f,0.5f,0.f};
        for(int j=0;j<4;j++) {
            GLfloat black[]={0,0,0,alpha[j]};
            GLubyte gray[]={255,255,255,j==2?128:255};
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,gray);
            glUniform1f(glGetUniformLocation(prog,"_SurfaceType"),j==3?0.f:1.f);
            glUniform4fv(glGetUniformLocation(prog,"_Color"),1,black);
            glUniform4fv(glGetUniformLocation(prog,"_BaseColor"),1,black);
            glClearColor(1,0.5f,0,1);
            glClear(GL_COLOR_BUFFER_BIT);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
            scene_colors(64,64,pixels);
            const int expected[]={255,186,191,0};
            printf("%s layer %d remaining red=%u expected=%d\n",name,j,pixels[4],expected[j]);
            if(abs((int)pixels[4]-expected[j])>2) ok=0;
        }
        // Unit optical thickness is 1-exp(-1), or 161 in an 8-bit target.
        // The opaque test just above leaves a black surface in the quad.
        GLint eye=glGetUniformLocation(prog,"_WorldSpaceCameraPos");
        GLint haze=glGetUniformLocation(prog,"_LCHaze");
        GLint box=glGetUniformLocation(prog,"_LCBox0");
        GLint dst=glGetUniformLocation(prog,"_DstBlend");
        if (haze<0 || box<0 || eye<0 || dst<0) return 0;
        glUniform4fv(glGetUniformLocation(prog,"_LCHeight"),1,(GLfloat[]){0,0,1.5f,0});
        glUniform4fv(glGetUniformLocation(prog,"_LCSize0"),1,(GLfloat[]){3,3,5,0});
        glUniform4fv(glGetUniformLocation(prog,"_LCTint0"),1,(GLfloat[]){0,1,0,0});
        for(int k=0;k<6;k++) {
            glUniform3f(eye,0,0,k==0?.5f:41.5f);
            glUniform4fv(haze,1,(GLfloat[]){1,0,0,k<2?.025f:.000001f});
            glUniform4fv(box,1,(GLfloat[]){k==3?9.f:0,0,-18,k<2?0:.1f});
            glUniform1f(dst,k==4?1.f:0.f);
            glUniform1f(glGetUniformLocation(prog,"_SurfaceType"),k==5?1.f:0.f);
            glClearColor(0,0,0,1);
            glClear(GL_COLOR_BUFFER_BIT);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
            scene_colors(64,64,pixels);
            printf("%s fog %d RGB=%u,%u,%u\n",name,k,pixels[4],pixels[5],pixels[6]);
            if(abs(pixels[4]-(k==1?161:0))>3 || abs(pixels[5]-(k==2?161:0))>3 || pixels[6]>2) ok=0;
        }
        glBlendFunc(GL_ONE,GL_ONE);
        const GLfloat light[]={.25f,.5f,1,0};
        glUniform1f(glGetUniformLocation(prog,"_SurfaceType"),1.f);
        glUniform4fv(glGetUniformLocation(prog,"_Color"),1,light);
        glUniform4fv(glGetUniformLocation(prog,"_EmissiveColor"),1,light);
        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        scene_colors(64,64,pixels);
        if(pixels[4] || pixels[5] || pixels[6]) ok=0;
        if(ok) puts("PASS additive layer with zero opacity adds no light");
        glDisable(GL_BLEND);
    } else {
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        scene_colors(64,64,pixels);
        printf("Staged %s rendered RGB %u %u %u\n",name,pixels[4],pixels[5],pixels[6]);
        ok=!memcmp(texel,pixels+4,4);
        if(!strcmp(name,"Overlay")) {
            const GLubyte transparent[]={23,112,245,0};
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,transparent);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
            glDisable(GL_BLEND);
            scene_colors(64,64,pixels);
            ok=ok && !memcmp(texel,pixels+4,3);
            if(ok) puts("PASS zero-alpha menu overlay preserves background");
        }
    }
    glDisableVertexAttribArray((GLuint)pos);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    glDeleteBuffers(1,&buf);
    glDeleteTextures(1,&tex);
    glUseProgram(0);
    return !glGetError() && ok;
}
static int check_programs(HMODULE gl) {
    LOAD(glCreateShader,PFNGLCREATESHADERPROC,gl);
    LOAD(glShaderSource,PFNGLSHADERSOURCEPROC,gl);
    LOAD(glCompileShader,PFNGLCOMPILESHADERPROC,gl);
    LOAD(glGetShaderiv,PFNGLGETSHADERIVPROC,gl);
    LOAD(glGetShaderInfoLog,PFNGLGETSHADERINFOLOGPROC,gl);
    LOAD(glCreateProgram,PFNGLCREATEPROGRAMPROC,gl);
    LOAD(glAttachShader,PFNGLATTACHSHADERPROC,gl);
    LOAD(glLinkProgram,PFNGLLINKPROGRAMPROC,gl);
    LOAD(glGetProgramiv,PFNGLGETPROGRAMIVPROC,gl);
    LOAD(glGetProgramInfoLog,PFNGLGETPROGRAMINFOLOGPROC,gl);
    LOAD(glDeleteShader,PFNGLDELETESHADERPROC,gl);
    LOAD(glDeleteProgram,PFNGLDELETEPROGRAMPROC,gl);
    const char *const names[]={"Surface","Overlay","Font","Unlit","Copy"};
    for(int i=0;i<5;i++){
        GLuint prog=glCreateProgram();
        GLint ok=0;
        char reason[2048]={0};
        for(int stage=0;stage<2;stage++){
            char path[128],source[32768];
            snprintf(path,sizeof path,"build/tests/%s.%s",names[i],stage?"frag":"vert");
            FILE *file=fopen(path,"rb");
            if(!file) return 0;
            size_t len=fread(source,1,sizeof source-1,file);
            fclose(file);
            if(len==0 || len>=sizeof source-1) return 0;
            source[len]=0;
            if(!lc_gles300_profile(source)) return 0;
            const char *p=source;
            GLuint shader=glCreateShader(stage?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);
            glShaderSource(shader,1,&p,NULL);
            glCompileShader(shader);
            glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok){
                glGetShaderInfoLog(shader,sizeof reason,NULL,reason);
                fprintf(stderr,"%s failed %s\n",path,reason);
                return 0;
            }
            glAttachShader(prog,shader);
            glDeleteShader(shader);
        }
        glLinkProgram(prog);
        glGetProgramiv(prog,GL_LINK_STATUS,&ok);
        if(!ok){
            glGetProgramInfoLog(prog,sizeof reason,NULL,reason);
            fprintf(stderr,"%s link failed %s\n",names[i],reason);
            return 0;
        }
        if(i!=2 && !check_material_pixels(gl,prog,names[i])) return 0;
        glDeleteProgram(prog);
        printf("PASS %s compiled and linked\n",names[i]);
    }
    return 1;
}
int wmain(int argc,wchar_t **argv){
    setvbuf(stdout,NULL,_IONBF,0);
    assert(argc==3 || argc==4);
    int pbuffer=argc==4;
    HMODULE gl=LoadLibraryExW(argv[1],NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE egl=LoadLibraryExW(argv[2],NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!egl || !gl) {fprintf(stderr,"ANGLE load failed %lu\n",GetLastError());return 1;}
    nativeDisplay=(PFNEGLGETDISPLAYPROC)GetProcAddress(egl,"eglGetDisplay");
    eglInitialize=(PFNEGLINITIALIZEPROC)GetProcAddress(egl,"eglInitialize");
    eglGetError=(PFNEGLGETERRORPROC)GetProcAddress(egl,"eglGetError");
    assert(nativeDisplay && eglInitialize && eglGetError);
    LOAD(eglChooseConfig,PFNEGLCHOOSECONFIGPROC,egl);
    LOAD(eglGetConfigAttrib,PFNEGLGETCONFIGATTRIBPROC,egl);
    LOAD(eglSwapBuffers,PFNEGLSWAPBUFFERSPROC,egl);
    LOAD(eglCreatePbufferSurface,PFNEGLCREATEPBUFFERSURFACEPROC,egl);
    LOAD(eglCreateWindowSurface,PFNEGLCREATEWINDOWSURFACEPROC,egl);
    LOAD(eglCreateContext,PFNEGLCREATECONTEXTPROC,egl);
    LOAD(eglMakeCurrent,PFNEGLMAKECURRENTPROC,egl);
    LOAD(eglDestroyContext,PFNEGLDESTROYCONTEXTPROC,egl);
    LOAD(eglDestroySurface,PFNEGLDESTROYSURFACEPROC,egl);
    LOAD(eglTerminate,PFNEGLTERMINATEPROC,egl);
    typedef void (APIENTRY *ClearColor)(float,float,float,float);
    typedef void (APIENTRY *Clear)(unsigned);
    typedef void (APIENTRY *ReadPixels)(int,int,int,int,unsigned,unsigned,void*);
    typedef const char* (APIENTRY *GetString)(unsigned);
    typedef unsigned (APIENTRY *GetError)(void);
    typedef void (APIENTRY *Finish)(void);
    typedef void (APIENTRY *GetInt)(unsigned,int *);
    typedef void (APIENTRY *Gen)(int,unsigned *);
    typedef void (APIENTRY *Bind)(unsigned,unsigned);
    typedef void (APIENTRY *Storage)(unsigned,unsigned,int,int);
    typedef void (APIENTRY *Attach)(unsigned,unsigned,unsigned,unsigned);
    typedef unsigned (APIENTRY *Check)(unsigned);
    LOAD(glGenFramebuffers,Gen,gl);
    LOAD(glGenRenderbuffers,Gen,gl);
    LOAD(glBindFramebuffer,Bind,gl);
    LOAD(glBindRenderbuffer,Bind,gl);
    LOAD(glRenderbufferStorage,Storage,gl);
    LOAD(glFramebufferRenderbuffer,Attach,gl);
    LOAD(glCheckFramebufferStatus,Check,gl);
    LOAD(glFinish,Finish,gl);
    LOAD(glGetIntegerv,GetInt,gl);
    LOAD(glGetError,GetError,gl);
    LOAD(glClearColor,ClearColor,gl);
    LOAD(glClear,Clear,gl);
    LOAD(glReadPixels,ReadPixels,gl);
    LOAD(glGetString,GetString,gl);
    loading_begin();
    EGLDisplay d=lc_get_display(EGL_DEFAULT_DISPLAY);
    EGLint major=0,minor=0;
    if (!lc_initialize(d,&major,&minor)) {printf("EGL failure 0x%x\n",lc_get_error());return 2;}
    assert(lc_egl_ready());
    EGLint fmt[]={EGL_SURFACE_TYPE,pbuffer?EGL_PBUFFER_BIT:EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
                  EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig cfg;
    EGLint n=0;
    assert(eglChooseConfig(d,fmt,&cfg,1,&n)&&n);
    EGLint samples=0;
    eglGetConfigAttrib(d,cfg,EGL_SAMPLES,&samples);
    printf("Samples %d\n",samples);
    EGLint size[]={EGL_WIDTH,64,EGL_HEIGHT,64,EGL_NONE};
    HWND hwnd=NULL;
    if(!pbuffer) hwnd=CreateWindowExW(0,L"STATIC",L"Startup test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleW(NULL),NULL);
    assert(hwnd || pbuffer);
    EGLSurface s=pbuffer?eglCreatePbufferSurface(d,cfg,size):eglCreateWindowSurface(d,cfg,hwnd,NULL);
    EGLint opts[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,opts);
    assert(ctx&&s&&eglMakeCurrent(d,s,s,ctx));
    load_scene_api(gl);
    if(!check_programs(gl)) return 7;
    if(!pbuffer && (!verify_launch_background(gl) || glGetError())) return 8;
    int view[4]={0};
    glGetIntegerv(0x0ba2,view);
    printf("viewport %d x %d\n",view[2],view[3]);
    unsigned fb=0,rb=0;
    int failures=0;
    for(int offscreen=0;offscreen<=1;offscreen++) {
    if(offscreen){
        glGenFramebuffers(1,&fb);
        glGenRenderbuffers(1,&rb);
        glBindFramebuffer(0x8d40,fb);
        glBindRenderbuffer(0x8d41,rb);
        glRenderbufferStorage(0x8d41,0x8058,64,64);
        glFramebufferRenderbuffer(0x8d40,0x8ce0,0x8d41,rb);
    }
    printf("%s status 0x%x\n",offscreen?"RGBA8 target":pbuffer?"Pbuffer":"Window",glCheckFramebufferStatus(0x8d40));
    if(!offscreen){
        glClearColor(0.2f,0.7f,0.6f,1);
        glClear(0x4000);
        if (!eglSwapBuffers(d,s)) return 6;
    }
    glClearColor(0.9f,0.3f,0.1f,1);
    glClear(0x4000);
    glFinish();
    if (glGetError()!=0) return 4;
    unsigned char pixels[64*64*4];
    memset(pixels,0x55,sizeof pixels);
    glReadPixels(0,0,64,64,0x1908,0x1401,pixels);
    if (glGetError()!=0) return 5;
    unsigned char *pixel=pixels+(32*64+32)*4;
    printf("EGL %d.%d, %s / %s, RGBA %u %u %u %u\n",major,minor,glGetString(0x1f02),glGetString(0x1f01),pixel[0],pixel[1],pixel[2],pixel[3]);
    if(!(pixel[0]>225 && pixel[0]<235 && pixel[1]>72 && pixel[1]<82 && pixel[2]>21 && pixel[2]<30)) failures++;
    }
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,ctx);
    eglDestroySurface(d,s);
    eglTerminate(d);
    if(hwnd) DestroyWindow(hwnd);
    if(failures) return 3;
    puts("PASS ordered handoff, EGL, GLES3 and pixel readback");
    return 0;
}
