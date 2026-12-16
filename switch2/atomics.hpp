#pragma once
#include <Baselib.h>
// Baselib's AArch64 seq_cst fallback uses acq_rel plus a fence. A failed
// compare-exchange is only a load, so GCC requires acquire for this case.
// Limit the adjustment to the Baselib header. Keep its explicit fence.
#define __atomic_compare_exchange(p, expected, value, weak, success, failure) \
    __atomic_compare_exchange(p, expected, value, weak, success, \
        ((failure) == __ATOMIC_ACQ_REL ? __ATOMIC_ACQUIRE : (failure)))
#include <C/Baselib_Atomic.h>
#undef __atomic_compare_exchange
