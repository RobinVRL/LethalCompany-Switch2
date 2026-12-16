#include "verify_stream.h"
#include <pthread.h>
#ifdef __SWITCH2__
#include <switch.h>
#include "util.h"
#endif

/* One SD reader, one SHA worker. The reader owns the alternate buffer
 * while the worker hashes a block. Publishing count zero ends the job. */
static unsigned char blocks[2][512*1024] __attribute__((aligned(64)));
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t changed;
    StreamConsume consume;
    void *context;
    const unsigned char *data;
    size_t count;
    unsigned reader_core;
} StreamJob;

static void *hash_worker(void *arg) {
    StreamJob *job=arg;
#ifdef __SWITCH2__
    /* Prefer a different core from the reader, retaining the whole
     * permitted process mask. Keep default scheduling if unsupported. */
    u64 allowed=0;
    if (R_SUCCEEDED(svcGetInfo(&allowed,InfoType_CoreMask,CUR_PROCESS_HANDLE,0)) &&
        job->reader_core<64) {
        u64 others=allowed & ~(1ull<<job->reader_core);
        if (others) {
            int ideal=__builtin_ctzll(others);
            Result rc=svcSetThreadCoreMask(CUR_THREAD_HANDLE,ideal,allowed);
            debugPrintf("[loader] reader core=%u hash preferred core=%d rc=%x\n",
                        job->reader_core,ideal,rc);
        }
    }
#endif
    pthread_mutex_lock(&job->lock);
    for (;;) {
        while (!job->data) pthread_cond_wait(&job->changed,&job->lock);
        if (!job->count) break;
        pthread_mutex_unlock(&job->lock);
        job->consume(job->context,job->data,job->count);
        pthread_mutex_lock(&job->lock);
        job->data=NULL;
        pthread_cond_signal(&job->changed);
    }
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

int verify_stream(FILE *file, StreamConsume consume, void *context) {
    StreamJob job={.consume=consume,.context=context};
    pthread_t worker;
    size_t count=fread(blocks[0],1,sizeof blocks[0],file);
    if (count<sizeof blocks[0]) {
        if (count) consume(context,blocks[0],count);
        return ferror(file)?-1:0;
    }
    if (pthread_mutex_init(&job.lock,NULL)!=0) goto serial;
    if (pthread_cond_init(&job.changed,NULL)!=0) {
        pthread_mutex_destroy(&job.lock);
        goto serial;
    }
#ifdef __SWITCH2__
    job.reader_core=svcGetCurrentProcessorNumber();
#endif
    if (pthread_create(&worker,NULL,hash_worker,&job)!=0) {
        pthread_cond_destroy(&job.changed);
        pthread_mutex_destroy(&job.lock);
        goto serial;
    }
    unsigned current=0;
    for (;;) {
        pthread_mutex_lock(&job.lock);
        while (job.data) pthread_cond_wait(&job.changed,&job.lock);
        job.data=blocks[current];
        job.count=count;
        pthread_cond_signal(&job.changed);
        pthread_mutex_unlock(&job.lock);
        if (!count) break;
        current^=1;
        count=fread(blocks[current],1,sizeof blocks[current],file);
    }
    pthread_join(worker,NULL);
    pthread_cond_destroy(&job.changed);
    pthread_mutex_destroy(&job.lock);
    return ferror(file)?-1:1;

serial:
    do {
        consume(context,blocks[0],count);
        count=fread(blocks[0],1,sizeof blocks[0],file);
    } while (count);
    return ferror(file)?-1:0;
}
