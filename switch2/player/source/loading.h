#pragma once
#include "loading_view.h"
void loading_begin(void);
void loading_stage(BootPhase phase);
int loading_visible(void);
uint64_t loading_elapsed(void);
uint32_t loading_end(void);
void loading_scene_pixels(uint32_t *pixels,uint64_t elapsed);
