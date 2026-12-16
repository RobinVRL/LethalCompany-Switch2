#pragma once

// The Unity Input System marks a recursive traversal as aggressive-inline.
// GCC rejects the recursive call under always_inline. Retain ordinary C++
// inline linkage for managed methods and leave the runtime intrinsics alone.
#include "pch-cpp.hpp"
#undef IL2CPP_MANAGED_FORCE_INLINE
#define IL2CPP_MANAGED_FORCE_INLINE inline
