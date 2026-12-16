#include "loading_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

enum { W=1280,H=720, PITCH=1296, IW=254, IH=245 };
static uint32_t data[H+2][PITCH], saved[H+2][PITCH], icon[IW*IH];

static void draw(BootPhase phase, unsigned elapsed, unsigned stage) {
    memset(data,0x5f,sizeof data);
    boot_view_draw(data[1],PITCH*4,icon,IW,IH,phase,elapsed,stage);
    for (int y=0;y<H+2;y++)
        for (int x=0;x<PITCH;x++)
            if (y==0 || y==H+1 || x>=W) assert(data[y][x]==0x5f5f5f5f);
            else assert((data[y][x]>>24)==255);
}
static int changed(void) {
    int diff=0;
    for (int y=1;y<=H;y++)
        for (int x=0;x<W;x++) diff+=saved[y][x]!=data[y][x];
    return diff;
}
int main(int argc,char **argv) {
    assert(argc==3);
    FILE *in=fopen(argv[1],"rb");
    assert(in && fread(icon,4,IW*IH,in)==IW*IH);
    fclose(in);
    for(int i=0;i<BOOT_COUNT;i++){
        draw((BootPhase)i,1000,0);
        if(i) assert(changed()>100);
        memcpy(saved,data,sizeof data);
    }
    draw(BOOT_GAME,19000,11000);
    memcpy(saved,data,sizeof data);
    FILE *out=fopen(argv[2],"wb");
    assert(out);
    for(int y=1;y<=H;y++) assert(fwrite(data[y],4,W,out)==W);
    fclose(out);
    draw(BOOT_GAME,19250,11250);
    assert(changed()>10);
    draw(BOOT_GAME,20000,12000);
    assert(changed()>10);
    draw(BOOT_GAME,120000,112000);
    assert(changed()>100);
    draw(BOOT_GAME,UINT32_MAX,UINT32_MAX);
    puts("PASS loading stages, animation, timer, prolonged wait, opaque output and row bounds");
    return 0;
}
