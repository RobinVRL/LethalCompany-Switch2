#include "loading_view.h"
#include <stdio.h>

#define RGB(r,g,b) (0xff000000u | ((uint32_t)(b)<<16) | ((uint32_t)(g)<<8) | (r))
typedef struct { uint32_t *p; unsigned pitch; } Surface;
static const uint32_t orange=RGB(255,103,45), cream=RGB(255,219,189),
                      rust=RGB(111,45,38), dim=RGB(198,115,89);
static const uint8_t glyphs[][7]={
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},{0,4,4,0,4,4,0},{1,1,2,4,8,16,16},
    {0,0,0,31,0,0,0},{0,0,0,0,0,0,0}
};

static void rect(Surface s,int x,int y,int w,int h,uint32_t color) {
    for(int row=y;row<y+h;row++){
        uint32_t *dst=s.p+row*s.pitch+x;
        for(int col=0;col<w;col++) dst[col]=color;
    }
}
static void label(Surface s,int x,int y,const char *str,int scale,uint32_t color) {
    for(;*str;++str,x+=scale*6) {
        int c=*str;
        int n=(c>='A' && c<='Z') ? c-'A' :
              (c>='0' && c<='9') ? c-'0'+26 :
              c==':' ? 36 : c=='/' ? 37 : c=='-' ? 38 : 39;
        for(int row=0;row<7;row++)
            for(int col=0;col<5;col++)
                if(glyphs[n][row]&(16>>col))
                    rect(s,x+col*scale,y+row*scale,scale,scale,color);
    }
}
static void cross(Surface s,int x,int y) {
    rect(s,x-7,y-1,16,2,rust);
    rect(s,x-1,y-7,2,16,rust);
}
static void backdrop(Surface s) {
    for (int y=0;y<720;y++){
        uint32_t *row=s.p+y*s.pitch;
        for(int x=0;x<1280;x++){
            int dx=x-640,dy=y-295;
            int glow=23-(dx*dx+dy*dy)/11000;
            if(glow<0) glow=0;
            int grid=(x%64==0 || (y+24)%64==0)?3:0;
            row[x]=RGB(10+glow+grid,8+glow/5+grid/2,12+glow/5+grid/2);
        }
    }
    cross(s,64,40); cross(s,1216,40); cross(s,64,680); cross(s,1216,680);
    for(int side=0;side<2;side++) {
        int edge=side?1216:64;
        for(int i=-5;i<=5;i++) {
            int len=(i%5==0)?16:7;
            rect(s,side?edge-len:edge,360+12*i,len,2,rust);
        }
    }
}

void boot_view_draw(uint32_t *pixels, unsigned stride, const uint32_t *icon,
                    unsigned width, unsigned height, BootPhase phase, uint64_t elapsed, uint64_t in_stage) {
    static const char *const stages[BOOT_COUNT]={
        "VERIFYING FILES","LOADING LIBRARIES","STARTING UNITY","LOADING GAME DATA","STARTING GRAPHICS","LOADING LAN MENU"
    };
    if(!pixels || stride<1280*4 || (stride%4) || (unsigned)phase>=BOOT_COUNT) return;
    Surface s={pixels,stride/4};
    backdrop(s);
    if (icon && width && height && width<=288 && height<=270) {
        for(unsigned y=0;y<height;y++){
            uint32_t *row=s.p+(230-height/2+y)*s.pitch+640-width/2;
            for(unsigned x=0;x<width;x++) {
                uint32_t px=icon[y*width+x];
                if(px>>24) row[x]=px|0xff000000u;
            }
        }
    }
    label(s,352,394,"LETHAL COMPANY",7,RGB(102,27,27));
    label(s,349,390,"LETHAL COMPANY",7,orange);
    char clock[12];
    unsigned t=(unsigned)(elapsed/1000%60000);
    snprintf(clock,sizeof clock,"%02u:%02u",t/60,t%60);
    label(s,349,504,stages[phase],3,cream);
    label(s,t>=6000?826:844,504,clock,3,dim);
    /* Discrete milestones. The moving light only indicates activity. */
    for(unsigned i=0;i<BOOT_COUNT;i++){
        int x=350+i*98;
        rect(s,x,548,90,10,i<(unsigned)phase?orange:RGB(74,34,35));
        if(i==(unsigned)phase) {
            rect(s,x,548,90,10,RGB(147,55,35));
            unsigned wave=(elapsed/40)%130;
            rect(s,x+(wave<=65?wave:130-wave),548,25,10,cream);
        }
    }
    if(in_stage>=30000) {
        char info[56];
        unsigned secs=(unsigned)(in_stage/1000%1000000);
        snprintf(info,sizeof info,"WAITING %u S / SEE DEBUG LOG",secs);
        label(s,350,586,info,2,dim);
    }
}
