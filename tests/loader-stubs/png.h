#pragma once
typedef struct { unsigned width,height,version,format; } png_image;
#define PNG_IMAGE_VERSION 1
#define PNG_FORMAT_RGBA 1
#define png_image_begin_read_from_memory(...) 0
#define png_image_finish_read(...) 0
#define png_image_free(p) (void)(p)
