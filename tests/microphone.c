#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef uint32_t Result;
typedef uint32_t u32;
typedef struct AudioInBuffer {
    struct AudioInBuffer *next;
    void *buffer;
    uint64_t buffer_size, data_size, data_offset;
} AudioInBuffer;
#define R_FAILED(rc) ((rc)!=0)
#define PcmFormat_Int16 2
#define AppletFocusState_InFocus 1
#define debugPrintf(...) do { if(0) printf(__VA_ARGS__); } while(0)
static int focus=1, fail, opens, starts, closes, stops, queued, ready, channels=2;
static AudioInBuffer *pending[8];
static int appletGetFocusState(void) { return focus; }
static Result audinInitialize(void){ opens++; return fail==1; }
static void audinExit(void){ closes++; queued=0; }
static int audinGetPcmFormat(void){ return PcmFormat_Int16; }
static u32 audinGetSampleRate(void){ return 48000; }
static u32 audinGetChannelCount(void){ return channels; }
static Result audinStartAudioIn(void){ starts++; return fail==2; }
static Result audinStopAudioIn(void){ stops++; return 0; }
static Result audinAppendAudioInBuffer(AudioInBuffer *p){
    assert(!((uintptr_t)p->buffer&4095) && p->buffer_size==4096);
    assert(p->data_size && p->data_size<=4096 && queued<8);
    pending[queued++]=p;
    return fail==3;
}
static Result audinGetReleasedAudioInBuffer(AudioInBuffer **p,u32 *n){
    *p=NULL; *n=0;
    if(fail==4) return 9;
    if(ready>0 && queued){
        *p=pending[0]; *n=1; ready--;
        --queued; memmove(pending,pending+1,sizeof(*pending)*queued);
    }
    return 0;
}
#define LC_TEST_MIC
#include "lc_mic.c"
int main(void){
    assert(lc_mic_level(0)==0 && !opens);
    assert(lc_mic_level(1)==0 && queued>=3 && starts==1);
    int count=queued;
    int16_t *pcm=pending[1]->buffer;
    for(int i=0;i<2048;i++) pcm[i]=(i&1)?-8192:8192;
    ready=2;
    assert(fabsf(lc_mic_level(1)-.25f)<.0002f && queued==count && !ready);
    assert(lc_mic_level(1)==0);
    focus=0;
    assert(lc_mic_level(1)==0 && closes==1 && stops==1);
    focus=1; channels=1;
    assert(lc_mic_level(1)==0 && opens==2);
    ready=1;
    assert(lc_mic_level(1)==0);
    assert(lc_mic_level(0)==0 && closes==2 && stops==2);
    for(fail=1;fail<=4;fail++){
        assert(lc_mic_level(1)<0);
        int tries=opens;
        assert(lc_mic_level(1)<0 && tries==opens);
        assert(lc_mic_level(0)==0 && !queued);
    }
    puts("PASS mic queue, stereo RMS, mono, silence, focus, mute, failure and retry");
}
