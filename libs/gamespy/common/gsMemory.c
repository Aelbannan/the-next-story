///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
#include "gsMemory.h"
#include "gsPlatform.h"

typedef struct {
  void* (*malloc)(size_t size);
  void (*free)(void* ptr);
  void* (*realloc)(void* ptr, size_t size);
  void* (*memalign)(size_t boundary, size_t size);
} MemManagerCallbacks;

static void* _gsi_malloc(size_t size) { return malloc(size); }

static void _gsi_free(void* ptr) { free(ptr); }

static void* _gsi_realloc(void* ptr, size_t size) { return realloc(ptr, size); }

// no built in system memalign
static void* _gsi_memalign(size_t boundary, size_t size) {
  return calloc(size / boundary, boundary);
}

static MemManagerCallbacks memmanagercallbacks = {
    &_gsi_malloc, &_gsi_free, &_gsi_realloc, &_gsi_memalign};

// Call this to replace the memory functions with your own.
void gsiMemoryCallbacksSet(gsMallocCB p_malloc, gsFreeCB p_free,
                           gsReallocCB p_realloc, gsMemalignCB p_memalign) {
  memmanagercallbacks.malloc = p_malloc;
  memmanagercallbacks.free = p_free;
  memmanagercallbacks.realloc = p_realloc;
  memmanagercallbacks.memalign = p_memalign;
}

// These functions shunt to virtual function pointer
void* gsimalloc(size_t size) { return (*memmanagercallbacks.malloc)(size); }

void* gsirealloc(void* ptr, size_t size) {
  return (*memmanagercallbacks.realloc)(ptr, size);
}

void gsifree(void* ptr) {
  if (ptr == NULL)
    return;
  (*memmanagercallbacks.free)(ptr);
}
