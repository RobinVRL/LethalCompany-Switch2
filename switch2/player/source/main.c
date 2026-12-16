/* Switch 2 Unity host. Heap and module loading adapted from the MIT wrapper in ../LICENSE. */
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <sys/stat.h>
#include <switch.h>
#include <SDL2/SDL.h>

#include "config.h"
#include "egl_startup.h"

#include <dirent.h>
#include <strings.h>  /* strncasecmp */
#include "util.h"
#include "error.h"
#include <sys/statvfs.h>
#if ABR_ASSET_PACK
#include "asset_pack.h"
#endif
#include "so_util.h"
#include "imports.h"
#include "jni_fake.h"
#include "android_native_unity.h"
#include "opensles.h"
#include "lc_mic.h"
#include "editbox.h"
void unity_environment_init(const char *data_root);   /* unity_glue.c */

static void *heap_so_base = NULL;
static size_t heap_so_limit = 0;

/* mmap arena. In overcommit mode (g_overcommit) this is a big *virtual* window in
 * the alias region: Unity's PROT_NONE pool reservations cost only address space
 * and physical pages are committed on demand via svcMapPhysicalMemory. In the
 * fallback path it's a fully heap-backed 256MB-aligned slab (the Switch has no
 * native overcommit). Consumed by mmap_fake/munmap_fake (libc_shim.c). */
void  *g_mmap_arena_base = NULL;
size_t g_mmap_arena_size = 0;
int    g_overcommit      = 0;          /* 1 = alias-region on-demand commit */
u64    g_alias_base = 0, g_alias_size = 0;
/* captured in __libnx_initheap for logging from main() (log file isn't open yet) */
unsigned g_oc_heap_mb = 0, g_oc_freed_mb = 0;
/* granular setup diagnostics so a failed gate tells us WHICH step bailed */
int      g_oc_hint_map = 0, g_oc_hint_unmap = 0;
unsigned g_oc_alias_mb = 0;
void    *g_oc_win = NULL;
int      g_oc_probe_tried = 0, g_oc_shrink_tried = 0;
/* stack-region overcommit arena armer (libc_shim.c) */
extern int oc_arena_init(void *window, size_t window_bytes, void *pool, size_t pool_bytes);
unsigned g_oc_probe_rc = 0, g_oc_shrink_rc = 0;
unsigned long g_oc_win_addr = 0;
u64      g_oc_sysres = 0;   /* system resource size (0 => svcMapPhysicalMemory unusable) */

so_module main_mod, unity_mod, il2cpp_mod;
extern uintptr_t g_il2cpp_base;
#define SO_REGION_BYTES (256u * 1024 * 1024)

/* Reserve the virtual arena window at the TOP of the alias region (deep in the
 * 64GB region, where libnx never allocates) after verifying it is fully unmapped.
 * No physical backing yet -- pages are committed on demand. */
static void *overcommit_reserve_window(size_t size) {
  size = (size + MMAP_ARENA_ALIGN - 1) & ~(MMAP_ARENA_ALIGN - 1);
  if (!g_alias_base || g_alias_size < size + MMAP_ARENA_ALIGN) return NULL;
  u64 top = g_alias_base + g_alias_size;
  u64 win = (top - size) & ~(MMAP_ARENA_ALIGN - 1);
  u64 a = win;
  while (a < win + size) {
    MemoryInfo mi; u32 pi;
    if (R_FAILED(svcQueryMemory(&mi, &pi, a))) return NULL;
    if (mi.type != MemType_Unmapped) return NULL;   /* collision -> bail */
    a = mi.addr + mi.size;
  }
  return (void *)win;
}

/* virtmemFindStack refuses large windows even when the stack region has room, so
 * scan the region directly via svcQueryMemory for 64MB-aligned unmapped holes
 * (and log the whole map for diagnosis). svcMapMemory only aliases into the
 * stack region, so the OC windows must live here. This runs after the .so
 * images are mapped, so every hole is genuinely free. */
