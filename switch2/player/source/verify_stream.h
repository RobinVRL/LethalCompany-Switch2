#pragma once
#include <stddef.h>
#include <stdio.h>
typedef void (*StreamConsume)(void *context, const unsigned char *bytes, size_t count);
/* Single caller at startup. Returns 1 if pipelined, 0 if serial, -1 on I/O error. */
int verify_stream(FILE *file, StreamConsume consume, void *context);
