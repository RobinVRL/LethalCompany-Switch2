/* Test the real loading.c lifetime with device calls replaced by a trace. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../switch2/player/source/loading.c"
static char events[64];
static size_t count;
static int scenario, locked;
static void mark(char c){ assert(count+1<sizeof events);events[count++]=c; }
static NWindow window;
NWindow *nwindowGetDefault(void){return &window;}
Result nwindowReleaseVi2Layer(NWindow *w){assert(w==&window);mark('R');return scenario==4?1:0;}
void mutexLock(Mutex *m){assert(m && !locked);locked=1;}
void mutexUnlock(Mutex *m){assert(m && locked);locked=0;}
void svcSleepThread(uint64_t t){(void)t;}
int debugLogNote(char *fmt,...){(void)fmt;return 0;}
Result framebufferCreate(Framebuffer *f,NWindow *w,u32 x,u32 y,u32 format,u32 n){
    assert(f && w==&window && x && y && format && n);mark('O');return scenario==1;
}
Result framebufferMakeLinear(Framebuffer *f){assert(f);return scenario==2;}
void framebufferClose(Framebuffer *f){assert(f);mark('C');}
void *framebufferBegin(Framebuffer *f,u32 *pitch){assert(f && pitch);mark('B');return NULL;}
void framebufferEnd(Framebuffer *f){assert(f);}
Result threadCreate(Thread *t,void(*fn)(void*),void *p,void *s,size_t z,int a,int b){
    assert(t && fn && !p && !s && z && a && b);return scenario==3;
}
Result threadStart(Thread *t){assert(t);return 0;}
void threadWaitForExit(Thread *t){assert(t && atomic_load(&stop));mark('W');}
void threadClose(Thread *t){assert(t);mark('T');}
#ifndef TEST_REAL_VIEW
void boot_view_draw(uint32_t *p,unsigned s,const uint32_t *i,unsigned w,unsigned h,
                    BootPhase b,uint64_t e,uint64_t t){
    (void)p;(void)s;(void)i;(void)w;(void)h;(void)b;(void)e;(void)t;
}
#endif
int main(int argc,char **argv){
    assert(argc==2);
    scenario=argv[1][0]-'0';
    loading_begin();
    loading_stage(BOOT_GRAPHICS);
    assert(loading_end()==(scenario==4?1u:0u));
    assert(loading_end()==(scenario==4?1u:0u));
    const char *expected[]={"OBWTBCR","OR","OCR","OBBCR","OBWTBCR"};
    if (strcmp(events,expected[scenario]) || locked || loading_visible()){
        fprintf(stderr,"scenario %d expected %s, saw %s\n",scenario,expected[scenario],events);
        return 1;
    }
    printf("PASS display handoff %d %s\n",scenario,events);
    return 0;
}