#define OC_MAX_EXTRA_WINDOWS 7
#define OC_KEEP_FREE_BYTES   ((u64)128 * 1024 * 1024)   /* thread stacks */
static void  *g_oc_extra[OC_MAX_EXTRA_WINDOWS];
static size_t g_oc_extra_sz[OC_MAX_EXTRA_WINDOWS];
static int    g_oc_extra_n;
static void  *g_oc_commit_pool;
static size_t g_oc_commit_pool_sz;
extern int oc_arena_add_window(void *window, size_t window_bytes);
static void *oc_find_stack_window(size_t want, size_t *out_size) {
  *out_size = 0;
  g_oc_extra_n = 0;
  u64 sbase = 0, ssize = 0;
  svcGetInfo(&sbase, InfoType_StackRegionAddress, CUR_PROCESS_HANDLE, 0);
  svcGetInfo(&ssize, InfoType_StackRegionSize,    CUR_PROCESS_HANDLE, 0);
  if (!sbase || !ssize) return NULL;
  u64 hole_a[16], hole_l[16];
  int nh = 0;
  u64 end = sbase + ssize, a = sbase, best_l = 0;
  int holes = 0, mapped = 0;
  while (a < end) {
    MemoryInfo mi; u32 pi;
    if (R_FAILED(svcQueryMemory(&mi, &pi, a))) break;
    u64 ms = mi.addr, me = mi.addr + mi.size;
    if (me <= a) break;                              /* no-progress guard */
    if (mi.type == MemType_Unmapped) {
      u64 hs = ms < sbase ? sbase : ms, he = me > end ? end : me;
      if (he > hs) {
        if (he - hs > best_l) best_l = he - hs;
        if (holes < 8)
          debugPrintf("[oc] stack hole %d: %p .. %p (%u MB)\n",
                      holes, (void *)hs, (void *)he, (unsigned)((he - hs) >> 20));
        holes++;
        u64 al = (hs + (MMAP_ARENA_ALIGN - 1)) & ~(u64)(MMAP_ARENA_ALIGN - 1);
        if (al < he && nh < 16) {
          u64 len = (he - al) & ~(u64)(MMAP_ARENA_ALIGN - 1);
          if (len) { hole_a[nh] = al; hole_l[nh] = len; nh++; }
        }
      }
    } else mapped++;
    a = me;
  }
  debugPrintf("[oc] stack scan: base=%p size=%u MB, %d holes, %d mapped spans, largest=%u MB\n",
              (void *)sbase, (unsigned)(ssize >> 20), holes, mapped, (unsigned)(best_l >> 20));
  if (!nh) return NULL;
  /* largest first */
  for (int i = 1; i < nh; i++)
    for (int j = i; j > 0 && hole_l[j] > hole_l[j - 1]; j--) {
      u64 t = hole_a[j]; hole_a[j] = hole_a[j - 1]; hole_a[j - 1] = t;
      t = hole_l[j]; hole_l[j] = hole_l[j - 1]; hole_l[j - 1] = t;
    }
  /* Leave the smallest hole that can hold OC_KEEP_FREE_BYTES unreserved, so
   * libnx can still place thread stacks; fall back to the smallest hole. */
  int keep = nh - 1;
  for (int i = nh - 1; i > 0; i--)
    if (hole_l[i] >= OC_KEEP_FREE_BYTES) { keep = i; break; }
  if (nh == 1) keep = -1;
  for (int i = 1; i < nh && g_oc_extra_n < OC_MAX_EXTRA_WINDOWS; i++) {
    if (i == keep) continue;
    g_oc_extra[g_oc_extra_n] = (void *)hole_a[i];
    g_oc_extra_sz[g_oc_extra_n] = hole_l[i];
    g_oc_extra_n++;
  }
  u64 avail = hole_l[0];
  if (avail > want) avail = want;
  *out_size = avail;
  return (void *)hole_a[0];
}

