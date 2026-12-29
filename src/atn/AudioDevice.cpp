#include "atn/AudioDevice.h"

#include "db/ReverbPresetParam.h"

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/MemoryManager.h"
#include "atn/StringUtil.h"
#include "atn/WaitCallback.h"

#include <macros.h>
#include <nw4r/snd/snd_RemoteSpeakerManager.h>
#include <nw4r/snd/snd_SoundSystem.h>
#include <revolution/AI.h>
#include <revolution/AX.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <stdio.h>
#include <string.h>

// The sound library reads these; their names are descriptive.
std::atomic<int> gArchiveReadDone; // 0x8087EE80: a read of nw4r::snd::DvdSoundArchive has ended
int gArchiveReadResult;            // 0x8087EE84: its result
unsigned int* gStreamDirFlags;     // 0x8087EE88: one bit for each file whose fourth column is above 0
char* gStreamDirectory;            // 0x8087EE8C: "stream"

atn::AudioDevice* atn::AudioDevice::instance_;

atn::WaitCallback* gWaitCallback;

// What the bookkeeping of a sound heap (nw4r::snd::detail::FrameHeap) needs for each group and for a whole heap. The
// game has 0x100 for a group, and nothing for the heaps of a fixed size. With pointers of 64 bits the headers of the
// blocks are twice as large: the wave data did not fit any more, so that the sounds of the group were "not loaded".
static const unsigned int GROUP_OVERHEAD = 0x400;
static const unsigned int HEAP_OVERHEAD = 0x4000;

// 0x80046220
static void OnSpeakerSetup(s32, s32) {}

// 0x80046224
static void OnSpeakerShutdown(s32, s32) {}

// 0x80046228: called by nw4r::snd::DvdSoundArchive while it waits for a read
void WaitDvdRead() {
    if (gWaitCallback != 0) {
        gWaitCallback->CallAll();
    }
    OSSleepTicks(OS_MSEC_TO_TICKS(1));
}

// 0x80046398
void OnDvdRead(s32 result, DVDFileInfo*) {
    // In this order: the thread that waits for it runs at the same time.
    gArchiveReadResult = result;
    gArchiveReadDone.store(1, std::memory_order_release);
}

namespace atn {

// 0x800463A8
void AudioDevice::Create() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_10, "", "", 0) AudioDevice;
    }
}

// 0x800463FC
AudioDevice::AudioDevice()
    : mIsOpen(0), mHeader(0), mLabelData(0), mPlayerBuffer(0), mStreamBuffer(0), mCommonHeapBuffer(0),
      mCommonHeapSize(0), mHeapBuffer(0), mExtraHeapBuffer(0), mExtraHeapSize(0x1E000 + GROUP_OVERHEAD), m3dManagerBuffer(0),
      mIsLoadingExtra(0), mReverbEnabled(0), mReverbOffMask(0), mReverbId(0), mLastReverbId(0), mReverbBuffer(0),
      mReverbBufferSize(0), mIsCompressorOn(1), mHasSoundInfos(0), mUnk8E4(0) {
    gStreamDirFlags = new (MEMORY_TAG_10, "", "", 0) unsigned int[0x200];
    memset(gStreamDirFlags, 0, 0x800);
    gStreamDirectory = new (MEMORY_TAG_10, "", "", 0) char[0x100];
    memset(gStreamDirectory, 0, 0x100);
    sprintf(gStreamDirectory, "stream");
}

// 0x800467E4
AudioDevice::~AudioDevice() {
    Close();
    delete[] gStreamDirFlags;
    gStreamDirFlags = 0;
    delete[] gStreamDirectory;
    gStreamDirectory = 0;
}

