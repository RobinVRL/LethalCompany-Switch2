/* A standalone, console-local regression test for Unity Transport's host bind.
 * Link the installed Android ARM64 Baselib against the same socket adapters
 * as the game. No Unity scenes, game files, peers or public endpoints. */
#include "../switch2/player/source/libc_shim.c"
int so_dump_maps(char *buf,size_t cap){(void)buf;(void)cap;return 0;}
int probe_fcntl(int fd,int cmd,...){(void)fd;(void)cmd;return 0;}
#include <assert.h>
#define BASELIB_API extern
#define PLATFORM_MEMORY_MALLOC_MIN_ALIGNMENT 16
#define COMPILER_DEPRECATED_ENUM_VALUE(msg)
#define BASELIB_ALIGN_AS(n) _Alignas(n)
#define COMPILER_C_STATIC_ASSERT _Static_assert
#define BaselibAssert assert
#include "Baselib_RegisteredNetwork.h"
static FILE *report;
#define LOG(...) do {fprintf(report,__VA_ARGS__);fflush(report);fsync(fileno(report));} while(0)
#define REQUIRE(e) do {if(!(e)){LOG("FAIL line %d %s code=%x native=%llu errno=%d\n",__LINE__,#e,(unsigned)err.code,(unsigned long long)err.nativeErrorCode,errno);return 1;}}while(0)
int main(void) {
    report=fopen("sdmc:/switch/LethalCompany/udp-probe.log","w");
    if(!report) return 2;
    LOG("Android ARM64 Baselib local host test\n");
    Result init=socketInitializeDefault();
    LOG("socket init=%x\n",init);
    if (R_FAILED(init)) return 1;
    Baselib_ErrorState err=Baselib_ErrorState_Create();
    int fd=socket_fake(2,2,17),e=errno,one=1;
    LOG("socket=%d err=%d\n",fd,e);
    REQUIRE(fd>=0);
    int rc=setsockopt_fake(fd,1,2,&one,4);
    e=errno;
    LOG("reuse address rc=%d err=%d\n",rc,e);
    rc=setsockopt_fake(fd,1,15,&one,4);
    e=errno;
    LOG("reuse port rc=%d err=%d\n",rc,e);
    REQUIRE(rc==0);
    unsigned char loop[16]={2,0,0,0,127,0,0,1},src[16]={0};
    unsigned alen=sizeof loop;
    REQUIRE(bind_fake(fd,loop,sizeof loop)==0);
    REQUIRE(getsockname_fake(fd,loop,&alen)==0 && alen==16 && (loop[2]||loop[3]));
    REQUIRE(loop[0]==2 && loop[1]==0 && loop[4]==127 && loop[7]==1);
    unsigned char buf[32]={0};
    REQUIRE(recvfrom_fake(fd,buf,sizeof buf,0,src,&alen)<0 && errno==11);
    REQUIRE(sendto_fake(fd,"host",4,0,loop,sizeof loop)==4);
    long got=-1;
    for(int i=0;i<100 && got<0;i++) {
        svcSleepThread(1000000ull);
        got=recvfrom_fake(fd,buf,sizeof buf,0,src,&alen);
    }
    REQUIRE(got==4 && !memcmp(buf,"host",4) && !memcmp(src,loop,8));
    REQUIRE(close_fake(fd)==0);
    LOG("verified loopback datagram and empty receive\n");
    Baselib_NetworkAddress bindAddr=Baselib_NetworkAddress_Empty();
    Baselib_NetworkAddress_Encode(&bindAddr,Baselib_NetworkAddress_Family_IPv4,"127.0.0.1",7777,&err);
    REQUIRE(!err.code && bindAddr.ipv4[0]==127);
    for(int i=0;i<3;i++) {
        Baselib_RegisteredNetwork_Socket_UDP s=Baselib_RegisteredNetwork_Socket_UDP_Create(
            &bindAddr,Baselib_NetworkAddress_AddressReuse_Allow,64,64,&err);
        REQUIRE(s.handle && !err.code);
        Baselib_NetworkAddress local=Baselib_NetworkAddress_Empty();
        Baselib_RegisteredNetwork_Socket_UDP_GetNetworkAddress(s,&local,&err);
        REQUIRE(!err.code && local.family==bindAddr.family && !memcmp(local.ipv4,bindAddr.ipv4,4) &&
                !memcmp(local.port,bindAddr.port,2));
        Baselib_RegisteredNetwork_Socket_UDP_Close(s);
        LOG("bind / report / release %d\n",i+1);
    }
    LOG("PASS local host socket lifecycle\n");
    socketExit();
    fclose(report);
    return 0;
}
