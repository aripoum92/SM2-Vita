#pragma once
using SceSize = unsigned;
using SceUID = int;
enum { SCE_KERNEL_CPU_MASK_USER_1 = 0x20000, SCE_KERNEL_CPU_MASK_USER_2 = 0x40000 };
int sceKernelCreateThread(const char*, int (*)(SceSize, void*), int, unsigned, unsigned, int, const void*);
int sceKernelStartThread(int, SceSize, void*);
int sceKernelWaitThreadEnd(int, int*, unsigned*);
int sceKernelDelayThread(unsigned);
int sceKernelCreateSema(const char*, unsigned, int, int, const void*);
int sceKernelSignalSema(int, int);
int sceKernelWaitSema(int, int, unsigned*);
inline int sceKernelExitDeleteThread(int c) { return c; }
struct SceKernelLwMutexWork { int x[8]; };
inline int sceKernelCreateLwMutex(SceKernelLwMutexWork*, const char*, unsigned, int, const void*) { return 0; }
inline int sceKernelLockLwMutex(SceKernelLwMutexWork*, int, unsigned*) { return 0; }
inline int sceKernelUnlockLwMutex(SceKernelLwMutexWork*, int) { return 0; }
int sceKernelGetThreadId();