static void oc_arena_prepare_pool(size_t window_bytes) {
  // No physical page can ever be committed beyond the available windows.
  size_t pool_sz = window_bytes < OC_POOL_BYTES ? window_bytes : OC_POOL_BYTES;
  for (;;) {
    g_oc_commit_pool = memalign(0x1000, pool_sz);
    if (g_oc_commit_pool || pool_sz <= OC_POOL_MIN_BYTES) break;
    pool_sz -= (size_t)128 * 1024 * 1024;
    debugPrintf("[oc] pool %u MB did not fit -- retrying at %u MB\n",
                (unsigned)((pool_sz + (128u << 20)) >> 20), (unsigned)(pool_sz >> 20));
  }
  if (g_oc_commit_pool)
    g_oc_commit_pool_sz = pool_sz;
}

static void oc_arena_setup(void) {
  debugLogNote("[boot] checkpoint: before overcommit arena setup\n");
  size_t winsz = 0;
  void *win = oc_find_stack_window(OC_WINDOW_BYTES, &winsz);
  VirtmemReservation *rv = NULL;
  if (win && winsz) {
    virtmemLock();
    rv = virtmemAddReservation(win, winsz);
    virtmemUnlock();
  }
  if (win && rv && winsz) {
    size_t capacity = winsz;
    for (int i=0;i<g_oc_extra_n;i++) capacity += g_oc_extra_sz[i];
    oc_arena_prepare_pool(capacity);
  }
  if (win && rv && winsz && g_oc_commit_pool) {
    if (oc_arena_init(win, winsz, g_oc_commit_pool, g_oc_commit_pool_sz)) {
      debugPrintf("[oc] ARMED: window %u MB @ %p, pool %u MB @ %p, heap-backed arena %u MB "
                  "(total reserve %u MB)%s\n",
                  (unsigned)(winsz >> 20), win, (unsigned)(g_oc_commit_pool_sz >> 20),
                  g_oc_commit_pool,
                  (unsigned)(g_mmap_arena_size >> 20),
                  (unsigned)((winsz + g_mmap_arena_size) >> 20),
                  g_oc_commit_pool_sz < OC_POOL_BYTES ? "  [stepped down from OC_POOL_BYTES]" : "");
      size_t total = winsz;
      for (int i = 0; i < g_oc_extra_n; i++) {
        virtmemLock();
        VirtmemReservation *rv2 = virtmemAddReservation(g_oc_extra[i], g_oc_extra_sz[i]);
        virtmemUnlock();
        if (rv2 && oc_arena_add_window(g_oc_extra[i], g_oc_extra_sz[i])) {
          total += g_oc_extra_sz[i];
          debugPrintf("[oc] ARMED window %d: %u MB @ %p (total window VA %u MB)\n",
                      i + 2, (unsigned)(g_oc_extra_sz[i] >> 20), g_oc_extra[i],
                      (unsigned)(total >> 20));
        }
      }
    } else {
      debugPrintf("[oc] DISABLED: pool=%p init failed -> heap-backed only\n",
                  g_oc_commit_pool);
    }
  } else {
    debugPrintf("[oc] DISABLED: no usable stack hole (win=%p sz=%u MB rv=%p) -> heap-backed only\n",
                win, (unsigned)(winsz >> 20), (void *)rv);
    if (g_oc_commit_pool) {
      free(g_oc_commit_pool);
      g_oc_commit_pool = NULL;
      g_oc_commit_pool_sz = 0;
    }
  }
  debugLogNote("[boot] checkpoint: overcommit arena setup complete\n");
}

