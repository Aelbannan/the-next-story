#include <nw4r/snd.h>
#include <nw4r/ut.h>

#include <revolution/OS.h>

namespace nw4r {
namespace snd {
namespace detail {

SoundThread::SoundThread() : mStackEnd(NULL), mCreateFlag(false), mPauseFlag(false) {
    OSInitMessageQueue(&mMsgQueue, mMsgBuffer, MSG_QUEUE_CAPACITY);
    OSInitThreadQueue(&mThreadQueue);
    OSInitMutex(&mMutex);
}

SoundThread& SoundThread::GetInstance() {
    static SoundThread instance;
    return instance;
}

bool SoundThread::Create(s32 priority, void* pStack, u32 stackSize) {
    if (mCreateFlag) {
        return true;
    }

    mCreateFlag = true;
    mStackEnd = pStack;

    BOOL success = OSCreateThread(&mThread, SoundThreadFunc, &GetInstance(),
                                  static_cast<u8*>(pStack) + stackSize,
                                  stackSize, priority, 0);

    if (success) {
        OSResumeThread(&mThread);
    }

    return success;
}

void SoundThread::Shutdown() {
    if (!mCreateFlag) {
        return;
    }

    OSJamMessage(&GetInstance().mMsgQueue,
                 reinterpret_cast<OSMessage>(MSG_SHUTDOWN), OS_MSG_BLOCKING);

    OSJoinThread(&mThread, NULL);
    mCreateFlag = false;
}

void SoundThread::AxCallbackProc() {
    if (!mPauseFlag) {
        OSSendMessage(&mMsgQueue, reinterpret_cast<OSMessage>(MSG_AX_CALLBACK),
                      0);
    }

    NW4R_UT_LINKLIST_FOREACH_SAFE (it, mPlayerCallbackList,
                                   { it->OnUpdateVoiceSoundThread(); })

    VoiceManager::GetInstance().NotifyVoiceUpdate();
}

void SoundThread::AxCallbackFunc() {
    GetInstance().AxCallbackProc();
}

void SoundThread::SoundThreadProc() {
    AxManager::GetInstance().RegisterCallback(&mAxCallbackNode, AxCallbackFunc);

    OSMessage msg;
    while (true) {
        OSReceiveMessage(&mMsgQueue, &msg, OS_MSG_BLOCKING);

        if (reinterpret_cast<uintptr_t>(msg) == MSG_AX_CALLBACK) {
            FrameProcess();
        } else if (reinterpret_cast<uintptr_t>(msg) == MSG_SHUTDOWN) {
            break;
        }
    }

    NW4R_UT_LINKLIST_FOREACH_SAFE (it, mPlayerCallbackList,
                                   { it->OnShutdownSoundThread(); })

    AxManager::GetInstance().UnregisterCallback(&mAxCallbackNode);
}

void* SoundThread::SoundThreadFunc(void* pArg) {
    SoundThread* p = static_cast<SoundThread*>(pArg);
    p->SoundThreadProc();
    return NULL;
}

void SoundThread::RegisterPlayerCallback(PlayerCallback* pCallback) {
    ut::detail::AutoLock<OSMutex> lock(mMutex);
    mPlayerCallbackList.PushBack(pCallback);
}

void SoundThread::UnregisterPlayerCallback(PlayerCallback* pCallback) {
    ut::detail::AutoLock<OSMutex> lock(mMutex);
    mPlayerCallbackList.Erase(pCallback);
}

void SoundThread::FrameProcess() {
    ut::detail::AutoLock<OSMutex> lock(mMutex);

    NW4R_UT_LINKLIST_FOREACH_SAFE (it, mSoundFrameCallbackList,
                                   { it->OnBeginSoundFrame(); })

    u32 start = OSGetTick();
    {
        AxVoiceManager::GetInstance().FreeAllReservedAxVoice();
        AxManager::GetInstance().Update();

        NW4R_UT_LINKLIST_FOREACH_SAFE (it, mPlayerCallbackList,
                                       { it->OnUpdateFrameSoundThread(); })

        ChannelManager::GetInstance().UpdateAllChannel();

        (void)Util::CalcRandom();
        VoiceManager::GetInstance().UpdateAllVoices();
    }
    mProcessTick = OSGetTick() - start;

    NW4R_UT_LINKLIST_FOREACH_SAFE (it, mSoundFrameCallbackList,
                                   { it->OnEndSoundFrame(); })
}

} // namespace detail
} // namespace snd
} // namespace nw4r
