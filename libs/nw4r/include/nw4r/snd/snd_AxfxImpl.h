#ifndef NW4R_SND_AXFX_IMPL_H
#define NW4R_SND_AXFX_IMPL_H
#include <nw4r/types_nw4r.h>

#include <revolution/AXFX.h>
#include <revolution/MEM.h>

namespace nw4r {
namespace snd {
namespace detail {

struct AxfxImpl {
    MEMiHeapHead* mHeap; // at 0x0
    u32 mAllocCount;     // at 0x4

    // With pointers of 64 bits the heap aligns each block to 8 bytes, not 4:
    // the 24 delay lines of the DPL2 reverb need up to 4 bytes more each.
    static const u32 HEAP_SIZE_MIN =
        MEM_FRM_HEAP_MIN_SIZE + (sizeof(void*) > 4 ? 256 : 32);

    AxfxImpl() : mHeap(NULL), mAllocCount(0) {}

    bool CreateHeap(void* pBuffer, u32 size);
    void DestroyHeap();

    u32 GetHeapTotalSize() {
        if (mHeap == NULL) {
            return 0;
        }

        return MEMGetHeapTotalSize(mHeap);
    }

    void HookAlloc(AXFXAllocHook* pAllocHook, AXFXFreeHook* pFreeHook);
    u32 RestoreAlloc(AXFXAllocHook allocHook, AXFXFreeHook freeHook);

    static void* Alloc(size_t size);
    static void Free(void* pBlock);

    static AxfxImpl* mCurrentFx;
    static u32 mAllocatedSize;
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