/* Try to set up alias-region overcommit, recording each step's outcome into the
 * g_oc_* globals (logged from main). Alias-region overcommit turned out to be
 * impossible on this process: svcMapPhysicalMemory requires a non-zero kernel
 * "system resource" pool (for page-table/block bookkeeping) and our title-override
 * process has none -> it returns InvalidState (0xfa01). The unsafe pool
 * (svcMapPhysicalMemoryUnsafe) is ~44MB and already consumed. So we just record the
 * diagnostics and stay on the fully heap-backed arena. (Confirmed via Atmosphere
 * kern_svc_physical_memory.cpp: `R_UNLESS(GetTotalSystemResourceSize() > 0,
 * ResultInvalidState())`.) */
static int overcommit_setup(void *addr, size_t size, size_t so_zone,
                            void **out_addr, size_t *out_fake) {
  (void)addr; (void)size; (void)so_zone; (void)out_addr; (void)out_fake;
  g_oc_hint_map   = envIsSyscallHinted(0x2c);
  g_oc_hint_unmap = envIsSyscallHinted(0x2d);
  svcGetInfo(&g_alias_base, InfoType_AliasRegionAddress, CUR_PROCESS_HANDLE, 0);
  svcGetInfo(&g_alias_size, InfoType_AliasRegionSize,    CUR_PROCESS_HANDLE, 0);
  g_oc_alias_mb = (unsigned)(g_alias_size >> 20);
  svcGetInfo(&g_oc_sysres, InfoType_SystemResourceSizeTotal, CUR_PROCESS_HANDLE, 0);
  return 0;   /* no system resource -> svcMapPhysicalMemory unusable; heap-backed */
}

/* Reserve a slice of address space for the .so images; the rest is the newlib
 * heap the engine mallocs from. (Verbatim from cr3_nx.) */
static size_t initial_heap_size;
void __libnx_initheap(void) {
  void *addr;
  size_t size = 0;
  size_t mem_available = 0, mem_used = 0;

  if (envHasHeapOverride()) {
    addr = envGetHeapOverrideAddr();
    size = envGetHeapOverrideSize();
  } else {
    svcGetInfo(&mem_available, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&mem_used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    if (mem_available > mem_used + 0x200000)
      size = (mem_available - mem_used - 0x200000) & ~0x1FFFFF;
    if (size == 0)
      size = 0x2000000 * 16;
    Result rc = svcSetHeapSize(&addr, size);
    if (R_FAILED(rc))
      diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_HeapAllocFailed));
  }

  const size_t MB = 1024 * 1024;
  size_t so_zone = SO_REGION_BYTES;
  if (so_zone > size / 2)
    so_zone = size / 2;

  extern char *fake_heap_start;
  extern char *fake_heap_end;

  /* Preferred path: alias-region overcommit. Secures the virtual window and
   * test-commits a page FIRST, then shrinks the heap to [newlib + so_zone] so the
   * freed physical (~2.5GB) is available for on-demand commits. Everything is
   * secured before the shrink so a failure can't strand us with a shrunk heap. */
  void *oc_addr; size_t oc_fake;
  if (overcommit_setup(addr, size, so_zone, &oc_addr, &oc_fake)) {
    initial_heap_size=oc_fake;
    fake_heap_start = (char *)oc_addr;
    fake_heap_end   = (char *)oc_addr + oc_fake;
    heap_so_base    = (void *)ALIGN_MEM((uintptr_t)oc_addr + oc_fake, 0x1000);
    heap_so_limit   = so_zone;
    return;
  }

  /* Fallback: fully heap-backed 256MB-aligned arena (no overcommit). */
  const size_t big_align    = MMAP_ARENA_ALIGN;
  /* Preserve room for the commit pool, managed heap and GPU. On small
   * heaps keep the former budget instead of crowding out normal malloc. */
  const size_t newlib_floor = size >= 5376 * MB ? 2944 * MB : 448 * MB;
  size_t arena_sz = MMAP_ARENA_RESERVE;
  if (size < 5376 * MB && arena_sz > 1792 * MB) arena_sz = 1792 * MB;
  size_t fake_heap_size;

  if (size > so_zone + big_align + newlib_floor + 256 * MB) {
    size_t avail = size - so_zone - big_align - newlib_floor;
    if (arena_sz > avail) arena_sz = avail & ~(big_align - 1);   /* clamp to RAM */
    fake_heap_size = size - so_zone - arena_sz - big_align;       /* newlib gets the rest */
  } else {
    /* heap too small for a dedicated arena (e.g. applet mode): skip it; the mmap
     * allocator falls back to a memalign-backed bitmap arena. */
    fake_heap_size = (size > so_zone) ? size - so_zone : size / 2;
    arena_sz = 0;
  }

  initial_heap_size=fake_heap_size;
  fake_heap_start = (char *)addr;
  fake_heap_end   = (char *)addr + fake_heap_size;

  heap_so_base  = (void *)ALIGN_MEM((uintptr_t)addr + fake_heap_size, 0x1000);
  heap_so_limit = so_zone;

  if (arena_sz) {
    g_mmap_arena_base = (void *)ALIGN_MEM((uintptr_t)heap_so_base + so_zone, big_align);
    g_mmap_arena_size = arena_sz;
  }
}

