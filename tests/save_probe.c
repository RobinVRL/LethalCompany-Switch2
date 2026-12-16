/* Private Eglantine SD only. Use the real Android file ABI and libounce.
 * Mirror ES3's overlapping write/merge and backup/replace protocol. */
#include "../switch2/player/source/libc_shim.c"
/* No dynamically loaded libraries in this filesystem-only program. */
int so_dump_maps(char *buf,size_t cap){(void)buf;(void)cap;return 0;}
#include <limits.h>
#include <assert.h>
/* Unity's Android PAL checks Linux error numbers, not newlib's ENOSYS. */
#undef ENOSYS
#define ENOSYS 38
#define IL2CPP_HAVE_SENDFILE_4 1
#define IL2CPP_ASSERT assert
#define read read_fake
#define write write_fake
#define sendfile sendfile_fake
#include "copy-manual.inc"
static int copy_pal(int inFd,int outFd) {
    struct bionic_stat sourceStat;
    if (fstat_fake(inFd,&sourceStat)<0) return -1;
    bool copied=false;
    errno=ENOENT; /* Missing .tmp.bak on an ordinary first backup. */
#include "copy-transfer.inc"
    return 0;
}
#undef sendfile
#undef write
#undef read
#define ROOT "sdmc:/switch/LethalCompany/test-saves-v2"
#define LIVE "/switch/LethalCompany/test-saves-v2/LCGeneralSaveData"
#define TEMP LIVE ".tmp"
#define BACKUP TEMP ".bak"

static FILE *report;
#define LOG(...) do {fprintf(report,__VA_ARGS__);fflush(report);fsync(fileno(report));} while(0)
#define REQUIRE(e) do {if(!(e)){LOG("FAIL line %d %s errno=%d\n",__LINE__,#e,errno);return 1;}}while(0)
#define CHECK REQUIRE
#include "scene_replay.inc"
#undef CHECK

/* Only the two allocator tables consume memory. Do not dereference anything
 * in the reserved address range or claim that this tests physical residency. */
static int test_scene_allocations(void) {
    mmap_usable=MMAP_ARENA_RESERVE;
    mmap_pages=mmap_usable/MMAP_PAGE;
    virtmemLock();
    void *region=virtmemFindAslr(mmap_usable+MMAP_BIG_ALIGN,0);
    VirtmemReservation *reservation=region?virtmemAddReservation(region,mmap_usable+MMAP_BIG_ALIGN):NULL;
    virtmemUnlock();
    REQUIRE(reservation);
    mmap_arena=(uint8_t*)(((uintptr_t)region+MMAP_BIG_ALIGN-1)&~(MMAP_BIG_ALIGN-1));
    mmap_used=calloc(mmap_pages,1);
    mmap_runlen=calloc(mmap_pages,sizeof(*mmap_runlen));
    REQUIRE(mmap_used && mmap_runlen);
    REQUIRE(replay_scene_change()==0);
    for (size_t i=0;i<mmap_pages;i++) REQUIRE(!mmap_runlen[i] && !mmap_used[i]);
    free(mmap_used);
    free(mmap_runlen);
    mmap_used=mmap_arena=NULL;
    mmap_runlen=NULL;
    mmap_usable=mmap_pages=0;
    virtmemLock();
    virtmemRemoveReservation(reservation);
    virtmemUnlock();
    LOG("verified scene allocation replay: 20 pools and 5 small mappings, all released\n");
    return 0;
}
static int matching(const struct bionic_stat *a,const struct bionic_stat *b) {
    return a->st_dev==b->st_dev && a->st_ino==b->st_ino;
}
/* Include an empty file and a final partial block after two 80 KiB reads.
   Keep all test paths separate from the real game's files. */
