#pragma once
#include <stdint.h>
typedef enum { BOOT_FILES, BOOT_LIBRARIES, BOOT_UNITY, BOOT_GAME, BOOT_GRAPHICS, BOOT_MENU, BOOT_COUNT } BootPhase;
void boot_view_draw(uint32_t *pixels, unsigned stride, const uint32_t *icon,
                    unsigned width, unsigned height, BootPhase phase, uint64_t elapsed, uint64_t in_stage);