static void check_syscalls(void) {
#ifdef __SWITCH2__
  /* kaiHEN's title policy intentionally withholds process-code syscalls.
   * Executable mappings must go through its ldr:ro service (libkaihen). */
  if (!envIsSyscallHinted(0x04) || !envIsSyscallHinted(0x05))
    fatal_error("Switch 2 requires svcMapMemory/svcUnmapMemory.");
  if (smGetServiceOverride(smEncodeName("ldr:ro")) == INVALID_HANDLE)
    fatal_error("Switch 2 code mapping unavailable: launch through kaiHEN hbloader.");
#else
  if (!envIsSyscallHinted(0x77)) fatal_error("svcMapProcessCodeMemory is unavailable.");
  if (!envIsSyscallHinted(0x78)) fatal_error("svcUnmapProcessCodeMemory is unavailable.");
  if (!envIsSyscallHinted(0x73)) fatal_error("svcSetProcessMemoryPermission is unavailable.");
  if (envGetOwnProcessHandle() == INVALID_HANDLE) fatal_error("Own process handle is unavailable.");
#endif
}
static int load_module(so_module *mod, const char *name) {
  char path[768];
  snprintf(path, sizeof path, "%s/%s", DATA_ROOT, name);
  const int rc = so_load(mod, path, heap_so_base, heap_so_limit);
  if (rc < 0) return rc;
  size_t used = ALIGN_MEM(mod->load_size, 0x1000);
  heap_so_base = (char *)heap_so_base + used;
  heap_so_limit -= used;
  debugPrintf("[mod] %-14s virtbase=%p size=0x%zx  (resolve: addr - virtbase = vaddr)\n",
              name, mod->load_virtbase, mod->load_size);
  crx_resolve_imports(mod);   /* so_resolve(mod, dynlib_functions, ...) */
  /* NOTE: so_patch_stack_canaries() intentionally NOT called. Per-thread bionic
   * TLS (install_bionic_tls) makes the engine's stack-protector guard consistent,
   * so the canary checks pass on their own. NOPing 2000+ b.ne sites risked a
   * false-positive in non-canary code (e.g. allocator list logic) -> corruption. */
  return 0;

}

#include "diag.h"
#include "gc_layout.h"
#include "loading.h"
#include "verify_stream.h"
#include <switch/crypto/sha256.h>

typedef struct {
    void (*init)(void *,void *,void *);
    void (*gfx)(void *,void *,int,void *);
    void (*changed)(void *,void *);
    void (*resume)(void *,void *);
    void (*focus)(void *,void *,int);
    uint8_t (*render)(void *,void *);
    uint8_t (*inject)(void *,void *,void *);
    uint8_t (*done)(void *,void *);
} Player;
static Player api;
extern void *fake_unityplayer_thiz, *fake_context_obj, *fake_surface_obj;

