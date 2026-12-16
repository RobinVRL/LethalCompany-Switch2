/* Exercise the actual heap arena without a console. Only the page tables
 * are committed; access to any payload address would fault in this test. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include "config.h"

#define MMAP_PAGE 4096u
#define MMAP_BIG_ALIGN MMAP_ARENA_ALIGN
#define MMAP_BIG_THRESH ((size_t)64 << 20)
static uint8_t *mmap_arena, *mmap_used;
static uint32_t *mmap_runlen;
static size_t mmap_pages, mmap_usable;
static int g_mmap_lock;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
static void mutexLock(int *lock) { CHECK(!*lock); *lock = 1; }
static void mutexUnlock(int *lock) { CHECK(*lock); *lock = 0; }
static void arena_ev(int op, size_t page, size_t pages) {
    CHECK(g_mmap_lock && (op==1 || op==2) && pages && page+pages <= mmap_pages);
}
#define debugLogNote printf
#include "unity_arena.inc"

/* The device log shows page-aligned allocations succeeding, followed by
 * failure at 256 MiB alignment. Give the fallback only ordinary pages,
 * with a deliberately non-aligned start so Unity must trim both ends. */
typedef int Mutex;
#define BIONIC_MAP_ANONYMOUS 0x20
static void *page_backing;
static void *page_allocate(size_t alignment, size_t size) {
    if (alignment > 4096) return NULL;
    CHECK(!page_backing);
    page_backing = VirtualAlloc(NULL, size+MMAP_BIG_ALIGN+8192, MEM_RESERVE, PAGE_READWRITE);
    CHECK(page_backing);
    uintptr_t ptr = ((uintptr_t)page_backing + MMAP_BIG_ALIGN-1)&~(MMAP_BIG_ALIGN-1);
    ptr += 8192;
    CHECK((ptr % MMAP_BIG_ALIGN)==8192);
    return VirtualAlloc((void *)ptr,size,MEM_COMMIT,PAGE_READWRITE);
}
static void page_release(void *p) {
    MEMORY_BASIC_INFORMATION info;
    CHECK(VirtualQuery(p,&info,sizeof info) && info.AllocationBase == page_backing);
    CHECK(VirtualFree(page_backing,0,MEM_RELEASE));
    page_backing = NULL;
}
#define memalign page_allocate
#define free page_release
#define lseek _lseeki64
#define read _read
#define debugPrintf printf
#include "unity_fallback.inc"
#undef free
#undef memalign

static void replay_fallback(void) {
    uint8_t *mapping = mmap_fallback(536866816,0x22,-1,0);
    CHECK(mapping != NULL);
    uint8_t *pool = mapping+268427264;
    CHECK((uintptr_t)pool%268435456==0);
    pool[0] = 41;
    pool[268435455] = 73;
    CHECK(mmap_fallback_free(mapping,268427264));
    CHECK(mmap_fallback_free(pool+268435456,4096));
    CHECK(pool[0]==41 && pool[268435455]==73);
    CHECK(mmap_fallback_free(pool,268435456));
    CHECK(page_backing == NULL);
    puts("PASS fallback trims both ends and releases backing once");
}

#include "scene_replay.inc"

static void replay_startup(void) {
    /* Hardware trace. Two virtual pools succeeded first. The next seven
     * fit in 1792 MiB only if the surplus 65535 pages are returned. */
    uint8_t *p[7];
    size_t got;
    for (unsigned i=0; i<7; ++i) {
        p[i] = reserve(536866816, &got);
        if (!p[i]) {
            fprintf(stderr, "FAIL heap pool %u (Unity pool %u) exhausted 1792 MiB\n", i+1,i+3);
            exit(1);
        }
        CHECK(got >= 268435456);
        CHECK(!((uintptr_t)p[i] % 268435456));
        mmap_arena_free(p[i]+268435456,268431360);
    }
    CHECK(!reserve(4096, &got));
    for (unsigned i=0; i<7; ++i) CHECK(p[i] == mmap_arena + (size_t)i*268435456);
    /* Release a block in the middle. Neighbours must survive an oversized release. */
    mmap_arena_free(p[2],536866816);
    CHECK(reserve(268435456, &got) == p[2]);
    CHECK(!reserve(4096, &got));
    for (unsigned i=0; i<7; ++i) mmap_arena_free(p[i],268435456);
    puts("PASS startup capacity and neighbours");
}

static void refuse_interior_holes(void) {
    size_t got;
    uint8_t *first = reserve(536866816,&got);
    CHECK(first == mmap_arena && got == 536866816);
    mmap_arena_free(first+4096,4096);
    mmap_arena_free(first+268435456,268435456);
    mmap_arena_free(first+268435456,268427264);
    CHECK(reserve(4096,&got) == first+536866816);
    mmap_arena_free(first+536866816,4096);
    mmap_arena_free(first+268435456,268431360);
    CHECK(reserve(4096,&got) == first+268435456);
    mmap_arena_free(first+268435456,4096);
    mmap_arena_free(first,268435456);
    puts("PASS invalid interior frees refused and exact tail reusable");
}

static void run_arena(size_t bytes, int scene) {
    mmap_usable = bytes;
    mmap_pages = mmap_usable / MMAP_PAGE;
    void *region = VirtualAlloc(NULL, mmap_usable+MMAP_BIG_ALIGN, MEM_RESERVE, PAGE_NOACCESS);
    CHECK(region);
    mmap_arena = (uint8_t *)(((uintptr_t)region+MMAP_BIG_ALIGN-1)&~(MMAP_BIG_ALIGN-1));
    mmap_used = calloc(mmap_pages,1);
    mmap_runlen = calloc(mmap_pages,sizeof(*mmap_runlen));
    CHECK(mmap_used && mmap_runlen);
    if(scene) {
        CHECK(replay_scene_change()==0);
        puts("PASS device allocation replay, 20 aligned pools plus small maps, no fallback");
    }
    else { replay_startup(); refuse_interior_holes(); }
    for (size_t i=0;i<mmap_pages;i++) CHECK(!mmap_runlen[i] && !mmap_used[i]);
    free(mmap_used);
    free(mmap_runlen);
    CHECK(VirtualFree(region,0,MEM_RELEASE));
}
int main(void) {
    run_arena((size_t)1792 << 20,0);
    replay_fallback();
    run_arena(MMAP_ARENA_RESERVE,1);
    return 0;
}
