#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include "verify_stream.h"

typedef struct {
    pthread_t reader;
    size_t offset;
    int worker;
} Trace;

static unsigned char value(size_t n) {
    return (unsigned char)((n*31) ^ (n>>9) ^ (n>>17));
}
static void check_bytes(void *context, const unsigned char *data, size_t length) {
    Trace *trace=context;
    if (!pthread_equal(trace->reader,pthread_self())) trace->worker=1;
    for (size_t i=0;i<length;i++) {
        assert(data[i]==value(trace->offset));
        trace->offset++;
    }
}
static void check(size_t bytes,int threaded) {
    FILE *file=fopen("build/tests/input-pattern.bin","wb+");
    assert(file);
    unsigned char block[8192];
    for(size_t i=0;i<bytes;){
        size_t n=bytes-i>sizeof block?sizeof block:bytes-i;
        for(size_t k=0;k<n;k++) block[k]=value(i+k);
        assert(fwrite(block,1,n,file)==n);
        i+=n;
    }
    rewind(file);
    Trace trace={pthread_self(),0,0};
    int status=verify_stream(file,check_bytes,&trace);
    assert(trace.offset==bytes);
    assert(status==threaded && trace.worker==threaded);
    fclose(file);
}
int main(void) {
    check(0,0); check(6593,0); check(524287,0);
    for(int i=0;i<4;i++) { check(4194304,1); check(4186579,1); }
    puts("PASS worker verified every byte in order, including partial, empty and repeated reads");
    return 0;
}