// Let this engine register its own entrypoints with the JNI environment.
void bind_unity_method(const char *name, const char *sig, void *fn) {
    if (!sig || !fn) return;
    debugPrintf("[player] %s %s\n", name, sig);
#define BIND(key,field) if (!strcmp(name,key)) { api.field = fn; return; }
    BIND("initJni",init)
    BIND("nativeRecreateGfxState",gfx)
    BIND("nativeSendSurfaceChangedEvent",changed)
    BIND("nativeResume",resume)
    BIND("nativeFocusChanged",focus)
    BIND("nativeRender",render)
    BIND("nativeInjectEvent",inject)
    BIND("nativeDone",done)
#undef BIND
}

static PadState controller;
typedef struct { uint32_t buttons; float lx,ly,rx,ry; } PadPacket;
_Static_assert(sizeof(PadPacket) == 20, "managed pad layout");
int lc_read_pad(void *dst) {
    if (!dst) return 0;
    padUpdate(&controller);
    HidAnalogStickState l=padGetStickPos(&controller,0), r=padGetStickPos(&controller,1);
    PadPacket p = { (uint32_t)(padGetButtons(&controller)&0xffff),
        l.x/32768.f, l.y/32768.f, r.x/32768.f, r.y/32768.f };
    memcpy(dst,&p,sizeof p);
    return padIsConnected(&controller);
}

int lc_terminal(char *buffer, int size, int limit) {
    if (!buffer || size < 2 || size > 1024 || limit < 1 || limit > 255 || editbox_is_open())
        return 0;
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd,0))) return 0;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetGuideText(&kbd, "Terminal command");
    swkbdConfigSetStringLenMax(&kbd, (u32)limit);
    buffer[0] = 0;
    Result rc = swkbdShow(&kbd,buffer,(size_t)size);
    swkbdClose(&kbd);
    buffer[size-1] = 0;
    return R_SUCCEEDED(rc) ? (int)strlen(buffer) : 0;
}

static void hash_block(void *ctx, const unsigned char *data, size_t size) {
    sha256ContextUpdate(ctx,data,size);
}

static void verify_file(const char *path, const unsigned char *digest) {
    const uint64_t before=loading_elapsed();
    unsigned char result[32];
    Sha256Context ctx;
    FILE *file=fopen(path,"rb");
    if(!file) fatal_error("Missing file: %s",path);
    sha256ContextCreate(&ctx);
    int parallel=verify_stream(file,hash_block,&ctx);
    fclose(file);
    if (parallel<0) fatal_error("Read failed: %s",path);
    debugPrintf("[loader] checked %s (%s) in %llu ms\n",path,parallel?"pipelined":"serial",
                (unsigned long long)(loading_elapsed()-before));
    sha256ContextGetHash(&ctx,result);
    if (memcmp(digest,result,32)) fatal_error("Different build or damaged file: %s",path);
}

