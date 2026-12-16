/* Exercise the same OpenSL interfaces, SDL device and completion callback as the
 * native player. A quiet 375 Hz sine test only. No microphone access. */
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>
#include "../switch2/player/source/opensles.c"
#undef main
static FILE *report;
static int16_t tone[128*2];
static unsigned consumed;
static void refill(void *caller,void *ctx) {
    (void)ctx;
    unsigned n=__atomic_add_fetch(&consumed,1,__ATOMIC_RELAXED);
    if(n<80) bq_Enqueue(caller,tone,sizeof tone);
}
#define LOG(...) do { fprintf(report,__VA_ARGS__); fflush(report); fsync(fileno(report)); } while(0)
#define REQUIRE(e) do { if(!(e)){ LOG("FAIL line=%d %s %s\n",__LINE__,#e,SDL_GetError()); return 1; } } while(0)
int main(void) {
    report=fopen("sdmc:/switch/LethalCompany/audio-probe.log","w");
    if(!report) return 2;
    LOG("Starting ARM64 OpenSL output test\n");
    void *engine=NULL,*iface=NULL,*player=NULL,*play=NULL,*queue=NULL;
    REQUIRE(slCreateEngine(&engine,0,NULL,0,NULL,NULL)==0);
    REQUIRE(engine_GetInterface(engine,SL_IID_ENGINE,&iface)==0);
    SLDataFormat_PCM fmt={2,2,48000000,16,16,3,2};
    SLDataSource src={NULL,&fmt};
    REQUIRE(eng_CreateAudioPlayer(iface,&player,&src,NULL,0,NULL,NULL)==0);
    REQUIRE(g_dev && g_dev_rate==48000);
    LOG("Device %s %d Hz\n",SDL_GetCurrentAudioDriver(),g_dev_rate);
    REQUIRE(player_GetInterface(player,SL_IID_PLAY,&play)==0);
    REQUIRE(player_GetInterface(player,SL_IID_ANDROIDSIMPLEBUFFERQUEUE,&queue)==0);
    for(int i=0;i<128;i++)
        tone[i*2]=tone[i*2+1]=(int16_t)round(480*sin(i*(6.283185307179586/128.0)));
    REQUIRE(bq_RegisterCallback(queue,refill,NULL)==0);
    for(int i=0;i<3;i++) REQUIRE(bq_Enqueue(queue,tone,sizeof tone)==0);
    REQUIRE(play_SetPlayState(play,SL_PLAYSTATE_PLAYING)==0);
    for(int i=0;i<250 && __atomic_load_n(&consumed,__ATOMIC_RELAXED)<82;i++)
        svcSleepThread(20000000);
    svcSleepThread(60000000);
    unsigned frames=0,peak=0;
    nx_audio_stats(&frames,&peak);
    unsigned count=__atomic_load_n(&consumed,__ATOMIC_RELAXED);
    LOG("Callback count=%u peak=%u buffers=%u\n",frames,peak,count);
    REQUIRE(count==82 && peak==480 && frames>=10);
    play_SetPlayState(play,1);
    player_Destroy(player);
    simple_Destroy(engine);
    opensles_shutdown();
    SDL_Quit();
    LOG("PASS OpenSL stereo device and callback refill\n");
    fclose(report);
    return 0;
}
