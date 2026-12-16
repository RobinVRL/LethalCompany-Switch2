/* Unity 2022.3.22f1 on Switch 2. See ../LICENSE. */
#ifndef __CONFIG_H__
#define __CONFIG_H__
#define MEMORY_MB 768
#define MMAP_ARENA_ALIGN    ((size_t)256 * 1024 * 1024)
/* 0.1.10 needed a sixteenth heap pool while a separate slot held small
 * maps. Supply 20 aligned pools plus one slot for those small maps. */
#define MMAP_ARENA_RESERVE  ((size_t)5376 * 1024 * 1024)
#define OC_WINDOW_BYTES     ((size_t)2048 * 1024 * 1024)
#define OC_POOL_BYTES       ((size_t)640 * 1024 * 1024)
#define OC_POOL_MIN_BYTES   ((size_t)384 * 1024 * 1024)
#define MMAP_VIRT_RESERVE   ((size_t)6144 * 1024 * 1024)
#define OVERCOMMIT_HEAP_MB  608u
#define SO_NAME      "libunity.so"
#define SO_CPP_NAME  "libil2cpp.so"
#define GAME_FOLDER "LethalCompany"
#define ABR_TARGET_V4_8_27809 0
#define ABR_SRC_REV "lc-2022.3"
#define GAME_PACKAGE "local.homebrew.lethal"
#define GAME_VERSION_NAME "1.0"
#define GAME_VERSION_CODE 1
#define GAME_VERSION_CODE_STR "1"
#define GAME_OBB_MAIN_BASE ""
#define GAME_OBB_PATCH_BASE ""
#define GAME_ASSET_PACK_1 ""
#define GAME_ASSET_PACK_2 ""
#define GAME_ASSET_PACK_3 ""
#define GAME_BUILD_FINGERPRINT \
  "Nintendo/Switch/Switch:13/REL/" GAME_VERSION_CODE_STR ":user/release-keys"
#define JOIN_DELETE_PARTS 0
#define ABR_FUTEX_TRACE 0
#define CONFIG_NAME "config.txt"
#define LOG_NAME    "sdmc:/switch/" GAME_FOLDER "/debug.log"
#define GAME_HOME   "sdmc:/switch/" GAME_FOLDER
#ifndef DATA_ROOT
#define DATA_ROOT   "sdmc:/switch/" GAME_FOLDER
#endif
#ifndef DEBUG_LOG
#define DEBUG_LOG 1
#endif
// Keep the mixer running independently during long scene loads.
#define ABR_AV_SYNC_STALL_MS 0
#define ABR_GC_STOP_WORLD 1
#define ABR_GC_NON_INCREMENTAL 1
#define TRACE_BUNDLE_IO 0
#define TRACE_MPROT     0
#define LOG_VERBOSE 0
#define MTXOWN_ENABLE 0
#define ABR_FUTEX_HOP_MIN 250000ULL
#define ABR_FUTEX_HOP_MAX 1000000ULL
#define ABR_VSYNC_PERIOD_NS 16000000ULL
#define ABR_SWAP_FINISH_N 8
#define ABR_HAVE_TIME_HOOKS 0
#define ABR_FORCE_SPLASH_FINISH 0
#if ABR_TARGET_V4_8_27809
#define ABR_PRELOAD_BUDGET_MS 0
#else
#define ABR_PRELOAD_BUDGET_MS 16
#endif
#if ABR_TARGET_V4_8_27809
#define ABR_PRELOAD_NO_EARLY_EXIT 0
#else
#define ABR_PRELOAD_NO_EARLY_EXIT 1
#endif
#define ABR_TRACE_DATA_IO 0
#define ABR_HAVE_SPLIT_ASSETS 0
#define ABR_ASSET_PACK 0
#define ABR_BYPASS_UNITY_SPLASH 0
#define ABR_JNI_LOUD 0
#define ABR_POISON_FREE 0
#define ABR_GC_DISABLE 0
#if ABR_TARGET_V4_8_27809
#define ABR_HAVE_GC_BRIDGE  1
#else
#define ABR_HAVE_GC_BRIDGE  1
#endif
#define ABR_GC_BRIDGE_SIMPLE 0
extern int screen_width;
extern int screen_height;
#define LANG_AUTO 0
#define LANG_EN   1
#define LANG_ZH   2
typedef struct {
  int handheld_res;
  int docked_res;
  int target_fps;
} Config;
extern Config config;
int read_config(const char *file);
int write_config(const char *file);
#endif
