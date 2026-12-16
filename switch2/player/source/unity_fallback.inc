/* Host heap mappings. Shared with the native tests. See ../LICENSE. */
#define MMAP_FALLBACK_MAX 4096
typedef struct {
  void *backing;        /* original heap pointer, never moved by realloc */
  size_t bytes;
  uint8_t *live;
  size_t length;
} FallbackMap;
static FallbackMap g_fb[MMAP_FALLBACK_MAX];
static int   g_fb_n = 0;
static size_t g_fb_bytes = 0;
static Mutex g_fb_lock;

static void *mmap_fallback(size_t length, int flags, int fd, long offset) {
  /* Unity rounds the mapping up to the next pool boundary, then releases
   * both ends. Its request already includes the necessary alignment slack. */
  void *q = memalign(MMAP_PAGE, length);
  if (!q) return NULL;
  long got = 0;
  if (flags & BIONIC_MAP_ANONYMOUS) {
    memset(q, 0, length);
  } else {
    if (fd >= 0) {
      long cur = lseek(fd, 0, SEEK_CUR);
      if (lseek(fd, offset, SEEK_SET) >= 0)
        while ((size_t)got < length) { long r = read(fd, (char *)q + got, length - got); if (r <= 0) break; got += r; }
      if (cur >= 0) lseek(fd, cur, SEEK_SET);
    }
    if ((size_t)got < length) memset((char *)q + got, 0, length - got);
  }
  mutexLock(&g_fb_lock);
  if (g_fb_n == MMAP_FALLBACK_MAX) {
    mutexUnlock(&g_fb_lock);
    free(q);
    return NULL;
  }
  g_fb[g_fb_n++] = (FallbackMap){q, length, q, length};
  g_fb_bytes += length;
  const size_t total = g_fb_bytes;
  mutexUnlock(&g_fb_lock);
  debugPrintf("[mmap] fallback %u KB -> %p  anon=%d fd=%d off=0x%lx got=%ld (total %u MB)\n",
              (unsigned)(length >> 10), q, !!(flags & BIONIC_MAP_ANONYMOUS), fd, offset, got,
              (unsigned)(total >> 20));
  return q;
}

/* Trimming a mapping changes its live span, never the heap address.
 * A shrinking realloc may move the backing even on success. */
static int mmap_fallback_free(void *addr, size_t len) {
  mutexLock(&g_fb_lock);
  for (int i = 0; i < g_fb_n; i++) {
    FallbackMap *m = &g_fb[i];
    const uintptr_t off = (uintptr_t)addr - (uintptr_t)m->live;
    if (off >= m->length) continue;
    if (!off && len >= m->length) {
      void *backing = m->backing;
      g_fb_bytes -= m->bytes;
      *m = g_fb[--g_fb_n];
      mutexUnlock(&g_fb_lock);
      free(backing);
      return 1;
    }
    if (!off) {
      m->live += len;
      m->length -= len;
    } else if (len == m->length - off) {
      m->length = off;
    }
    mutexUnlock(&g_fb_lock);
    return 1;
  }
  mutexUnlock(&g_fb_lock);
  return 0;
}