static void on_load(so_module *mod, int required) {
    typedef int (*OnLoad)(void *,void *);
    OnLoad load=(OnLoad)so_try_find_addr_rx(mod,"JNI_OnLoad");
    if(!load && required) fatal_error("Unity JNI initialization unavailable");
    if(load && load(fake_vm,NULL)<0) fatal_error("JNI initialization failed");
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    if (chdir(DATA_ROOT)) fatal_error("Install in " DATA_ROOT);
    if (appletGetAppletType()!=AppletType_Application && appletGetAppletType()!=AppletType_SystemApplication)
        fatal_error("Launch Lethal Company in full application mode");
    check_syscalls();
    debugLogNote("[boot] Lethal Company / Switch 2 " LC_HOST_VERSION "\n");
    debugLogNote("[memory] aligned arena=%zu MiB general heap=%zu MiB\n",
                 g_mmap_arena_size >> 20, initial_heap_size >> 20);
    lc_driver_log_begin();
    loading_begin();
    verify_file(DATA_ROOT "/libunity.so", sha_unity);
    verify_file(DATA_ROOT "/libmain.so", sha_main);
    verify_file(DATA_ROOT "/libil2cpp.so", sha_il2cpp);
    verify_file(DATA_ROOT "/il2cpp/Metadata/global-metadata.dat", sha_metadata);
    verify_file(DATA_ROOT "/assets/bin/Data/globalgamemanagers", sha_managers);
    #include "scene_hashes.h"
    loading_stage(BOOT_LIBRARIES);
    debugLogNote("[loader] files verified in %llu ms\n",(unsigned long long)loading_elapsed());
    socketInitializeDefault();
    config = (Config){720,720,30};
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER)<0)
        fatal_error("SDL initialization failed: %s",SDL_GetError());
    so_module *mods[]={&main_mod,&unity_mod,&il2cpp_mod};
    const char *files[]={"libmain.so","libunity.so","libil2cpp.so"};
    for (int i=0;i<3;i++) {
        int rc=load_module(mods[i],files[i]);
        if(rc<0) fatal_error("Cannot load %s (%d)",files[i],rc);
    }
    g_il2cpp_base=(uintptr_t)il2cpp_mod.load_virtbase;
    for(int i=0;i<3;i++) {so_finalize(mods[i]);so_flush_caches(mods[i]);}
    oc_arena_setup();
    static unsigned char tls[BIONIC_TLS_SIZE] __attribute__((aligned(16)));
    install_bionic_tls(tls);
    for(int i=0;i<3;i++) so_execute_init_array(mods[i]);
    for(int i=0;i<3;i++) so_free_temp(mods[i]);
    diag_thread_register(main,1);
    boot_timer_start();
    loading_stage(BOOT_UNITY);
    jni_init();
    unity_environment_init(DATA_ROOT);
    android_native_update_mode();
    android_native_input_init();
    padInitializeDefault(&controller);
    ALooper_prepare(0);
    on_load(&unity_mod,1);
    on_load(&il2cpp_mod,0);
    if (!api.init || !api.gfx || !api.changed || !api.resume || !api.focus || !api.render || !api.inject)
        fatal_error("Player failed to register required JNI callbacks. See debug.log");
    void *self=fake_unityplayer_thiz;
    boot_timer_mark("player init entered");
    api.init(fake_env,self,fake_context_obj);
    boot_timer_mark("player init returned");
    api.gfx(fake_env,self,0,fake_surface_obj);
    api.changed(fake_env,self);
    api.resume(fake_env,self);
    api.focus(fake_env,self,1);
    debugLogNote("[boot] Entering Unity\n");
    unsigned frame=0;
    while(appletMainLoop() && !jni_quit_requested) {
        android_native_update_mode();
        android_native_feed_hid(api.inject,fake_env,self);
        opensles_visual_frame_begin();
        if (!frame) boot_timer_mark("first render entered");
        int go=api.render(fake_env,self);
        boot_timer_rendered();
        if (!frame) boot_timer_mark("first render returned");
        opensles_visual_frame_end();
        if (++frame==1 || frame==100) debugLogNote("[player] Rendered frame %u\n",frame);
        if (frame==60 || (frame%600)==0) {
            unsigned callbacks,peak;
            nx_audio_stats(&callbacks,&peak);
            debugPrintf("[sound] frame=%u output callbacks=%u peak=%u\n",frame,callbacks,peak);
        }
        editbox_pump();
        if (!go) break;
    }
    boot_timer_mark("render loop exited");
    boot_timer_stop();
    loading_end();
    lc_mic_level(0);
    api.focus(fake_env,self,0);
    if (api.done) api.done(fake_env,self);
    android_native_input_shutdown();
    opensles_shutdown();
    SDL_Quit();
    debugLogClose();
    socketExit();
    extern void NX_NORETURN __libnx_exit(int);
    __libnx_exit(0);
}
