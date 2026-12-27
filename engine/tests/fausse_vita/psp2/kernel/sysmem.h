#pragma once
enum { SCE_KERNEL_MEMBLOCK_TYPE_USER_RW = 0x0C20D060 };
inline int sceKernelAllocMemBlock(const char*, int, unsigned, void*) { return 1; }
inline int sceKernelGetMemBlockBase(int, void** p) { static char rien[16]; *p = rien; return 0; }
