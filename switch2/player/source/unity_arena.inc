/* Shared by the loader and its host-side reservation tests. See ../LICENSE. */
// caller holds g_mmap_lock.
// Returns the mapped base and writes the number of bytes ACTUALLY reserved
// (in-arena) to *got. For big alignment over-maps (Unity reserves block+align,
// then munmaps the unaligned head/tail), the request is much larger than the
// ~256MB block Unity actually keeps. Normally we reserve the whole over-map and
// let the tail-munmap give it back. But for the LAST 256MB slot the full over-map
// runs past the arena end, so a plain "need contiguous pages" search fails even
// though the kept block fits. In that case we reserve only [slot, arena_end) -- the
// kept block lives there; Unity's tail-munmap targets addresses beyond our arena
// and is a harmless no-op. This removes the transient peak so each block costs
// exactly its 256MB slot (floor(arena/256MB) blocks fit, no 2x headroom needed).
static void *mmap_arena_alloc_locked(size_t len, size_t *got) {
  size_t need = (len + MMAP_PAGE - 1) / MMAP_PAGE;
  if (!need) need = 1;
  if (len >= MMAP_BIG_THRESH) {
    const size_t step = MMAP_BIG_ALIGN / MMAP_PAGE;   // 256MB in pages
    size_t kept = need > step ? need - step : need;   // pages Unity actually keeps
    // pass 1: full over-map fits within the arena (normal case for all but the last slot)
    for (size_t i = 0; i + need <= mmap_pages; i += step) {
      size_t run = 0;
      while (run < need && !mmap_used[i + run]) run++;
      if (run == need) {
        for (size_t k = 0; k < need; k++) mmap_used[i + k] = 1;
        mmap_runlen[i] = (uint32_t)need;
        arena_ev(1, i, need);
        *got = need * MMAP_PAGE;
        return mmap_arena + i * MMAP_PAGE;
      }
    }
    // pass 2: tail slot -- the over-map would spill past the arena end, but the kept
    // block fits in [slot, arena_end). Reserve only that; the spill is trimmed away.
    for (size_t i = 0; i < mmap_pages; i += step) {
      if (i + need <= mmap_pages) continue;          // handled by pass 1
      size_t avail = mmap_pages - i;
      if (avail < kept) continue;                    // kept block wouldn't fit
      size_t run = 0;
      while (run < avail && !mmap_used[i + run]) run++;
      if (run == avail) {
        for (size_t k = 0; k < avail; k++) mmap_used[i + k] = 1;
        mmap_runlen[i] = (uint32_t)avail;
        arena_ev(1, i, avail);
        *got = avail * MMAP_PAGE;                     // only the in-arena portion
        return mmap_arena + i * MMAP_PAGE;
      }
    }
  } else {
    for (size_t i = 0; i + need <= mmap_pages; ) {
      size_t run = 0;
      while (run < need && !mmap_used[i + run]) run++;
      if (run == need) {
        for (size_t k = 0; k < need; k++) mmap_used[i + k] = 1;
        mmap_runlen[i] = (uint32_t)need;
        arena_ev(1, i, need);
        *got = need * MMAP_PAGE;
        return mmap_arena + i * MMAP_PAGE;
      }
      i += run + 1;
    }
  }
  *got = 0;
  return NULL;
}

/* Release pages, but NEVER past the end of the allocation being freed.
 *
 * The old version cleared ceil(len/PAGE) bits from wherever the caller pointed,
 * trusting the caller's length. Two ways that frees somebody else's pages:
 *
 *   - a munmap longer than we reserved. The big-allocation pass 2 truncates to
 *     what fits in the arena and returns a smaller *got, so the caller's own
 *     length is legitimately larger than the run.
 *   - a munmap of a sub-range that runs past the end of its own allocation.
 *
 * Either way the neighbouring run's pages go back on the free list while it is
 * still live; the next mmap hands them out and the MAP_ANONYMOUS memset() zeroes
 * whatever was there. An object header zeroed that way reads klass == 0, which
 * is the ModeSelect crash exactly. */
static unsigned g_arena_free_clamped = 0;
static unsigned g_unity_trims = 0;

static void mmap_arena_free(void *addr, size_t len) {
  if (!mmap_arena || (uint8_t *)addr < mmap_arena) return;
  size_t off = (uint8_t *)addr - mmap_arena;
  if (!len || off >= mmap_usable || off % MMAP_PAGE) return;
  size_t first = off / MMAP_PAGE;
  size_t cnt   = 1 + (len - 1) / MMAP_PAGE;
  size_t asked = cnt;
  unsigned trim = 0;
  mutexLock(&g_mmap_lock);
  /* Unity requests (size + alignment - one page), then unmaps unused
   * alignment space. Our base is already aligned. Split the run only if
   * the caller returns the exact suffix of a matching live reservation.
   * The last, shortened arena slot has no suffix inside the arena. */
  const size_t block = MMAP_BIG_ALIGN / MMAP_PAGE;
  if (!mmap_runlen[first] && first >= block && first % block == 0 &&
      len == MMAP_BIG_ALIGN - MMAP_PAGE && cnt <= mmap_pages - first &&
      mmap_runlen[first - block] == block + cnt) {
    mmap_runlen[first - block] = (uint32_t)block;
    mmap_runlen[first] = (uint32_t)cnt;
    trim = ++g_unity_trims;
  }
  if (!mmap_runlen[first]) {
    /* Not the start of any allocation. Round 112 clamped only at the far end, so
     * a free landing MID-RUN still released everything from there to the next
     * run start -- the tail of a live allocation. Those pages went back on the
     * list, the next mmap took them, and the MAP_ANONYMOUS memset punched a
     * zeroed hole INSIDE memory the owner was still using.
     *
     * That is what the round-113 dump showed: the faulting object and a
     * perfectly valid one 107 KB away were in the SAME 869-page run, the page
     * marked RESERVED. A live allocation with a hole in it.
     *
     * Refuse. Address space leaks (192 MB arena, ~42 MB in use) and that costs
     * nothing; handing out live memory costs a crash. */
    const int mid = mmap_used[first] ? 1 : 0;
    mutexUnlock(&g_mmap_lock);
    if (mid) {
      static unsigned n = 0;
      if (++n <= 8)
        debugLogNote("[mmap] arena free REFUSED at %p (+%u KB): mid-run, not an "
                     "allocation start -- would have freed a live range (#%u)\n",
                     addr, (unsigned)(off >> 10), n);
    }
    return;
  }
  if (cnt > mmap_runlen[first]) cnt = mmap_runlen[first];
  mmap_runlen[first] = 0;
  size_t done = 0;
  for (size_t k = 0; k < cnt && first + k < mmap_pages; k++) {
    /* a run length recorded mid-way means a DIFFERENT allocation starts here */
    if (k && mmap_runlen[first + k]) break;
    mmap_used[first + k] = 0;
    done++;
  }
  arena_ev(2, first, done);
  const int clamped = (done < asked);
  if (clamped) g_arena_free_clamped++;
  mutexUnlock(&g_mmap_lock);
  if (trim && trim <= 12)
    debugLogNote("[mmap] Unity pool #%u retained %zu pages, returned %zu pages\n",
                 trim, block, done);
  if (clamped && g_arena_free_clamped <= 8)
    debugLogNote("[mmap] arena free CLAMPED at %p: caller asked %zu pages, run owns %zu "
                 "-- the rest belong to a live allocation (#%u)\n",
                 addr, asked, done, g_arena_free_clamped);
}

