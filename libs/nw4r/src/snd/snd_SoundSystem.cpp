#include <nw4r/snd.h>

#include <revolution/AX.h>
#include <revolution/OS.h>
#include <revolution/SC.h>

const char* NW4R_SND_Version_ =
    "<< NW4R    - SND \tfinal   build: Jun  9 2009 03:24:56 (0x4302_145) >>";

namespace nw4r {
namespace snd {

namespace {
bool sInitialized;
}

int SoundSystem::sMaxVoices;

extern "C" {
// Real name from the owning header: SoundSystem::sTaskThread.
detail::TaskThread sTaskThread;
}

void SoundSystem::InitSoundSystem(s32 soundThreadPriority,
                                  s32 dvdThreadPriority) {
    SoundSystemParam param;
    param.soundThreadPriority = soundThreadPriority;
    param.soundThreadStackSize = 0x4000;
    param.dvdThreadPriority = dvdThreadPriority;
    param.dvdThreadStackSize = DEFAULT_DVD_THREAD_STACK_SIZE;

    // 0x155E0 bytes on the console. The objects hold pointers and are larger on
    // a 64-bit host, so the size follows from what InitSoundSystem carves off.
    static const u32 WORK_SIZE =
        DEFAULT_DVD_THREAD_STACK_SIZE + DEFAULT_SOUND_THREAD_STACK_SIZE +
        detail::AxVoiceManager::WORK_SIZE_MAX +
        AX_VOICE_MAX * sizeof(detail::Voice) +
        (AX_VOICE_MAX + 1) * detail::ChannelManager::CHANNEL_WORK_SIZE;
    ALIGN(32) static char defaultSoundSystemWork[ROUND_UP(WORK_SIZE, 32)];
    InitSoundSystem(param, defaultSoundSystemWork,
                    sizeof(defaultSoundSystemWork));
}

void SoundSystem::InitSoundSystem(const SoundSystemParam& rParam, void* pWork,
                                  u32 workSize) {

    if (sInitialized) {
        return;
    }

    // Lay out the work memory: the stacks of the two threads, then the objects
    // of the three managers, each part aligned for what it holds. This comes
    // before anything is set up, so that a buffer that is too small leaves no
    // half of a sound system behind.
    const s32 maxVoices = AXGetMaxVoices();
    const u32 axVoiceSize =
        detail::AxVoiceManager::GetInstance().GetRequiredMemSize(maxVoices);
    const u32 voiceSize =
        detail::VoiceManager::GetInstance().GetRequiredMemSize(maxVoices);
    const u32 channelSize =
        detail::ChannelManager::GetInstance().GetRequiredMemSize(maxVoices);

    // In 64 bits, as the caller chooses the sizes of the stacks
    const u64 WORK_ALIGN = 8;
    const u64 dvdStackPos =
        ROUND_UP((u64)(uintptr_t)pWork, WORK_ALIGN) - (uintptr_t)pWork;
    const u64 soundStackPos =
        ROUND_UP(dvdStackPos + rParam.dvdThreadStackSize, WORK_ALIGN);
    const u64 axVoicePos =
        ROUND_UP(soundStackPos + rParam.soundThreadStackSize, WORK_ALIGN);
    const u64 voicePos = ROUND_UP(axVoicePos + axVoiceSize, WORK_ALIGN);
    const u64 channelPos = ROUND_UP(voicePos + voiceSize, WORK_ALIGN);
    const u64 requiredSize = channelPos + channelSize;

    if (pWork == NULL || requiredSize > workSize) {
        OSReport("nw4r: the sound system needs %llu bytes of work memory, but "
                 "has %u. There will be no sound.\n",
                 static_cast<unsigned long long>(requiredSize),
                 pWork != NULL ? workSize : 0);
        return;
    }

    sInitialized = true;

    OSRegisterVersion(NW4R_SND_Version_);

    detail::AxManager::GetInstance().Init();

    SCInit();
    while (SCCheckStatus() == SC_STATUS_BUSY) {
        ;
    }

    switch (SCGetSoundMode()) {
    case SC_SND_MONO: {
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_MONO);
        break;
    }

    case SC_SND_STEREO: {
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_STEREO);
        break;
    }

    case SC_SND_SURROUND: {
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_DPL2);
        break;
    }

    default: {
        detail::AxManager::GetInstance().SetOutputMode(OUTPUT_MODE_STEREO);
        break;
    }
    }

    detail::RemoteSpeakerManager::GetInstance().Setup();

    u8* pBase = static_cast<u8*>(pWork);

    SoundSystem::sMaxVoices = maxVoices;

    detail::AxVoiceManager::GetInstance().Setup(pBase + axVoicePos,
                                                axVoiceSize);
    detail::VoiceManager::GetInstance().Setup(pBase + voicePos, voiceSize);
    detail::ChannelManager::GetInstance().Setup(pBase + channelPos,
                                                channelSize);

    // Initialize the sequence player subsystem before creating threads
    detail::SeqPlayer::InitSeqPlayer();

    sTaskThread.Create(rParam.dvdThreadPriority, pBase + dvdStackPos,
                       rParam.dvdThreadStackSize);

    detail::SoundThread::GetInstance().Create(rParam.soundThreadPriority,
                                              pBase + soundStackPos,
                                              rParam.soundThreadStackSize);
}

void SoundSystem::ShutdownSoundSystem() {
    if (!sInitialized) {
        return;
    }

    detail::SoundThread::GetInstance().Shutdown();
    detail::TaskManager::GetInstance().CancelAllTask();
    sTaskThread.Destroy();

    detail::RemoteSpeakerManager::GetInstance().Shutdown();
    detail::ChannelManager::GetInstance().Shutdown();
    detail::VoiceManager::GetInstance().Shutdown();
    detail::AxVoiceManager::GetInstance().Shutdown();
    detail::AxManager::GetInstance().Shutdown();

    sInitialized = false;
}

bool SoundSystem::IsInitializedSoundSystem() {
    return sInitialized;
}

} // namespace snd
} // namespace nw4r
