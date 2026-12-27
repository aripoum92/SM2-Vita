#pragma once
#include <cstdlib>
#include <malloc.h>
using SceClibMspace = void*;
inline SceClibMspace sceClibMspaceCreate(void* p, unsigned) { return p; }
inline void* sceClibMspaceMalloc(SceClibMspace, unsigned n) { return std::malloc(n); }
inline void sceClibMspaceFree(SceClibMspace, void* p) { std::free(p); }
inline unsigned sceClibMspaceMallocUsableSize(void* p) { return unsigned(malloc_usable_size(p)); }
