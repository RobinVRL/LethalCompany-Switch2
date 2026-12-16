#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef unsigned u32, Result;
typedef int Thread, Framebuffer, NWindow, Mutex;
#define R_FAILED(rc) ((rc)!=0)
#define R_SUCCEEDED(rc) ((rc)==0)
#define PIXEL_FORMAT_RGBA_8888 1
static inline uint64_t armTicksToNs(uint64_t t){return t;}
static inline uint64_t armGetSystemTick(void){return 0;}
void svcSleepThread(uint64_t);
void mutexLock(Mutex*);
void mutexUnlock(Mutex*);
NWindow *nwindowGetDefault(void);
Result nwindowReleaseVi2Layer(NWindow*);
Result framebufferCreate(Framebuffer*,NWindow*,u32,u32,u32,u32);
Result framebufferMakeLinear(Framebuffer*);
void framebufferClose(Framebuffer*);
void *framebufferBegin(Framebuffer*,u32*);
void framebufferEnd(Framebuffer*);
Result threadCreate(Thread*,void(*)(void*),void*,void*,size_t,int,int);
Result threadStart(Thread*);
void threadWaitForExit(Thread*);
void threadClose(Thread*);
