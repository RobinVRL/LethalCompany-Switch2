/* Draw the boot illustration only into a freshly cleared launch-camera
 * background. The game draws over it, including all dialogs. Never create
 * a second EGL surface or take ownership of Unity's context. */
#pragma once
#include "loading.h"
#include "util.h"

static int launch_blue(const GLfloat *v) {
    /* UICamera's serialized #314D79 in gamma or linear color space. */
    return (v[0]>.18f && v[0]<.21f && v[1]>.29f && v[1]<.32f && v[2]>.46f && v[2]<.49f) ||
           (v[0]>.02f && v[0]<.04f && v[1]>.06f && v[1]<.09f && v[2]>.18f && v[2]<.21f);
}

static GLuint launch_texture, launch_read_fbo;
static uint64_t launch_update;
static void launch_screen_release(void) {
    if (launch_read_fbo) glDeleteFramebuffers(1,&launch_read_fbo);
    if (launch_texture) glDeleteTextures(1,&launch_texture);
    launch_read_fbo=launch_texture=0;
    launch_update=0;
}

static int launch_backdrop(const GLfloat *color,uint64_t now,int width,int height) {
    if (!launch_blue(color) || width<1 || height<1) return 0;
    GLint read=0,samples=0;
    glGetIntegerv(GL_SAMPLES,&samples);
    if(samples>0) return 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    if(!launch_texture || now-launch_update>=200) {
        /* Keep the allocation off the Unity render thread's stack.
         * Refresh at most five times per second. */
        static uint32_t pixels[1280*720];
        GLint bound=0,pbo=0,row=0,skip=0,lines=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&pbo);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&row);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&skip);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&lines);
        if(pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        if(row) glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        if(skip) glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        if(lines) glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        loading_scene_pixels(pixels,now);
        int fresh=!launch_texture;
        if(fresh) glGenTextures(1,&launch_texture);
        glBindTexture(GL_TEXTURE_2D,launch_texture);
        if(fresh) {
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1280,720,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1280,720,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        }
        glBindTexture(GL_TEXTURE_2D,(GLuint)bound);
        if(pbo) glBindBuffer(GL_PIXEL_UNPACK_BUFFER,(GLuint)pbo);
        if(row) glPixelStorei(GL_UNPACK_ROW_LENGTH,row);
        if(skip) glPixelStorei(GL_UNPACK_SKIP_PIXELS,skip);
        if(lines) glPixelStorei(GL_UNPACK_SKIP_ROWS,lines);
        launch_update=now;
    }
    if(!launch_read_fbo) {
        glGenFramebuffers(1,&launch_read_fbo);
        if(!launch_read_fbo) return 0;
        glBindFramebuffer(GL_READ_FRAMEBUFFER,launch_read_fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,launch_texture,0);
        if(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);
            launch_screen_release();
            return 0;
        }
        debugLogNote("[scene] launch background active %dx%d\n",width,height);
    } else glBindFramebuffer(GL_READ_FRAMEBUFFER,launch_read_fbo);
    glBlitFramebuffer(0,720,1280,0,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);
    return 1;
}

/* Read a few pixels of the actual presentation target before swap. No
 * frame images or user content are written to disk. Preserve GL pack state. */
static int scene_colors(int w,int h,unsigned char pixels[12]) {
    if(w<4 || h<4) return 0;
    GLint read=0,pbo=0,row=0,skip=0,lines=0,alignment=0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&pbo);
    glGetIntegerv(GL_PACK_ALIGNMENT,&alignment);
    glGetIntegerv(GL_PACK_SKIP_PIXELS,&skip);
    glGetIntegerv(GL_PACK_SKIP_ROWS,&lines);
    glGetIntegerv(GL_PACK_ROW_LENGTH,&row);
    if(read) glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
    if(pbo) glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    if(row) glPixelStorei(GL_PACK_ROW_LENGTH,0);
    if(skip) glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    if(lines) glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(2,h-3,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glReadPixels(w/2,h/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels+4);
    glReadPixels(w/2,h*2/3,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels+8);
    glPixelStorei(GL_PACK_ALIGNMENT,alignment);
    if(row) glPixelStorei(GL_PACK_ROW_LENGTH,row);
    if(skip) glPixelStorei(GL_PACK_SKIP_PIXELS,skip);
    if(lines) glPixelStorei(GL_PACK_SKIP_ROWS,lines);
    if(pbo) glBindBuffer(GL_PIXEL_PACK_BUFFER,(GLuint)pbo);
    if(read) glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);
    return 1;
}
