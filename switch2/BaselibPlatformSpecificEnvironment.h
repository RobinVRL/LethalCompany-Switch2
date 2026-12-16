#pragma once

// Used by the generated code headers. No native Unity player is linked here.
#if !defined(__SWITCH2__) || !defined(__aarch64__)
#error "This target requires the Switch 2 ARM64 compiler flags"
#endif
#define EXPORTED_SYMBOL __attribute__((visibility("default")))
#define IMPORTED_SYMBOL
#define PLATFORM_FUTEX_NATIVE_SUPPORT 0
#define BASELIB_DEBUG_TRAP() __builtin_trap()
enum { Baselib_SystemSemaphore_PlatformSize = 4 * sizeof(void*) };
