/* Managed gameplay and the settings meter poll once per update. The service
 * fills page-aligned buffers in the background. Only levels cross the bridge. */
#ifndef LC_TEST_MIC
#include <switch.h>
#include "util.h"
#endif
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "lc_mic.h"

enum { BLOCKS=4, PAGE_BYTES=4096 };
static int16_t samples[BLOCKS][PAGE_BYTES/2] __attribute__((aligned(4096)));
static AudioInBuffer buffers[BLOCKS];
static int opened, running, unavailable, signalled;
static unsigned bytes;

static void mic_close(void) {
    if (running) audinStopAudioIn();
    if (opened) audinExit();
    if (opened) memset(samples,0,sizeof samples);
    running=opened=signalled=0;
}

static float mic_error(const char *step,Result rc) {
    (void)step; (void)rc;
    debugPrintf("[mic] %s failed rc=0x%x, toggle microphone to retry\n",step,rc);
    mic_close();
    unavailable=1;
    return -1.f;
}

float lc_mic_level(int enable) {
    if (!enable || appletGetFocusState()!=AppletFocusState_InFocus) {
        mic_close();
        unavailable=0;
        return 0;
    }
    if (unavailable) return -1.f;
    Result rc;
    if (!opened) {
        rc=audinInitialize();
        if (R_FAILED(rc)) return mic_error("audinInitialize",rc);
        opened=1;
        unsigned ch=audinGetChannelCount();
        debugPrintf("[mic] input %u Hz, %u channels, format=%u\n",
            audinGetSampleRate(),ch,audinGetPcmFormat());
        if (audinGetPcmFormat()!=PcmFormat_Int16 || ch<1 || ch>2)
            return mic_error("unsupported input format",0);
        bytes=1024*ch*sizeof(int16_t);
        for (unsigned i=0;i<BLOCKS;i++) {
            buffers[i]=(AudioInBuffer){.buffer=samples[i],.buffer_size=PAGE_BYTES,.data_size=bytes};
            rc=audinAppendAudioInBuffer(&buffers[i]);
            if (R_FAILED(rc)) return mic_error("queue",rc);
        }
        rc=audinStartAudioIn();
        if (R_FAILED(rc)) return mic_error("start",rc);
        running=1;
    }
    float maxPower=0;
    for (int i=0;i<BLOCKS;i++) {
        AudioInBuffer *p=NULL;
        u32 n=0;
        rc=audinGetReleasedAudioInBuffer(&p,&n);
        if (R_FAILED(rc)) return mic_error("read",rc);
        if (!n) break;
        if (!p || (p!=buffers && p!=buffers+1 && p!=buffers+2 && p!=buffers+3))
            return mic_error("unexpected buffer",0);
        const unsigned count=(p->data_size<bytes?p->data_size:bytes)/2;
        int16_t *s=p->buffer;
        uint64_t sum=0;
        for (unsigned j=0;j<count;j++) sum+=(uint32_t)((int)s[j]*s[j]);
        if (count) maxPower=fmaxf(maxPower,(float)sum/count);
        memset(s,0,PAGE_BYTES);
        p->data_size=bytes;
        rc=audinAppendAudioInBuffer(p);
        if (R_FAILED(rc)) return mic_error("requeue",rc);
    }
    float rms=sqrtf(maxPower)/32768.f;
    if (!signalled && rms>.004f) {
        signalled=1;
        debugPrintf("[mic] input signal detected\n");
    }
    return rms;
}
