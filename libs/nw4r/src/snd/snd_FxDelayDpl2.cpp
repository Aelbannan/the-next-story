#include <nw4r/snd.h>
#include <nw4r/ut.h>
#include <nw4r/snd/snd_FxDelayDpl2.h>

namespace nw4r {
namespace snd {

FxDelayDpl2::FxDelayDpl2() : mIsActive(false) {
    detail::FxDelayParam param;
    SetParam(param);
}

u32 FxDelayDpl2::GetRequiredMemSize() {
    u32 mono = (AXFXDelayExpGetMemSize(&mMono) + 135) & ~31U;
    u32 dpl2 = (AXFXDelayExpGetMemSizeDpl2(&mDpl2) + 135) & ~31U;
    return (dpl2 < mono) ? mono : dpl2;
}

bool FxDelayDpl2::AssignWorkBuffer(void* pBuffer, u32 size) {
    return mImpl.CreateHeap(pBuffer, size);
}

void FxDelayDpl2::ReleaseWorkBuffer() {
    mImpl.DestroyHeap();
}

bool FxDelayDpl2::StartUp() {
    // Retail inlines GetRequiredMemSize() here (the two AXFX bls appear in
    // the StartUp body), so call it and let MWCC inline the same shape; the
    // max value then flows from the inlined return in r3 like retail.
    u32 memSize = GetRequiredMemSize();

    if (memSize > mImpl.GetHeapTotalSize()) {
        return false;
    }

    AXFXAllocHook allocHook;
    AXFXFreeHook freeHook;

    BOOL success;
    if (detail::AxManager::GetInstance().GetOutputMode() == OUTPUT_MODE_DPL2) {
        mOutputMode = MODE_DPL2;
        mImpl.HookAlloc(&allocHook, &freeHook);
        success = AXFXDelayExpInitDpl2(&mDpl2);
        mImpl.RestoreAlloc(allocHook, freeHook);
        (void)AXFXDelayExpGetMemSizeDpl2(&mDpl2);         // debug leftover
    } else {
        mOutputMode = MODE_NORMAL;
        mImpl.HookAlloc(&allocHook, &freeHook);
        success = AXFXDelayExpInit(&mMono);
        mImpl.RestoreAlloc(allocHook, freeHook);
        (void)AXFXDelayExpGetMemSize(&mMono);     // debug leftover
    }

    mIsActive = true;
    return success;
}

void FxDelayDpl2::Shutdown() {
    if (!mIsActive) {
        return;
    }

    mIsActive = false;

    AXFXAllocHook allocHook;
    AXFXFreeHook freeHook;
    mImpl.HookAlloc(&allocHook, &freeHook);

    if (mOutputMode == MODE_DPL2) {
        AXFXDelayExpShutdownDpl2(&mDpl2);
    } else {
        AXFXDelayExpShutdown(&mMono);
    }

    mImpl.RestoreAlloc(allocHook, freeHook);
}

bool FxDelayDpl2::SetParam(const detail::FxDelayParam& rParam) {
    // Register-allocation-sensitive: MWCC assigns callee-saved locals in reverse
    // declaration order (last-declared live local -> lowest r30/r31), so `memSize`
    // (mono) is declared before `changed` to land mono in r31 and changed in r30.
    // The heap-total is read through named `pHeap`/`total` locals so the DPL2
    // memsize (`required`) keeps the call-return register r3 (matches retail).
    u32 memSize;
    u32 required;

    mParam.delay = rParam.delay;
    mParam.feedback = rParam.feedback;
    mParam.outGain = rParam.outGain;
    mParam.delayTimeMax = rParam.delayTimeMax;
    mParam.iir = rParam.iir;

    // Clamp delayTimeMax: max(x, minDelay)
    f32 clampedMax = ut::Max(rParam.delayTimeMax, 0.04f);
    bool changed = (clampedMax != mMono.delayTimeMax);
    mDpl2.delayTimeMax = clampedMax;
    mMono.delayTimeMax = clampedMax;

    // Clamp delayTime into [minDelay, delayTimeMax]
    f32 clampedDelay = ut::Clamp(rParam.delay, 0.04f, rParam.delayTimeMax);
    mDpl2.delayTime = clampedDelay;
    mMono.delayTime = clampedDelay;

    // Clamp feedback to [maxFeedback]
    f32 clampedFeedback = ut::Clamp(rParam.feedback, 0.0f, 0.99f);
    mDpl2.feedback = clampedFeedback;
    mMono.feedback = clampedFeedback;

    // Clamp iir to [1, max]
    f32 clampedIir = ut::Clamp(rParam.iir, 0.0f, 1.0f);
    mDpl2.iir = clampedIir;
    mMono.iir = clampedIir;

    // Clamp outGain to [1, max]
    f32 clampedOutGain = ut::Clamp(rParam.outGain, 0.0f, 1.0f);
    mDpl2.outGain = clampedOutGain;
    mMono.outGain = clampedOutGain;

    mMono.busIn = NULL;
    mMono.busOut = NULL;
    mMono.sendGain = 0.0f;
    mDpl2.busIn = NULL;
    mDpl2.busOut = NULL;
    mDpl2.sendGain = 0.0f;

    if (!mIsActive) {
        return true;
    }

    memSize = (AXFXDelayExpGetMemSize(&mMono) + 135) & ~31U;
    required =
        (AXFXDelayExpGetMemSizeDpl2(&mDpl2) + 135) & ~31U;
    if (required < memSize) {
        required = memSize;
    }

    u32 total;
    MEMiHeapHead* pHeap = mImpl.mHeap;
    if (pHeap == NULL) {
        total = 0;
    } else {
        total = (u32)MEMGetHeapTotalSize(pHeap);
    }
    if (required > total) {
        return false;
    }

    BOOL success;
    if (changed) {
        AXFXAllocHook allocHook;
        AXFXFreeHook freeHook;
        mImpl.HookAlloc(&allocHook, &freeHook);

        if (mOutputMode == MODE_DPL2) {
            success = AXFXDelayExpSettingsDpl2(&mDpl2);
        } else {
            success = AXFXDelayExpSettings(&mMono);
        }

        mImpl.RestoreAlloc(allocHook, freeHook);
    } else if (mOutputMode == MODE_DPL2) {
        success = AXFXDelayExpSettingsUpdateDpl2(&mDpl2);
    } else {
        success = AXFXDelayExpSettingsUpdate(&mMono);
    }

    return success;
}

void FxDelayDpl2::UpdateBuffer(int channels, void** ppBuffer, u32 size,
                               SampleFormat format, f32 sampleRate,
                               OutputMode mode) {
#pragma unused(channels)
#pragma unused(size)
#pragma unused(format)
#pragma unused(sampleRate)

    if (!mIsActive) {
        return;
    }

    bool isDpl2 = (mode == OUTPUT_MODE_DPL2);
    if (isDpl2 != mOutputMode) {
        return;
    }

    if (mOutputMode == MODE_DPL2) {
        AXFX_BUS_DPL2 buf;
        buf.left = (s32*)ppBuffer[0];
        buf.right = (s32*)ppBuffer[1];
        buf.left_surround = (s32*)ppBuffer[2];
        buf.right_surround = (s32*)ppBuffer[3];
        AXFXDelayExpCallbackDpl2(&buf, &mDpl2);
    } else {
        AXFX_BUS buf;
        buf.left = (s32*)ppBuffer[0];
        buf.right = (s32*)ppBuffer[1];
        buf.surround = (s32*)ppBuffer[2];
        AXFXDelayExpCallback(&buf, &mMono);
    }
}

void FxDelayDpl2::OnChangeOutputMode() {
    int isDpl2 =
        detail::AxManager::GetInstance().GetOutputMode() == OUTPUT_MODE_DPL2;
    if (mOutputMode == isDpl2) {
        return;
    }

    Shutdown();
    StartUp();
}

} // namespace snd
} // namespace nw4r