static int test_copy(size_t length) {
    static unsigned char data[2*80*1024+77],check[sizeof data];
    struct bionic_stat st;
    for(size_t i=0;i<length;i++) data[i]=(unsigned char)(i*13+i/217+1);
    int fd=open_fake(LIVE ".sample",1|LINUX_O_CREAT|LINUX_O_TRUNC,0666);
    REQUIRE(fd>=0);
    if(length) REQUIRE(write_fake(fd,data,length)==(long)length);
    REQUIRE(close_fake(fd)==0);
    int in=open_fake(LIVE ".sample",0);
    int out=open_fake(LIVE ".sample.bak",1|LINUX_O_CREAT|LINUX_O_TRUNC,0666);
    REQUIRE(in>=0 && out>=0 && copy_pal(in,out)==0);
    REQUIRE(close_fake(out)==0 && close_fake(in)==0);
    fd=open_fake(LIVE ".sample.bak",0);
    REQUIRE(fd>=0 && fstat_fake(fd,&st)==0 && st.st_size==(long)length);
    if(length) {
        REQUIRE(read_fake(fd,check,length)==(long)length && memcmp(check,data,length)==0);
        /* An invalid destination must still fail. */
        REQUIRE(lseek(fd,0,SEEK_SET)==0);
        int rc=copy_pal(fd,-1),err=errno;
        LOG("bad destination rc=%d errno=%d\n",rc,err);
        REQUIRE(rc==-1 && err!=0);
    }
    REQUIRE(close_fake(fd)==0);
    REQUIRE(unlink(LIVE ".sample")==0 && unlink(LIVE ".sample.bak")==0);
    LOG("verified copy %zu bytes\n",length);
    return 0;
}
int main(void) {
    report=fopen("sdmc:/switch/LethalCompany/save-probe.log","w");
    if(!report) return 2;
    REQUIRE(test_scene_allocations()==0);
    mkdir(ROOT,0777);
    REQUIRE(chdir(ROOT)==0);
    REQUIRE(test_copy(0)==0);
    REQUIRE(test_copy(2*80*1024+77)==0);
    int old=0;
    struct bionic_stat s;
    if(stat_fake(LIVE,&s)==0) {
        int f=open_fake(LIVE,0);
        REQUIRE(f>=0 && read_fake(f,&old,sizeof old)==sizeof old && close_fake(f)==0);
        REQUIRE(old>0);
        LOG("reload generation %d\n",old);
    }
    for(int i=old+1;i<=old+24;i++) {
        int out=open_fake(TEMP,1|LINUX_O_CREAT|LINUX_O_TRUNC,0666);
        REQUIRE(out>=0);
        struct bionic_stat a,b;
        REQUIRE(fstat_fake(out,&a)==0 && stat_fake(TEMP,&b)==0 && matching(&a,&b));
        REQUIRE(write_fake(out,&i,sizeof i)==sizeof i);
        if(i>1) {
            int in=open_fake(LIVE,0);
            REQUIRE(in>=0 && fstat_fake(in,&b)==0);
            if(i==old+1 || i==old+2)
                LOG("live %llu/%llu temp %llu/%llu\n",(unsigned long long)b.st_dev,
                    (unsigned long long)b.st_ino,(unsigned long long)a.st_dev,(unsigned long long)a.st_ino);
            /* IL2CPP FindFileHandle compares these two fields, and ES3 uses FileShare.None. */
            REQUIRE(!matching(&a,&b));
            REQUIRE(stat_fake(ROOT "/LCGeneralSaveData",&s)==0 && matching(&s,&b));
            if(i==old+1 || i==old+2) {
                char translated[FS_MAX_PATH]={0};
                int rc=fsdevTranslatePath("LCGeneralSaveData",NULL,translated);
                LOG("relative translation %d '%s'\n",rc,translated);
            }
            REQUIRE(stat_fake("LCGeneralSaveData",&s)==0 && matching(&s,&b));
            REQUIRE(stat_fake("./LCGeneralSaveData",&s)==0 && matching(&s,&b));
            int copy=dup(in);
            if(copy>=0){
                fdpath_clone(in,copy);
                REQUIRE(fstat_fake(copy,&s)==0 && matching(&s,&b));
                REQUIRE(close_fake(copy)==0);
            }
            int previous=0;
            REQUIRE(read_fake(in,&previous,sizeof previous)==sizeof previous && previous==i-1);
            REQUIRE(close_fake(in)==0);
        }
        REQUIRE(close_fake(out)==0);
        if(i>1) {
            if (stat_fake(BACKUP,&s)==0) REQUIRE(unlink(BACKUP)==0);
            int from=open_fake(LIVE,0);
            int back=open_fake(BACKUP,1|LINUX_O_CREAT|LINUX_O_EXCL,0666);
            int value=0;
            REQUIRE(from>=0 && back>=0);
            REQUIRE(copy_pal(from,back)==0);
            REQUIRE(close_fake(from)==0 && close_fake(back)==0);
            back=open_fake(BACKUP,0);
            REQUIRE(back>=0 && read_fake(back,&value,sizeof value)==sizeof value && value==i-1);
            REQUIRE(close_fake(back)==0);
            REQUIRE(unlink(LIVE)==0);
        }
        REQUIRE(rename_fake(TEMP,LIVE)==0);
        if(i>1) REQUIRE(unlink(BACKUP)==0);
        int check=open_fake(LIVE,0);
        int value=0;
        REQUIRE(check>=0 && read_fake(check,&value,sizeof value)==sizeof value && value==i);
        REQUIRE(close_fake(check)==0);
    }
    LOG("PASS 24 writes with merge, backup, rename and readback, generation=%d\n",old+24);
    fclose(report);
    return 0;
}