// 0x80046EE0
int AudioDevice::Open(const char* name) {
    if (mIsOpen != 0) {
        Close();
    }
    mInitData.mLang = GetSubLanguage();
    mInitData.mPath = name;
    AIInit(0);
    AXInit();
    nw4r::snd::SoundSystem::InitSoundSystem(4, 3);

    std::string path(name);
    ConvertPathChar(path);
    path = GetSubLanguagePath(path);
    if (GetSubLanguage() == 0) {
        path = RemoveLanguageName(path);
    }
    if (!FileExist(path.c_str())) {
        path = RemoveLanguageName(path);
        if (!FileExist(path.c_str())) {
            return 0;
        }
    }
    std::string tablePath(path);
    FileChangeExtension(tablePath, "rsid.csv");
    if (FileExist(tablePath.c_str())) {
        ReadSoundTable(tablePath.c_str());
    }

    mArchive.Open(path.c_str());
    unsigned int headerSize = mArchive.GetHeaderSize();
    mHeader = MemoryManager::Instance()->AllocFromMem2(headerSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    mArchive.LoadHeader(mHeader, headerSize);
    mFileInfo = mArchive.GetFileInfo();
    if (mHasSoundInfos == 0) {
        unsigned int labelSize = mArchive.GetLabelStringDataSize();
        mLabelData = MemoryManager::Instance()->AllocFromMem2(labelSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
        mArchive.LoadLabelStringData(mLabelData, labelSize);
    }

    unsigned int playerSize = mPlayer.GetRequiredMemSize(&mArchive);
    unsigned int streamSize = mPlayer.GetRequiredStrmBufferSize(&mArchive) * 2;
    mPlayerBuffer = MemoryManager::Instance()->AllocFromMem2(playerSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    mStreamBuffer = MemoryManager::Instance()->AllocFromMem2(streamSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    memset(mPlayerBuffer, 0, playerSize);
    memset(mStreamBuffer, 0, streamSize);
    mPlayer.Setup(&mArchive, mPlayerBuffer, playerSize, mStreamBuffer, streamSize);

    unsigned int managerSize = m3dManager.GetRequiredMemSize(&mArchive);
    m3dManagerBuffer = MemoryManager::Instance()->AllocFromMem2(managerSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    m3dManager.Setup(&mArchive, m3dManagerBuffer, managerSize);
    m3dManager.SetMaxPriorityReduction(32);
    m3dManager.SetEngine(&mEngine);
    SetSoundHeap(0x2D5000);

    u8 mode = SCGetSoundMode();
    if (mode == 0) {
        nw4r::snd::detail::AxManager::GetInstance().SetOutputMode(nw4r::snd::OUTPUT_MODE_MONO);
    } else if (mode == 2) {
        nw4r::snd::detail::AxManager::GetInstance().SetOutputMode(nw4r::snd::OUTPUT_MODE_DPL2);
    } else {
        nw4r::snd::detail::AxManager::GetInstance().SetOutputMode(nw4r::snd::OUTPUT_MODE_STEREO);
    }
    mIsOpen = 1;
    return 1;
}

// Gives memory back that is not used any more. The name is descriptive.
static inline void FreeBuffer(unsigned char*& buffer) {
    if (buffer != 0) {
        MemoryManager::Instance()->Free(buffer);
        buffer = 0;
    }
}

// 0x80047628
void AudioDevice::Close() {
    ReleaseBankAll();
    SetSoundHeap(0);
    mPlayer.Shutdown();
    mArchive.Close();
    FreeBuffer(mHeader);
    FreeBuffer(mLabelData);
    FreeBuffer(mPlayerBuffer);
    FreeBuffer(mStreamBuffer);
    FreeBuffer(m3dManagerBuffer);
    mSoundInfos.clear();
    mHasSoundInfos = 0;
    mSoundNames.clear();
    mUnk8F4.clear();
    if (mUnk8E4 != 0) {
        delete[] mUnk8E4;
        mUnk8E4 = 0;
    }
    nw4r::snd::SoundSystem::ShutdownSoundSystem();
    mIsOpen = 0;
}

// 0x80047B54
void AudioDevice::SetSoundHeap(unsigned int size) {
    if (mIsOpen == 0) {
        return;
    }
    if (size != 0) {
        size += HEAP_OVERHEAD;
    }
    if (mHeap.IsValid()) {
        if (size == mHeap.GetFreeSize()) {
            return;
        }
        mHeap.Clear();
        mHeap.Destroy();
        MemoryManager::Instance()->Free(mHeapBuffer);
        mHeapBuffer = 0;
        mGroups.clear();
    }
    if (size == 0) {
        return;
    }
    mHeapBuffer = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    memset(mHeapBuffer, 0, size);
    mHeap.Create(mHeapBuffer, size);
}

// 0x80047C74
void AudioDevice::StartEffects() {
    if (mIsOpen == 0) {
        return;
    }
    if (mReverbEnabled != 0) {
        mReverbBuffer = MemoryManager::Instance()->AllocFromMem2(mReverbBufferSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
        memset(mReverbBuffer, 0, mReverbBufferSize);
        mReverb.AssignWorkBuffer(mReverbBuffer, mReverbBufferSize);
    }
    nw4r::snd::detail::RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(0).Setup(OnSpeakerSetup);
}

// 0x80047D20
void AudioDevice::StopEffects() {
    if (mIsOpen == 0) {
        return;
    }
    if (mReverbEnabled != 0) {
        SetReverbPreset(0);
        mReverb.ReleaseWorkBuffer();
    }
    FreeBuffer(mReverbBuffer);
    nw4r::snd::detail::RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(0).Shutdown(OnSpeakerShutdown);
}

// 0x80047DBC
static void OnGroupRead(s32, DVDFileInfo* info) {
    ((AudioDevice::LoadBankQueue*)info->cb.userData)->mIsReading = 0;
}

// 0x80047DCC
void AudioDevice::Update() {
    if (mIsOpen == 0) {
        return;
    }
    mPlayer.Update();
    if (mIsLoadingCommon != 0) {
        for (LoadBankQueue* group = mCommonGroups.begin(); group != mCommonGroups.end(); ++group) {
            if (group->mIsReading != 0) {
                break;
            }
            if (group->mState == LoadBankQueue::STATE_NEW) {
                group->mState = LoadBankQueue::STATE_DATA;
                group->mIsReading = 1;
                mFileInfo.cb.userData = group;
                if (group->mData == 0 || !DVDReadAsyncPrio(&mFileInfo, group->mData, group->mInfo.size,
                                                           group->mInfo.offset, OnGroupRead, 2)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                    group->mIsReading = 0;
                }
                break;
            } else if (group->mState == LoadBankQueue::STATE_DATA) {
                group->mState = LoadBankQueue::STATE_WAVE_DATA;
                group->mIsReading = 1;
                mFileInfo.cb.userData = group;
                if (group->mWaveData == 0 || !DVDReadAsyncPrio(&mFileInfo, group->mWaveData, group->mInfo.waveDataSize,
                                                               group->mInfo.waveDataOffset, OnGroupRead, 2)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                    group->mIsReading = 0;
                }
                break;
            } else if (group->mState == LoadBankQueue::STATE_WAVE_DATA) {
                group->mState = LoadBankQueue::STATE_FINISHED;
                if (!mPlayer.SetGroupData(group->mId - 1, group->mData, group->mWaveData)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                }
            } else if (group->mState == LoadBankQueue::STATE_ERROR) {
                char text[0x100];
                sprintf(text, "SoundError: LoadError Bank[%s]\0", group->mName);
                if (ErrorMessage::instance_ != 0) {
                    ErrorMessage::instance_->AddError(text);
                }
                group->mState = LoadBankQueue::STATE_FINISHED;
            }
        }
        mIsLoadingCommon = 0;
        for (LoadBankQueue* group = mCommonGroups.begin(); group != mCommonGroups.end(); ++group) {
            if (group->mState != LoadBankQueue::STATE_FINISHED && group->mState != LoadBankQueue::STATE_ERROR) {
                mIsLoadingCommon = 1;
                return;
            }
        }
    } else if (mIsLoadingExtra != 0) {
        LoadBankQueue* group = &mExtraGroup;
        if (group->mIsReading != 0) {
            return;
        }
        if (group->mState == LoadBankQueue::STATE_NEW) {
            group->mState = LoadBankQueue::STATE_DATA;
            group->mIsReading = 1;
            mFileInfo.cb.userData = group;
            if (group->mData == 0 ||
                !DVDReadAsyncPrio(&mFileInfo, group->mData, group->mInfo.size, group->mInfo.offset, OnGroupRead, 2)) {
                group->mState = LoadBankQueue::STATE_ERROR;
                group->mIsReading = 0;
            }
        } else if (group->mState == LoadBankQueue::STATE_DATA) {
            group->mState = LoadBankQueue::STATE_WAVE_DATA;
            group->mIsReading = 1;
            mFileInfo.cb.userData = group;
            if (group->mWaveData == 0 || !DVDReadAsyncPrio(&mFileInfo, group->mWaveData, group->mInfo.waveDataSize,
                                                           group->mInfo.waveDataOffset, OnGroupRead, 2)) {
                group->mState = LoadBankQueue::STATE_ERROR;
                group->mIsReading = 0;
            }
        } else if (group->mState == LoadBankQueue::STATE_WAVE_DATA) {
            group->mState = LoadBankQueue::STATE_FINISHED;
            if (!mPlayer.SetGroupData(group->mId - 1, group->mData, group->mWaveData)) {
                group->mState = LoadBankQueue::STATE_ERROR;
            }
            mIsLoadingExtra = 0;
        } else if (group->mState == LoadBankQueue::STATE_ERROR) {
            char text[0x100];
            sprintf(text, "SoundError: LoadError Extra Bank[%s]\0", group->mName);
            if (ErrorMessage::instance_ != 0) {
                ErrorMessage::instance_->AddError(text);
            }
            group->mState = LoadBankQueue::STATE_FINISHED;
            mIsLoadingExtra = 0;
        }
    } else {
        for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end(); ++group) {
            if (group->mIsReading != 0) {
                return;
            }
            if (group->mState == LoadBankQueue::STATE_NEW) {
                group->mState = LoadBankQueue::STATE_DATA;
                group->mIsReading = 1;
                mFileInfo.cb.userData = group;
                if (group->mData == 0 || !DVDReadAsyncPrio(&mFileInfo, group->mData, group->mInfo.size,
                                                           group->mInfo.offset, OnGroupRead, 2)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                    group->mIsReading = 0;
                }
                return;
            } else if (group->mState == LoadBankQueue::STATE_DATA) {
                group->mState = LoadBankQueue::STATE_WAVE_DATA;
                group->mIsReading = 1;
                mFileInfo.cb.userData = group;
                if (group->mWaveData == 0 || !DVDReadAsyncPrio(&mFileInfo, group->mWaveData, group->mInfo.waveDataSize,
                                                               group->mInfo.waveDataOffset, OnGroupRead, 2)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                    group->mIsReading = 0;
                }
                return;
            } else if (group->mState == LoadBankQueue::STATE_WAVE_DATA) {
                group->mState = LoadBankQueue::STATE_FINISHED;
                if (!mPlayer.SetGroupData(group->mId - 1, group->mData, group->mWaveData)) {
                    group->mState = LoadBankQueue::STATE_ERROR;
                }
            } else if (group->mState == LoadBankQueue::STATE_ERROR) {
                char text[0x100];
                sprintf(text, "SoundError: LoadError Bank[%s]\0", group->mName);
                if (ErrorMessage::instance_ != 0) {
                    ErrorMessage::instance_->AddError(text);
                }
                group->mState = LoadBankQueue::STATE_FINISHED;
            }
        }
    }
}

// 0x8004829C
int AudioDevice::LoadBankStatic(const char** names, unsigned int num) {
    if (mIsOpen == 0) {
        return 1;  // the sound archive is missing, as in LoadBank
    }
    if (mCommonHeapBuffer == 0) {
        mCommonHeapSize = 0;
        for (unsigned int i = 0; i < num; i++) {
            if (names[i] != 0 && strlen(names[i]) != 0) {
                unsigned int id = GetBankId(names[i]);
                nw4r::snd::SoundArchive::GroupInfo info;
                mArchive.detail_ReadGroupInfo(id - 1, &info);
                mCommonHeapSize += info.size;
                mCommonHeapSize = mCommonHeapSize + info.waveDataSize + GROUP_OVERHEAD;
            }
        }
        mCommonHeapBuffer =
            MemoryManager::Instance()->AllocFromMem2(mCommonHeapSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
        memset(mCommonHeapBuffer, 0, mCommonHeapSize);
    }
    if (!mCommonHeap.IsValid()) {
        mCommonHeap.Create(mCommonHeapBuffer, mCommonHeapSize);
    }
    for (unsigned int i = 0; i < num; i++) {
        if (names[i] != 0 && strlen(names[i]) != 0) {
            unsigned int id = GetBankId(names[i]);
            LoadBankQueue group;
            sprintf(group.mName, "%s\0", names[i]);
            group.mId = id;
            mArchive.detail_ReadGroupInfo(id - 1, &group.mInfo);
            group.mData = (unsigned char*)mCommonHeap.Alloc(group.mInfo.size);
            group.mWaveData = (unsigned char*)mCommonHeap.Alloc(group.mInfo.waveDataSize);
            mCommonHeap.SaveState();
            group.mHeapLevel = mCommonHeap.GetCurrentLevel();
            mCommonGroups.push_back(group);
            mIsLoadingCommon = 1;
        }
    }
    return 1;
}

// 0x8004895C
void AudioDevice::ReleaseBankStatic() {
    if (mIsOpen == 0) {
        return;
    }
    if (mCommonHeap.IsValid()) {
        mCommonHeap.Clear();
        mCommonHeap.Destroy();
        MemoryManager::Instance()->Free(mCommonHeapBuffer);
        mCommonHeapBuffer = 0;
    }
    mCommonGroups.clear();
    mIsLoadingCommon = 0;
}

// 0x800489F4
int AudioDevice::LoadBank(const char* name) {
    if (mIsOpen == 0) {
        return 1;
    }
    if (name == 0 || strlen(name) == 0) {
        return 0;
    }
    unsigned int id = GetBankId(name);
    for (LoadBankQueue* it = mGroups.begin(); it != mGroups.end(); ++it) {
        if (id == it->mId) {
            it->mRefCount++;
            return 1;
        }
    }
    LoadBankQueue group;
    sprintf(group.mName, "%s\0", name);
    group.mId = id;
    mArchive.detail_ReadGroupInfo(id - 1, &group.mInfo);
    group.mData = (unsigned char*)mHeap.Alloc(group.mInfo.size);
    group.mWaveData = (unsigned char*)mHeap.Alloc(group.mInfo.waveDataSize);
    mHeap.SaveState();
    group.mHeapLevel = mHeap.GetCurrentLevel();
    mGroups.push_back(group);
    return 1;
}

// 0x80048F8C
int AudioDevice::IsLoadingBank(const char* name) {
    if (mIsOpen == 0) {
        return 0;
    }
    if (name == 0) {
        for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end(); ++group) {
            if (group->mState != LoadBankQueue::STATE_FINISHED && group->mState != LoadBankQueue::STATE_ERROR) {
                return 1;
            }
        }
        if (mIsLoadingCommon != 0 && IsLoadingCommon()) {
            return 1;
        }
        if (IsLoadingExtra() && IsLoadingOneFile()) {
            return 1;
        }
    } else {
        if (instance_->GetBankId(name) - 1 != nw4r::snd::SoundArchive::INVALID_ID) {
            unsigned int id = GetBankId(name);
            for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end(); ++group) {
                if (id == group->mId && group->mState != LoadBankQueue::STATE_FINISHED &&
                    group->mState != LoadBankQueue::STATE_ERROR) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// 0x80049268
int AudioDevice::IsLoadedBank(const char* name) {
    if (mIsOpen == 0) {
        return 1;
    }
    unsigned int id = GetBankId(name);
    for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end(); ++group) {
        if (id == group->mId) {
            return 1;
        }
    }
    return 0;
}

// 0x8004937C
void AudioDevice::ReleaseBank(const char* name) {
    if (mIsOpen == 0 || !mHeap.IsValid()) {
        return;
    }
    if (name == 0 || strlen(name) == 0) {
        return;
    }
    unsigned int id = GetBankId(name);
    for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end();) {
        if (id == group->mId) {
            group->mRefCount--;
            if (group->mRefCount <= 0) {
                mGroups.erase(group);
            } else {
                ++group;
            }
        } else {
            ++group;
        }
    }
    int level = 0;
    for (LoadBankQueue* group = mGroups.begin(); group != mGroups.end(); ++group) {
        if (level < group->mHeapLevel) {
            level = group->mHeapLevel;
        }
    }
    if (level < mHeap.GetCurrentLevel()) {
        mHeap.LoadState(level);
    }
}

// 0x80049654
void AudioDevice::ReleaseBankAll() {
    if (mIsOpen != 0) {
        mGroups.clear();
        mHeap.LoadState(0);
    }
}

// 0x800496C0
int AudioDevice::LoadOneFileSync(const char* name) {
    if (name == 0 || strlen(name) == 0) {
        return 0;
    }
    unsigned int id = GetBankId(name);
    if (mExtraGroup.mId == id) {
        return 1;
    }
    mExtraHeapBuffer = MemoryManager::Instance()->AllocFromMem2(mExtraHeapSize, 0x20, MEMORY_TAG_10, "", "", 0, 0);
    memset(mExtraHeapBuffer, 0, mExtraHeapSize);
    mExtraHeap.Create(mExtraHeapBuffer, mExtraHeapSize);
    LoadBankQueue& group = mExtraGroup;
    sprintf(group.mName, "%s\0", name);
    group.mId = id;
    mArchive.detail_ReadGroupInfo(id - 1, &group.mInfo);
    group.mData = (unsigned char*)mExtraHeap.Alloc(group.mInfo.size);
    group.mWaveData = (unsigned char*)mExtraHeap.Alloc(group.mInfo.waveDataSize);
    group.mHeapLevel = mHeap.GetCurrentLevel();
    mIsLoadingExtra = 1;
    return 1;
}

// 0x800498A4
int AudioDevice::IsLoadingOneFile() {
    if (mIsLoadingExtra != 0 && mExtraGroup.mState != LoadBankQueue::STATE_FINISHED &&
        mExtraGroup.mState != LoadBankQueue::STATE_ERROR) {
        return 1;
    }
    return 0;
}

// 0x800498D4
void AudioDevice::ReleaseOneFile() {
    if (mIsOpen == 0) {
        return;
    }
    if (mExtraHeap.IsValid()) {
        mExtraHeap.Clear();
        mExtraHeap.Destroy();
        MemoryManager::Instance()->Free(mExtraHeapBuffer);
        mExtraHeapBuffer = 0;
    }
    mExtraGroup = LoadBankQueue();
    mIsLoadingExtra = 0;
}

// 0x800499D0
unsigned int AudioDevice::GetOutputMode() {
    return nw4r::snd::detail::AxManager::GetInstance().GetOutputMode();
}

// 0x800499F4
void AudioDevice::SetOutputMode(nw4r::snd::OutputMode mode) {
    nw4r::snd::detail::AxManager::GetInstance().SetOutputMode(mode);
}

// 0x80049A28
float AudioDevice::GetMasterVolume() {
    return nw4r::snd::detail::AxManager::GetInstance().GetMasterVolume();
}

// 0x80049AAC
void AudioDevice::SetMasterVolume(float volume) {
    nw4r::snd::detail::AxManager::GetInstance().SetMasterVolume(volume, 0);
}

// 0x80049AE4
int AudioDevice::StartSound(nw4r::snd::SoundHandle* handle, unsigned int sound,
                            const nw4r::snd::SoundStartable::StartInfo* info) {
    if (mIsOpen == 0) {
        return 0;
    }
    return mPlayer.detail_StartSound(handle, sound - 1, info);
}

// 0x80049B08
int AudioDevice::PrepareSound(nw4r::snd::SoundHandle* handle, unsigned int sound,
                              const nw4r::snd::SoundStartable::StartInfo* info) {
    if (mIsOpen == 0) {
        return 0;
    }
    return mPlayer.detail_PrepareSound(handle, sound - 1, info);
}

// 0x80049B2C
bool AudioDevice::IsStreamSound(unsigned int sound) {
    if (mIsOpen != 0) {
        return mArchive.GetSoundType(sound - 1) == nw4r::snd::SOUND_TYPE_STRM;
    }
    return false;
}

// 0x80049B74
unsigned int AudioDevice::GetSoundId(const char* name) {
    if (mHasSoundInfos != 0) {
        SoundInfoMap::iterator it = mSoundInfos.find(crc32(name));
        if (it != mSoundInfos.end()) {
            return it->second.mId + 1;
        }
        return 0;
    }
    if (mIsOpen != 0) {
        return mArchive.ConvertLabelStringToSoundId(name) + 1;
    }
    return 0;
}

// 0x80049C3C
int AudioDevice::IsFxSendOff(const char* name) {
    if (mHasSoundInfos != 0) {
        SoundInfoMap::iterator it = mSoundInfos.find(crc32(name));
        if (it != mSoundInfos.end()) {
            return it->second.mIsFxSendOff;
        }
    }
    return 0;
}

// 0x80049CDC
const char* AudioDevice::GetSoundName(unsigned int sound) const {
    if (mHasSoundInfos != 0) {
        NameMap::const_iterator it = mSoundNames.find(sound - 1);
        if (it != mSoundNames.end()) {
            return it->second;
        }
        return 0;
    }
    if (mIsOpen != 0) {
        return mArchive.GetSoundLabelString(sound - 1);
    }
    return 0;
}

// 0x80049D74
unsigned int AudioDevice::GetBankId(const char* name) {
    if (mHasSoundInfos != 0) {
        SoundInfoMap::iterator it = mSoundInfos.find(crc32(name));
        if (it != mSoundInfos.end()) {
            return it->second.mId + 1;
        }
        return 0;
    }
    if (IsOpen()) {
        return mArchive.ConvertLabelStringToGroupId(name) + 1;
    }
    return 0;
}

// 0x80049E3C
int AudioDevice::fn_80049E3C(unsigned int sound) {
    return 1;
}

// 0x80049E44
float AudioDevice::CalcVolume(SoundCore* core) {
    return mEngine.CalcVolume(this, core);
}

// 0x80049E54
void AudioDevice::AddReverbPreset(const db::ReverbPresetParam* info) {
    nw4r::snd::detail::FxReverbStdParam param;
    param.fusedMode = static_cast<nw4r::snd::FxReverbFusedMode>(info->mFusedMode);
    param.fusedTime = info->mFusedTime;
    param.earlyMode =
        static_cast<nw4r::snd::FxReverbEarlyReflectionMode>(MIN(MAX((int)info->mInitialDelay, 5), 40) / 5 - 1);
    param.damping = info->mDamping;
    param.preDelayTimeMax = 0.05f;
    param.preDelayTime = MIN(info->mPreDelayTime, 0.05f);
    param.coloration = info->mColoration;
    param.earlyGain = info->mEarlyGain;
    param.fusedGain = info->mFusedGain;
    param.outGain = 0.5f;
    mReverbParams.insert(ReverbMap::value_type(info->mId, param));
    mReverb.SetParam(param);
    unsigned int size = mReverb.GetRequiredMemSize();
    if (mReverbBufferSize < size) {
        mReverbBufferSize = size;
    }
}

// 0x8004A03C
void AudioDevice::ClearReverbPresets() {
    SetReverbPreset(0);
    mReverbParams.clear();
    mReverbBufferSize = 0;
    mReverbId = 0;
    mLastReverbId = 0;
}

// 0x8004A1D4
void AudioDevice::SetReverbPreset(int id) {
    if (mReverbEnabled == 0) {
        return;
    }
    if (id == mReverbId) {
        return;
    }
    mLastReverbId = mReverbId;
    if (id <= 0) {
        nw4r::snd::detail::AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_A, 0);
        mReverbId = 0;
        return;
    }
    ReverbMap::iterator it = mReverbParams.find(id);
    if (it != mReverbParams.end()) {
        mReverb.SetParam(it->second);
        if (mReverbId <= 0) {
            nw4r::snd::detail::AxManager::GetInstance().AppendEffect(nw4r::snd::AUX_A, &mReverb);
        }
    }
    mReverbId = id;
}

// 0x8004A2CC
void AudioDevice::SetPauseSoundFx(int isOff, unsigned int mask, int frame) {
    if (isOff != 0) {
        if (mReverbOffMask == 0) {
            nw4r::snd::detail::AxManager::GetInstance().ClearEffect(nw4r::snd::AUX_A, frame * 1000 / 30);
        }
        mReverbOffMask |= mask;
    } else {
        mReverbOffMask &= ~mask;
        if (mReverbOffMask == 0 && mReverbId > 0) {
            nw4r::snd::detail::AxManager::GetInstance().AppendEffect(nw4r::snd::AUX_A, &mReverb);
        }
    }
}

// 0x8004A388
void AudioDevice::SetCompressor(int isOn) {
    if (isOn != 0 && mIsCompressorOn == 0) {
        AXSetCompressor(1);
        mIsCompressorOn = 1;
    } else if (isOn == 0 && mIsCompressorOn != 0) {
        AXSetCompressor(0);
        mIsCompressorOn = 0;
    }
}

// 0x8004A3FC
void AudioDevice::ReadSoundTable(const char* path) {
    if (mHasSoundInfos != 0) {
        return;
    }
    int size = 0;
    char* buffer = Loader::sInstance->ReadFile(path, &size, 0x20);
    Csv csv;
    csv.SetData(buffer, size);
    do {
        char name[0x100];
        sprintf(name, "%s\0", csv.GetNextCell());
        unsigned int id = atoi(csv.GetNextCell());
        int number = atoi(csv.GetNextCell());
        if (atoi(csv.GetNextCell()) > 0) {
            gStreamDirFlags[number / 32] |= 1 << (number % 32);
        }
        int last = atoi(csv.GetNextCell());
        SoundInfo& info = mSoundInfos[crc32(name)];
        info.mId = id;
        info.mIsFxSendOff = last;
    } while (csv.NextLine());
    Loader::sInstance->FreeFile(buffer);
    mHasSoundInfos = 1;
}

// 0x8004A660
void AudioDevice::CreateDebugSoundNameTable() {}

}  // namespace atn
