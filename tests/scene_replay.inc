static uint8_t *reserve(size_t bytes, size_t *got) {
    mutexLock(&g_mmap_lock);
    uint8_t *p = mmap_arena_alloc_locked(bytes, got);
    mutexUnlock(&g_mmap_lock);
    return p;
}

/* 0.1.10: one virtual pool, eight heap pools, small allocations,
 * seven more heap pools and a failed sixteenth heap pool on ship load.
 * Exercise four further pools for headroom beyond the trace. */
static int replay_scene_change(void) {
    uint8_t *p[20], *small[5];
    const size_t chunks[5]={0x1d3000,3392*1024,1416*1024,1888*1024,12824*1024};
    size_t got;
    unsigned n=0;
    for (unsigned i=0;i<20;i++) {
        if(i==8 || i==10 || i==12 || i==15) {
            unsigned add=(i==12)?2:1;
            while(add--) {
                small[n]=reserve(chunks[n], &got);
                CHECK(small[n] && got==chunks[n]);
                ++n;
            }
        }
        p[i]=reserve(2*MMAP_BIG_ALIGN-MMAP_PAGE,&got);
        if (!p[i]) debugLogNote("Failed heap pool #%u\n",i+1);
        CHECK(p[i]);
        CHECK(got>=MMAP_BIG_ALIGN && !((uintptr_t)p[i]%MMAP_BIG_ALIGN));
        mmap_arena_free(p[i]+MMAP_BIG_ALIGN,MMAP_BIG_ALIGN-MMAP_PAGE);
        for(unsigned j=0;j<i;j++) CHECK(p[i]!=p[j]);
    }
    for(unsigned i=0;i<n;i++) {
        CHECK(mmap_runlen[(small[i]-mmap_arena)/MMAP_PAGE]==chunks[i]/MMAP_PAGE);
        mmap_arena_free(small[i],chunks[i]);
    }
    for(unsigned i=0;i<20;i++) mmap_arena_free(p[i],MMAP_BIG_ALIGN);
    return 0;
}

