// nw4r::snd::SoundArchivePlayer (retail snd_SoundArchivePlayer.cpp), built by the game with its own flags as
// DvdSoundArchive.cpp.
#include <nw4r/snd/snd_SoundArchivePlayer.h>

#include <cstddef>
#include <new>

#include <nw4r/db/db_assert.h>
#include <nw4r/snd/snd_Bank.h>
#include <nw4r/snd/snd_DisposeCallbackManager.h>
#include <nw4r/snd/snd_ExternalSoundPlayer.h>
#include <nw4r/snd/snd_MmlSeqTrack.h>
#include <nw4r/snd/snd_PlayerHeap.h>
#include <nw4r/snd/snd_SeqFile.h>
#include <nw4r/snd/snd_SoundActor.h>
#include <nw4r/snd/snd_SoundArchiveLoader.h>
#include <nw4r/snd/snd_SoundSystem.h>
#include <nw4r/snd/snd_SoundThread.h>
#include <nw4r/snd/snd_WsdFile.h>
#include <nw4r/snd/snd_debug.h>
#include <nw4r/ut/ut_FileStream.h>
#include <nw4r/ut/ut_algorithm.h>

namespace nw4r {
namespace snd {

SoundArchivePlayer::SoundArchivePlayer()
    : mSoundArchive(NULL),
      mGroupTable(NULL),
      mFileTable(NULL),
      mFileManager(NULL),
      mSeqCallback(*this),
      mWsdCallback(*this),
      mSeqUserprocCallback(NULL),
      mSeqUserprocCallbackArg(NULL),
      mSoundPlayerCount(0),
      mSoundPlayers(NULL),
      mMmlSeqTrackAllocator(&mMmlParser),
      mSetupBufferAddress(NULL),
      mSetupBufferSize(0) {
    detail::DisposeCallbackManager::GetInstance().RegisterDisposeCallback(this);
}

SoundArchivePlayer::~SoundArchivePlayer() {
    detail::DisposeCallbackManager::GetInstance().UnregisterDisposeCallback(this);
}

bool SoundArchivePlayer::Setup(const SoundArchive* arc, void* buffer,
                               u32 size, void* strmBuffer,
                               u32 strmBufferSize) {
#line 131 "snd_SoundArchivePlayer.cpp"
    NW4R_ASSERT(SoundSystem::IsInitializedSoundSystem());
    if (!SoundSystem::IsInitializedSoundSystem()) {
        return false;
    }

#line 137
    NW4R_ASSERT_PTR(arc);
#line 138
    NW4R_ASSERT_PTR(buffer);
    if (strmBufferSize) {
#line 140
        NW4R_ASSERT_PTR(strmBuffer);
    }

#line 142
    NW4R_ASSERT(strmBufferSize >= GetRequiredStrmBufferSize( arc ));

    if (!SetupMram(arc, buffer, size)) {
        return false;
    }

    if (!SetupStrmBuffer(arc, strmBuffer, strmBufferSize)) {
        return false;
    }

    mSeqTrackAllocator = &mMmlSeqTrackAllocator;

    return true;
}

void SoundArchivePlayer::Shutdown() {
    mSoundArchive = NULL;
    mGroupTable = NULL;
    mFileTable = NULL;
    mFileManager = NULL;
    mSeqTrackAllocator = NULL;

    for (u32 playerId = 0; playerId < mSoundPlayerCount; playerId++) {
        mSoundPlayers[playerId].~SoundPlayer();
    }

    mSoundPlayerCount = 0;
    mSoundPlayers = NULL;

    mStrmBufferPool.Shutdown();

    if (mSetupBufferAddress != NULL) {
        mSeqSoundInstanceManager.Destroy(mSetupBufferAddress, mSetupBufferSize);
        mStrmSoundInstanceManager.Destroy(mSetupBufferAddress, mSetupBufferSize);
        mWaveSoundInstanceManager.Destroy(mSetupBufferAddress, mSetupBufferSize);
        mMmlSeqTrackAllocator.Destroy(mSetupBufferAddress, mSetupBufferSize);

        mSetupBufferAddress = NULL;
        mSetupBufferSize = 0;
    }
}

// Alignment of the objects that are carved off the work buffer. They hold
// pointers, so four bytes are not enough on a 64-bit host.
static const u32 WORK_ALIGN = sizeof(void*);

u32 SoundArchivePlayer::GetRequiredMemSize(const SoundArchive* arc) {
#line 210
    NW4R_ASSERT_PTR(arc);

    u32 size = 0;

    u32 playerCount = arc->GetPlayerCount();
    size += ut::RoundUp(sizeof(SoundPlayer) * playerCount, WORK_ALIGN);

    for (u32 playerId = 0; playerId < playerCount; playerId++) {
        SoundArchive::PlayerInfo playerInfo;
        if (!arc->ReadPlayerInfo(playerId, &playerInfo)) {
            continue;
        }

        for (int i = 0; i < playerInfo.playableSoundCount; i++) {
            if (playerInfo.heapSize == 0) {
                continue;
            }

            size += ut::RoundUp(sizeof(detail::PlayerHeap), WORK_ALIGN);
            size = ut::RoundUp(size, 32);
            size += ut::RoundUp(playerInfo.heapSize, WORK_ALIGN);
        }
    }

    size += ut::RoundUp(offsetof(GroupTable, item) + sizeof(GroupAddress) * arc->GetGroupCount(), WORK_ALIGN);

    SoundArchive::SoundArchivePlayerInfo info;
    if (arc->ReadSoundArchivePlayerInfo(&info)) {
        size += ut::RoundUp(info.seqSoundCount * sizeof(detail::SeqSound), WORK_ALIGN);
        size += ut::RoundUp(info.strmSoundCount * sizeof(detail::StrmSound), WORK_ALIGN);
        size += ut::RoundUp(info.waveSoundCount * sizeof(detail::WaveSound), WORK_ALIGN);
        size += ut::RoundUp(info.seqTrackCount * sizeof(detail::MmlSeqTrack), WORK_ALIGN);
    }

    size += ut::RoundUp(offsetof(FileTable, item) + sizeof(FileAddress) * arc->detail_GetFileCount(), WORK_ALIGN);

    return size;
}

u32 SoundArchivePlayer::GetRequiredStrmBufferSize(const SoundArchive* arc) {
#line 272
    NW4R_ASSERT_PTR(arc);

    SoundArchive::SoundArchivePlayerInfo info;
    u32 strmChannelCount = 0;
    if (arc->ReadSoundArchivePlayerInfo(&info)) {
        strmChannelCount = (u32)info.strmChannelCount;
    }
    return strmChannelCount * 0xA000;
}

bool SoundArchivePlayer::SetupMram(const SoundArchive* arc, void* buffer,
                                   u32 size) {
#line 304
    NW4R_ASSERT_PTR(arc);
#line 305
    NW4R_ASSERT_PTR(buffer);
#line 306
    NW4R_ASSERTMSG((ut::GetIntPtr(buffer) & (WORK_ALIGN - 1)) == 0, "NW4R:Alignment Error(%p)\nbuffer must be aligned to %u bytes boundary.", buffer, WORK_ALIGN);
#line 307
    NW4R_ASSERT(size >= GetRequiredMemSize( arc ));

    u8* endp = static_cast<u8*>(buffer) + size;
    void* buf = buffer;

    if (!SetupSoundPlayer(arc, &buf, endp)) {
        return false;
    }
    if (!CreateGroupAddressTable(arc, &buf, endp)) {
        return false;
    }
    if (!CreateFileAddressTable(arc, &buf, endp)) {
        return false;
    }

    SoundArchive::SoundArchivePlayerInfo info;
    if (arc->ReadSoundArchivePlayerInfo(&info)) {
        if (!SetupSeqSound(arc, info.seqSoundCount, &buf, endp)) {
            return false;
        }
        if (!SetupStrmSound(arc, info.strmSoundCount, &buf, endp)) {
            return false;
        }
        if (!SetupWaveSound(arc, info.waveSoundCount, &buf, endp)) {
            return false;
        }
        if (!SetupSeqTrack(arc, info.seqTrackCount, &buf, endp)) {
            return false;
        }
    }

#line 351
    NW4R_ASSERT(static_cast<char*>(buf) - static_cast<char*>(buffer) == GetRequiredMemSize( arc ));

    mSoundArchive = arc;
    mSetupBufferAddress = buffer;
    mSetupBufferSize = size;

    return true;
}

detail::PlayerHeap* SoundArchivePlayer::CreatePlayerHeap(
    void** buffer, void* endp, u32 heapSize) {
    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, sizeof(detail::PlayerHeap)), WORK_ALIGN);
    if (ut::ComparePtr(ep, endp) > 0) {
        return NULL;
    }

    void* buf = *buffer;
    *buffer = ep;

    detail::PlayerHeap* playerHeap = new (buf) detail::PlayerHeap;
    *buffer = ut::RoundUp(*buffer, 32);

    ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, heapSize), WORK_ALIGN);
    if (ut::ComparePtr(ep, endp) > 0) {
        return NULL;
    }

    buf = *buffer;
    *buffer = ep;

    bool result = playerHeap->Create(buf, heapSize);
    if (!result) {
        return NULL;
    }

    return playerHeap;
}

bool SoundArchivePlayer::SetupSoundPlayer(const SoundArchive* arc,
                                          void** buffer,
                                          void* endp) {
    u32 playerCount = arc->GetPlayerCount();
    u32 requireSize = sizeof(SoundPlayer) * playerCount;

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    void* buf = *buffer;
    *buffer = ep;

    mSoundPlayers = static_cast<SoundPlayer*>(buf);
    mSoundPlayerCount = playerCount;

    u8* ptr = static_cast<u8*>(buf);

    for (u32 playerId = 0; playerId < playerCount;
         playerId++, ptr += sizeof(SoundPlayer)) {
        SoundPlayer* player = new (ptr) SoundPlayer;

        SoundArchive::PlayerInfo playerInfo;
        if (!arc->ReadPlayerInfo(playerId, &playerInfo)) {
            continue;
        }

        player->SetPlayableSoundCount(playerInfo.playableSoundCount);

        if (!playerInfo.heapSize) {
            continue;
        }

        for (int i = 0; i < playerInfo.playableSoundCount; i++) {
            detail::PlayerHeap* playerHeap =
                CreatePlayerHeap(buffer, endp, playerInfo.heapSize);

#line 442
            NW4R_WARNINGMSG(playerHeap != NULL, "failed to create player heap. ( player id = %d )", playerId);
            if (playerHeap == NULL) {
                return false;
            }

            player->detail_AppendPlayerHeap(playerHeap);
        }

        player->detail_SetPlayableSoundLimit(playerInfo.playableSoundCount);
    }

    return true;
}

bool SoundArchivePlayer::CreateGroupAddressTable(const SoundArchive* arc,
                                                 void** buffer,
                                                 void* endp) {
    u32 requireSize = offsetof(GroupTable, item) + sizeof(GroupAddress) * arc->GetGroupCount();

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    mGroupTable = static_cast<GroupTable*>(*buffer);
    *buffer = ep;

    mGroupTable->count = arc->GetGroupCount();

    for (int i = 0; i < mGroupTable->count; i++) {
        mGroupTable->item[i].address = NULL;
        mGroupTable->item[i].waveDataAddress = NULL;
    }

    return true;
}

bool SoundArchivePlayer::CreateFileAddressTable(const SoundArchive* arc,
                                                void** buffer,
                                                void* endp) {
    u32 requireSize = offsetof(FileTable, item) + sizeof(FileAddress) * arc->detail_GetFileCount();

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    mFileTable = static_cast<FileTable*>(*buffer);
    *buffer = ep;

    mFileTable->count = arc->detail_GetFileCount();

    for (int i = 0; i < mFileTable->count; i++) {
        mFileTable->item[i].address = NULL;
        mFileTable->item[i].waveDataAddress = NULL;
    }

    return true;
}

bool SoundArchivePlayer::SetupSeqSound(const SoundArchive* arc, int numSounds,
                                       void** buffer,
                                       void* endp) {
    u32 requireSize = sizeof(detail::SeqSound) * numSounds;

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    u32 createNum = mSeqSoundInstanceManager.Create(*buffer, requireSize);
#line 536
    NW4R_ASSERT(createNum == numSounds);

    *buffer = ep;

    return true;
}

bool SoundArchivePlayer::SetupWaveSound(const SoundArchive* arc, int numSounds,
                                        void** buffer,
                                        void* endp) {
    u32 requireSize = sizeof(detail::WaveSound) * numSounds;

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    u32 createNum = mWaveSoundInstanceManager.Create(*buffer, requireSize);
#line 568
    NW4R_ASSERT(createNum == numSounds);

    *buffer = ep;

    return true;
}

bool SoundArchivePlayer::SetupStrmSound(const SoundArchive* arc, int numSounds,
                                        void** buffer,
                                        void* endp) {
    u32 requireSize = sizeof(detail::StrmSound) * numSounds;

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    u32 createNum = mStrmSoundInstanceManager.Create(*buffer, requireSize);
#line 600
    NW4R_ASSERT(createNum == numSounds);

    *buffer = ep;

    return true;
}

bool SoundArchivePlayer::SetupSeqTrack(const SoundArchive* arc, int numTracks,
                                       void** buffer,
                                       void* endp) {
    u32 requireSize = sizeof(detail::MmlSeqTrack) * numTracks;

    void* ep = ut::RoundUp(ut::AddOffsetToPtr(*buffer, requireSize), WORK_ALIGN);

    if (ut::ComparePtr(ep, endp) > 0) {
        return false;
    }

    u32 createNum = mMmlSeqTrackAllocator.Create(*buffer, requireSize);
#line 632
    NW4R_ASSERT(createNum == numTracks);

    *buffer = ep;

    return true;
}

bool SoundArchivePlayer::SetupStrmBuffer(const SoundArchive* arc,
                                         void* buffer, u32 size) {
    if (size < GetRequiredStrmBufferSize(arc)) {
        return false;
    }

    int strmChannelCount = 0;

    SoundArchive::SoundArchivePlayerInfo info;
    if (arc->ReadSoundArchivePlayerInfo(&info)) {
        strmChannelCount = info.strmChannelCount;
    }

    mStrmBufferPool.Setup(buffer, size, strmChannelCount);

    return true;
}

void SoundArchivePlayer::Update() {
    for (u32 playerId = 0; playerId < mSoundPlayerCount; playerId++) {
        GetSoundPlayer(playerId).Update();
    }

    mSeqSoundInstanceManager.SortPriorityList();
    mStrmSoundInstanceManager.SortPriorityList();
    mWaveSoundInstanceManager.SortPriorityList();
}

const SoundArchive& SoundArchivePlayer::GetSoundArchive() const {
#line 691
    NW4R_ASSERTMSG(mSoundArchive != NULL, "Setup is not completed.");
    return *mSoundArchive;
}

SoundPlayer& SoundArchivePlayer::GetSoundPlayer(u32 playerId) {
#line 697
    NW4R_ASSERTMSG(playerId < mSoundPlayerCount, "playerId is out of bounds(%d)\n%d <= playerId < %d not satisfied.", playerId, 0, mSoundPlayerCount);
    return mSoundPlayers[playerId];
}

// Removed by the linker. Reconstructed from the assert text at 0x80762AF3, which stands before the ones of
// detail_GetFileAddress; the name and body are not proven.
SoundPlayer& SoundArchivePlayer::GetSoundPlayer(const char* pLabel) {
#line 703
    NW4R_ASSERT_PTR(mSoundArchive);

    u32 playerId = mSoundArchive->ConvertLabelStringToPlayerId(pLabel);
    return GetSoundPlayer(playerId);
}

const void* SoundArchivePlayer::detail_GetFileAddress(
    u32 fileId) const {
    if (mFileManager != NULL) {
        const void* addr = mFileManager->GetFileAddress(fileId);
        if (addr != NULL) {
            return addr;
        }
    }

    const void* addr = mSoundArchive->detail_GetFileAddress(fileId);
    if (addr != NULL) {
        return addr;
    }

    addr = GetFileAddress(fileId);
    if (addr != NULL) {
        return addr;
    }

    SoundArchive::FileInfo fileInfo;
    if (!mSoundArchive->detail_ReadFileInfo(fileId, &fileInfo)) {
        return NULL;
    }

    for (unsigned int i = 0; i < fileInfo.filePosCount; i++) {
        SoundArchive::FilePos filePos;
        if (!mSoundArchive->detail_ReadFilePos(fileId, i, &filePos)) {
            continue;
        }

        const void* groupData = GetGroupAddress(filePos.groupId);
        if (groupData == NULL) {
            continue;
        }

        SoundArchive::GroupItemInfo itemInfo;
        if (mSoundArchive->detail_ReadGroupItemInfo(
                filePos.groupId, filePos.index, &itemInfo)) {
            return static_cast<const u8*>(groupData) + itemInfo.offset;
        }
    }

    return NULL;
}

const void* SoundArchivePlayer::detail_GetFileWaveDataAddress(
    u32 fileId) const {
    if (mFileManager != NULL) {
        const void* addr =
            mFileManager->GetFileWaveDataAddress(fileId);
        if (addr != NULL) {
            return addr;
        }
    }

    const void* addr =
        mSoundArchive->detail_GetWaveDataFileAddress(fileId);
    if (addr != NULL) {
        return addr;
    }

    addr = GetFileWaveDataAddress(fileId);
    if (addr != NULL) {
        return addr;
    }

    SoundArchive::FileInfo fileInfo;
    if (!mSoundArchive->detail_ReadFileInfo(fileId, &fileInfo)) {
        return NULL;
    }

    for (unsigned int i = 0; i < fileInfo.filePosCount; i++) {
        SoundArchive::FilePos filePos;
        if (!mSoundArchive->detail_ReadFilePos(fileId, i, &filePos)) {
            continue;
        }

        const void* groupData = GetGroupWaveDataAddress(filePos.groupId);
        if (groupData == NULL) {
            continue;
        }

        SoundArchive::GroupItemInfo itemInfo;
        if (mSoundArchive->detail_ReadGroupItemInfo(
                filePos.groupId, filePos.index, &itemInfo)) {
            return static_cast<const u8*>(groupData) + itemInfo.waveDataOffset;
        }
    }

    return NULL;
}

const void* SoundArchivePlayer::GetGroupAddress(u32 groupId) const {
    if (mGroupTable == NULL) {
#line 840
        NW4R_WARNINGMSG(mGroupTable != NULL, "Failed to SoundArchivePlayer::GetGroupAddress because group table is not allocated.\n");
        return NULL;
    }

    if (groupId >= mGroupTable->count) {
        return NULL;
    }

    return mGroupTable->item[groupId].address;
}

void SoundArchivePlayer::SetGroupAddress(u32 id, const void* pAddr) {
    if (mGroupTable == NULL) {
#line 866
        NW4R_WARNINGMSG(mGroupTable != NULL, "Failed to SoundArchivePlayer::SetGroupAddress because group table is not allocated.\n");
        return;
    }

#line 870
    NW4R_ASSERTMSG(id < mGroupTable->count, "groupId is out of bounds(%d)\n%d <= groupId < %d not satisfied.", id, 0, mGroupTable->count);

    mGroupTable->item[id].address = pAddr;
}

const void* SoundArchivePlayer::GetGroupWaveDataAddress(
    u32 groupId) const {
    if (mGroupTable == NULL) {
#line 891
        NW4R_WARNINGMSG(mGroupTable != NULL, "Failed to SoundArchivePlayer::GetGroupWaveDataAddress because group table is not allocated.\n");
        return NULL;
    }

    if (groupId >= mGroupTable->count) {
        return NULL;
    }

    return mGroupTable->item[groupId].waveDataAddress;
}

void SoundArchivePlayer::SetGroupWaveDataAddress(u32 id,
                                                 const void* pAddr) {
    if (mGroupTable == NULL) {
#line 917
        NW4R_WARNINGMSG(mGroupTable != NULL, "Failed to SoundArchivePlayer::SetGroupWaveDataAddress because group table is not allocated.\n");
        return;
    }

#line 921
    NW4R_ASSERTMSG(id < mGroupTable->count, "groupId is out of bounds(%d)\n%d <= groupId < %d not satisfied.", id, 0, mGroupTable->count);

    mGroupTable->item[id].waveDataAddress = pAddr;
}

const void* SoundArchivePlayer::GetFileAddress(u32 fileId) const {
    if (mFileTable == NULL) {
#line 942
        NW4R_WARNINGMSG(mFileTable != NULL, "Failed to SoundArchivePlayer::GetFileAddress because file table is not allocated.\n");
        return NULL;
    }

    if (fileId >= mFileTable->count) {
        return NULL;
    }

    return mFileTable->item[fileId].address;
}

// Removed by the linker. Reconstructed from the texts at 0x80762D72 and 0x80762DC5; the body and the line numbers are
// not proven.
void SoundArchivePlayer::SetFileAddress(u32 id, const void* pAddr) {
    if (mFileTable == NULL) {
#line 968
        NW4R_WARNINGMSG(mFileTable != NULL, "Failed to SoundArchivePlayer::SetFileAddress because file table is not allocated.\n");
        return;
    }

#line 972
    NW4R_ASSERTMSG(id < mFileTable->count, "fileId is out of bounds(%d)\n%d <= fileId < %d not satisfied.", id, 0, mFileTable->count);

    mFileTable->item[id].address = pAddr;
}

const void* SoundArchivePlayer::GetFileWaveDataAddress(u32 fileId) const {
    if (mFileTable == NULL) {
#line 993
        NW4R_WARNINGMSG(mFileTable != NULL, "Failed to SoundArchivePlayer::GetFileWaveDataAddress because file table is not allocated.\n");
        return NULL;
    }

    if (fileId >= mFileTable->count) {
        return NULL;
    }

    return mFileTable->item[fileId].waveDataAddress;
}

// Removed by the linker. Reconstructed from the texts at 0x80762E02 and 0x80762DC5; the body and the line numbers are
// not proven.
void SoundArchivePlayer::SetFileWaveDataAddress(u32 id, const void* pAddr) {
    if (mFileTable == NULL) {
#line 1019
        NW4R_WARNINGMSG(mFileTable != NULL, "Failed to SoundArchivePlayer::SetFileWaveDataAddress because file table is not allocated.\n");
        return;
    }

#line 1023
    NW4R_ASSERTMSG(id < mFileTable->count, "fileId is out of bounds(%d)\n%d <= fileId < %d not satisfied.", id, 0, mFileTable->count);

    mFileTable->item[id].waveDataAddress = pAddr;
}

SoundStartable::StartResult SoundArchivePlayer::detail_SetupSound(
    SoundHandle* pHandle, u32 id, bool hold, const StartInfo* pStartInfo) {
    return detail_SetupSoundImpl(pHandle, id, NULL, NULL, hold, pStartInfo);
}

template <typename TSound>
TSound* SoundArchivePlayer::AllocSound(detail::SoundInstanceManager<TSound>* manager, u32 id, int priority,
                                       int ambientPriority, detail::BasicSound::AmbientInfo* pArgInfo) {
#line 1050
    NW4R_ASSERT_PTR(manager);

    TSound* pSound = manager->Alloc(priority, ambientPriority);
    if (pSound == NULL) {
        return NULL;
    }

    pSound->SetId(id);

    if (pArgInfo != NULL) {
        pSound->SetAmbientInfo(*pArgInfo);
    }

    return pSound;
}

SoundStartable::StartResult SoundArchivePlayer::detail_SetupSoundImpl(
    SoundHandle* handle, u32 id, detail::BasicSound::AmbientInfo* pArgInfo,
    SoundActor* pActor, bool hold, const StartInfo* pStartInfo) {
#line 1108
    NW4R_ASSERT_PTR(handle);

    if (!IsAvailable()) {
        return START_ERR_NOT_AVAILABLE;
    }

    if (handle->IsAttachedSound()) {
        handle->DetachSound();
    }

    SoundArchive::SoundInfo soundInfo;
    if (!mSoundArchive->ReadSoundInfo(id, &soundInfo)) {
        return START_ERR_INVALID_SOUNDID;
    }

    SoundStartable::StartInfo::StartOffsetType startOffsetType =
        SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
    int startOffset = 0;
    int playerPriority = soundInfo.playerPriority;
    u32 playerId = soundInfo.playerId;
    int actorPlayerId = soundInfo.actorPlayerId;
    const void* externalSeqDataAddress = NULL;
    const char* externalSeqStartLabel = NULL;

    if (pStartInfo != NULL) {
        if (pStartInfo->enableFlag &
            SoundStartable::StartInfo::ENABLE_START_OFFSET) {
            startOffsetType = pStartInfo->startOffsetType;
            startOffset = pStartInfo->startOffset;
        }

        if (pStartInfo->enableFlag &
            SoundStartable::StartInfo::ENABLE_PLAYER_PRIORITY) {
            playerPriority = pStartInfo->playerPriority;
        }

        if (pStartInfo->enableFlag &
            SoundStartable::StartInfo::ENABLE_PLAYER_ID) {
            playerId = pStartInfo->playerId;
        }

        if (pStartInfo->enableFlag &
            SoundStartable::StartInfo::ENABLE_ACTOR_PLAYER_ID) {
            actorPlayerId = pStartInfo->actorPlayerId;
        }

        if (pStartInfo->enableFlag &
            SoundStartable::StartInfo::ENABLE_SEQ_SOUND_INFO) {
            externalSeqDataAddress = pStartInfo->seqSoundInfo.seqDataAddress;
            externalSeqStartLabel = pStartInfo->seqSoundInfo.startLocationLabel;
        }
    }

    int priority = playerPriority;
    if (hold) {
        priority--;
    }

    int ambientPriority = 0;
    if (pArgInfo != NULL) {
        ambientPriority = detail::BasicSound::GetAmbientPriority(*pArgInfo, id);
    }

    int allocPriority = priority + ambientPriority;
    allocPriority = ut::Clamp(allocPriority, 0, detail::BasicSound::PRIORITY_MAX);

    detail::ExternalSoundPlayer* extPlayer = NULL;
    if (pActor != NULL) {
        extPlayer = pActor->detail_GetActorSoundPlayer(actorPlayerId);
        if (extPlayer == NULL) {
#line 1181
            NW4R_WARNING("actorPlayerId(%d) is out of range. (0-%d)", actorPlayerId, 3);
            return START_ERR_INVALID_PARAMETER;
        }
    }

    detail::SoundThread::AutoLock lock;

    SoundPlayer& player = GetSoundPlayer(playerId);
    if (!player.detail_CanPlaySound(allocPriority)) {
        return START_ERR_LOW_PRIORITY;
    }

    if (extPlayer != NULL) {
        if (!extPlayer->detail_CanPlaySound(allocPriority)) {
            return START_ERR_LOW_PRIORITY;
        }
    }

    detail::BasicSound* sound = NULL;
    detail::SeqSound* seqSound = NULL;
    detail::StrmSound* strmSound = NULL;
    detail::WaveSound* waveSound = NULL;

    switch (mSoundArchive->GetSoundType(id)) {
    case SOUND_TYPE_SEQ:
        seqSound = AllocSound(&mSeqSoundInstanceManager, id, priority,
                              ambientPriority, pArgInfo);
        if (seqSound == NULL) {
            if (detail::Debug_GetWarningFlag(
                    DEBUG_WARNING_NOT_ENOUGH_SEQSOUND)) {
#line 1220
                        NW4R_WARNING("Failed to start sound (id:%d) for not enough SeqSound instance.", id);
            }
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = seqSound;
        break;

    case SOUND_TYPE_STRM:
        strmSound = AllocSound(&mStrmSoundInstanceManager, id, priority,
                               ambientPriority, pArgInfo);
        if (strmSound == NULL) {
            if (detail::Debug_GetWarningFlag(
                    DEBUG_WARNING_NOT_ENOUGH_STRMSOUND)) {
#line 1240
                        NW4R_WARNING("Failed to start sound (id:%d) for not enough StrmSound instance.", id);
            }
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = strmSound;
        break;

    case SOUND_TYPE_WAVE:
        waveSound = AllocSound(&mWaveSoundInstanceManager, id, priority,
                               ambientPriority, pArgInfo);
        if (waveSound == NULL) {
            if (detail::Debug_GetWarningFlag(
                    DEBUG_WARNING_NOT_ENOUGH_WAVESOUND)) {
#line 1260
                        NW4R_WARNING("Failed to start sound (id:%d) for not enough WaveSound instance.", id);
            }
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = waveSound;
        break;

    default:
        return START_ERR_INVALID_SOUNDID;
    }

    if (!player.detail_AppendSound(sound)) {
        sound->Shutdown();
        return START_ERR_UNKNOWN;
    }

    switch (mSoundArchive->GetSoundType(id)) {
    case SOUND_TYPE_SEQ: {
#line 1282
        NW4R_ASSERT_PTR(seqSound);

        player.detail_AllocPlayerHeap(seqSound);

        SoundArchive::SeqSoundInfo info;
        if (!mSoundArchive->ReadSeqSoundInfo(id, &info)) {
            seqSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }

        SoundStartable::StartResult result = PrepareSeqImpl(
            seqSound, &soundInfo, &info, startOffsetType, startOffset,
            externalSeqDataAddress, externalSeqStartLabel);
        if (result == SoundStartable::START_SUCCESS) {
            break;
        }

        seqSound->Shutdown();
        return result;
    }

    case SOUND_TYPE_STRM: {
#line 1314
        NW4R_ASSERT_PTR(strmSound);

        SoundArchive::StrmSoundInfo info;
        if (!mSoundArchive->detail_ReadStrmSoundInfo(id, &info)) {
            strmSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }

        SoundStartable::StartResult result = PrepareStrmImpl(
            strmSound, &soundInfo, &info, startOffsetType, startOffset);
        if (result == SoundStartable::START_SUCCESS) {
            break;
        }

        strmSound->Shutdown();
        return result;
    }

    case SOUND_TYPE_WAVE: {
#line 1341
        NW4R_ASSERT_PTR(waveSound);

        SoundArchive::WaveSoundInfo info;
        if (!mSoundArchive->detail_ReadWaveSoundInfo(id, &info)) {
            waveSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }

        SoundStartable::StartResult result = PrepareWaveSoundImpl(
            waveSound, &soundInfo, &info, startOffsetType, startOffset);
        if (result == SoundStartable::START_SUCCESS) {
            break;
        }

        waveSound->Shutdown();
        return result;
    }

    default:

#line 1367
            NW4R_ASSERT(false);
        sound->Shutdown();
        return START_ERR_INVALID_SOUNDID;
    }

    if (extPlayer != NULL) {
        if (!extPlayer->AppendSound(sound)) {
            sound->Shutdown();
            return START_ERR_UNKNOWN;
        }
    }

    if (pActor != NULL) {
        sound->AttachSoundActor(pActor);
    }

    if (hold) {
        sound->SetPlayerPriority(playerPriority);
    }

    handle->detail_AttachSound(sound);
    return SoundStartable::START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareSeqImpl(
    detail::SeqSound* sound, const SoundArchive::SoundInfo* commonInfo,
    const SoundArchive::SeqSoundInfo* info,
    SoundStartable::StartInfo::StartOffsetType startOffsetType, int startOffset,
    const void* externalSeqDataAddress, const char* externalSeqStartLabel) {
#line 1422
    NW4R_ASSERT_PTR(info);

    const void* seqFile = NULL;
    ut::FileStream* fileStream = NULL;
    u32 seqOffset = 0;
    u32 allocTrack = info->allocTrack;

    if (externalSeqDataAddress != NULL) {
        seqFile = externalSeqDataAddress;
        seqOffset = 0;

        detail::SeqFileReader seqFileReader(seqFile);
        if (externalSeqStartLabel != NULL) {
            bool result = seqFileReader.ReadOffsetByLabel(
                externalSeqStartLabel, &seqOffset);
            if (!result) {
                return START_ERR_INVALID_SEQ_START_LOCATION_LABEL;
            }
        }

        seqOffset = detail::MmlParser::ParseAllocTrack(
            seqFileReader.GetBaseAddress(), seqOffset, &allocTrack);
    }

    if (!seqFile) {
        seqFile = detail_GetFileAddress(commonInfo->fileId);
        seqOffset = info->dataOffset;

        if (externalSeqStartLabel != NULL) {
            detail::SeqFileReader seqFileReader(seqFile);
            bool result = seqFileReader.ReadOffsetByLabel(
                externalSeqStartLabel, &seqOffset);
            if (!result) {
                return START_ERR_INVALID_SEQ_START_LOCATION_LABEL;
            }
        }
    }

    if (!seqFile) {
        detail::PlayerHeap* heap = sound->GetPlayerHeap();
        if (!heap) {
            return START_ERR_NOT_DATA_LOADED;
        }

        char* fileStreamBuffer = sound->GetFileStreamBuffer();
        s32 fileStreamBufferSize = sound->GetFileStreamBufferSize();
#line 1477
        NW4R_ASSERT_PTR(fileStreamBuffer);

        fileStream = mSoundArchive->detail_OpenFileStream(
            commonInfo->fileId, fileStreamBuffer, fileStreamBufferSize);
        if (!fileStream) {
            return START_ERR_CANNOT_OPEN_FILE;
        }

        if (heap->GetFreeSize() < fileStream->GetSize()) {
            fileStream->Close();
            return SoundStartable::START_ERR_NOT_ENOUGH_PLAYER_HEAP;
        }
    }

    detail::SeqPlayer::SetupResult result =
        sound->Setup(mSeqTrackAllocator, allocTrack, &mSeqCallback);

    while (result != detail::SeqPlayer::SETUP_SUCCESS) {
        if (result == detail::SeqPlayer::SETUP_ERR_CANNOT_ALLOCATE_TRACK) {
            if (mSeqSoundInstanceManager.GetActiveCount() == 1) {
                if (fileStream) {
                    fileStream->Close();
                }

                if (detail::Debug_GetWarningFlag(
                        DEBUG_WARNING_NOT_ENOUGH_SEQTRACK)) {
#line 1520
                            NW4R_WARNING("Failed to start sound (id:%d) for not enough SeqTrack instance.", sound->GetId());
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }

            detail::SeqSound* lowest =
                mSeqSoundInstanceManager.GetLowestPrioritySound();

            if (sound == lowest) {
                if (fileStream) {
                    fileStream->Close();
                }

                if (detail::Debug_GetWarningFlag(
                        DEBUG_WARNING_NOT_ENOUGH_SEQTRACK)) {
#line 1536
                            NW4R_WARNING("Failed to start sound (id:%d) for not enough SeqTrack instance.", sound->GetId());
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }

            if (detail::Debug_GetWarningFlag(
                    DEBUG_WARNING_NOT_ENOUGH_SEQTRACK)) {
#line 1545
                        NW4R_WARNING("Sound (id:%d) is stopped for not enough SeqTrack instance.", lowest->GetId());
            }

            lowest->Stop(0);
            result = sound->Setup(mSeqTrackAllocator, allocTrack, &mSeqCallback);
        } else {
            return START_ERR_UNKNOWN;
        }
    }

    UpdateCommonSoundParam(sound, commonInfo);

    sound->SetChannelPriority(info->channelPriority);
    sound->SetReleasePriorityFix(info->releasePriorityFixFlag);
    sound->SetSeqUserprocCallback(mSeqUserprocCallback,
                                  mSeqUserprocCallbackArg);

    detail::SeqPlayer::OffsetType seqOffsetType;
    switch (startOffsetType) {
    case SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC:
        seqOffsetType = detail::SeqPlayer::OFFSET_TYPE_MILLISEC;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_TICK:
        seqOffsetType = detail::SeqPlayer::OFFSET_TYPE_TICK;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_SAMPLE:
        seqOffsetType = detail::SeqPlayer::OFFSET_TYPE_TICK;
        startOffset = 0;
        break;

    default:
        seqOffsetType = detail::SeqPlayer::OFFSET_TYPE_TICK;
        startOffset = 0;
        break;
    }

    if (seqFile) {
        detail::SeqFileReader seqFileReader(seqFile);
        sound->Prepare(seqFileReader.GetBaseAddress(), seqOffset, seqOffsetType,
                       startOffset);
    } else {
        sound->Prepare(fileStream, seqOffset, seqOffsetType, startOffset);
    }

    return START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareStrmImpl(
    detail::StrmSound* sound, const SoundArchive::SoundInfo* commonInfo,
    const SoundArchive::StrmSoundInfo* info,
    SoundStartable::StartInfo::StartOffsetType startOffsetType, int startOffset) {
    int setupResult = sound->Setup(&mStrmBufferPool, info->allocChannelCount,
                                   info->allocTrackFlag);

    while (setupResult != 0) {
        if (setupResult == 1) {
            if (mStrmSoundInstanceManager.GetActiveCount() == 1) {
                if (detail::Debug_GetWarningFlag(
                        DEBUG_WARNING_NOT_ENOUGH_SEQTRACK)) {
#line 1648
                            NW4R_WARNING("Failed to start sound (id:%d) for not enough StrmChannel instance.", sound->GetId());
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }

            detail::StrmSound* lowest =
                mStrmSoundInstanceManager.GetLowestPrioritySound();
            if (sound == lowest) {
                if (detail::Debug_GetWarningFlag(
                        DEBUG_WARNING_NOT_ENOUGH_SEQTRACK)) {
#line 1660
                            NW4R_WARNING("Failed to start sound (id:%d) for not enough StrmChannel instance.", sound->GetId());
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }

            if (detail::Debug_GetWarningFlag(
                    DEBUG_WARNING_NOT_ENOUGH_STRMCHANNEL)) {
#line 1669
                        NW4R_WARNING("Sound (id:%d) is stopped for not enough StrmChannel instance.", lowest->GetId());
            }

            lowest->Stop(0);
            setupResult = sound->Setup(&mStrmBufferPool,
                                       info->allocChannelCount,
                                       info->allocTrackFlag);
        } else {
            return START_ERR_UNKNOWN;
        }
    }

    detail::StrmPlayer::StartOffsetType strmStartOffsetType;
    switch (startOffsetType) {
    case SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC:
        strmStartOffsetType = detail::StrmPlayer::START_OFFSET_TYPE_MILLISEC;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_TICK:
        strmStartOffsetType = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_SAMPLE:
        strmStartOffsetType = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        break;

    default:
        strmStartOffsetType = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    }

    char* fileStreamBuffer = sound->GetFileStreamBuffer();
    s32 fileStreamBufferSize = sound->GetFileStreamBufferSize();
#line 1704
    NW4R_ASSERT_PTR(fileStreamBuffer);

    ut::FileStream* fileStream = mSoundArchive->detail_OpenFileStream(
        commonInfo->fileId, fileStreamBuffer, fileStreamBufferSize);
    if (!fileStream) {
        return START_ERR_CANNOT_OPEN_FILE;
    }

    bool result = sound->Prepare(strmStartOffsetType, startOffset, fileStream);
    if (!result) {
        return START_ERR_UNKNOWN;
    }

    UpdateCommonSoundParam(sound, commonInfo);

    return START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareWaveSoundImpl(
    detail::WaveSound* sound, const SoundArchive::SoundInfo* commonInfo,
    const SoundArchive::WaveSoundInfo* info,
    SoundStartable::StartInfo::StartOffsetType startOffsetType,
    int startOffset) {
#line 1751
    NW4R_ASSERT_PTR(info);

    const void* wsdData = detail_GetFileAddress(commonInfo->fileId);
    if (!wsdData) {
        return START_ERR_NOT_DATA_LOADED;
    }

    detail::WsdPlayer::StartOffsetType wsdStartOffsetType;
    switch (startOffsetType) {
    case SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC:
        wsdStartOffsetType = detail::WsdPlayer::START_OFFSET_TYPE_MILLISEC;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_TICK:
        wsdStartOffsetType = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;

    case SoundStartable::StartInfo::START_OFFSET_TYPE_SAMPLE:
        wsdStartOffsetType = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        break;

    default:
        wsdStartOffsetType = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    }

    bool result = sound->Prepare(wsdData, info->subNo, wsdStartOffsetType,
                                 startOffset, &mWsdCallback,
                                 commonInfo->fileId);
    if (!result) {
        return START_ERR_UNKNOWN;
    }

    UpdateCommonSoundParam(sound, commonInfo);

    sound->SetChannelPriority(info->channelPriority);
    sound->SetReleasePriorityFix(info->releasePriorityFixFlag);

    return SoundStartable::START_SUCCESS;
}

void SoundArchivePlayer::UpdateCommonSoundParam(
    detail::BasicSound* sound, const SoundArchive::SoundInfo* commonInfo) {
#line 1814
    NW4R_ASSERT_PTR(sound);
#line 1815
    NW4R_ASSERT_PTR(commonInfo);

    sound->SetInitialVolume(commonInfo->volume / 127.0f);
    sound->SetRemoteFilter(commonInfo->remoteFilter);
    sound->SetPanMode(commonInfo->panMode);
    sound->SetPanCurve(commonInfo->panCurve);
}

// Removed by the linker. Reconstructed from the assert text at 0x807631D4 and from the sister function SetGroupData;
// the name and body are not proven.
bool SoundArchivePlayer::LoadGroup(u32 groupId, SoundMemoryAllocatable* pAllocatable, u32 loadBlockSize) {
#line 1846
    NW4R_ASSERT_PTR(mSoundArchive);
#line 1847
    NW4R_ASSERTMSG((loadBlockSize & 31) == 0, "NW4R:Alignment Error(0x%x)\nloadBlockSize must be aligned to 32 bytes boundary.", loadBlockSize);

    if (!IsAvailable()) {
        return false;
    }

    if (groupId >= mSoundArchive->GetGroupCount()) {
        return false;
    }

    if (GetGroupAddress(groupId) != NULL) {
        return true;
    }

    detail::SoundArchiveLoader loader(*mSoundArchive);
    void* pWaveData;
    void* pGroup = loader.LoadGroup(groupId, pAllocatable, &pWaveData, loadBlockSize);
    if (pGroup == NULL) {
        return false;
    }

    SetGroupAddress(groupId, pGroup);
    SetGroupWaveDataAddress(groupId, pWaveData);

    return true;
}

bool SoundArchivePlayer::SetGroupData(u32 groupId, const void* pGroup, const void* pWaveData) {
#line 1909
    NW4R_ASSERT_PTR(mSoundArchive);

    if (!IsAvailable()) {
        return false;
    }

    if (groupId >= mSoundArchive->GetGroupCount()) {
        return false;
    }

    if (GetGroupAddress(groupId) != NULL) {
        return true;
    }

    SetGroupAddress(groupId, pGroup);
    SetGroupWaveDataAddress(groupId, pWaveData);

    return true;
}

void SoundArchivePlayer::InvalidateData(const void* pStart,
                                        const void* pEnd) {
    if (mFileTable != NULL) {
        for (u32 i = 0; i < mFileTable->count; ++i) {
            const void* address = mFileTable->item[i].address;
            if (ut::GetIntPtr(pStart) <= ut::GetIntPtr(address) &&
                ut::GetIntPtr(address) <= ut::GetIntPtr(pEnd)) {
                mFileTable->item[i].address = NULL;
            }
        }
    }

    if (mGroupTable != NULL) {
        for (u32 i = 0; i < mGroupTable->count; ++i) {
            const void* address = mGroupTable->item[i].address;
            if (ut::GetIntPtr(pStart) <= ut::GetIntPtr(address) &&
                ut::GetIntPtr(address) <= ut::GetIntPtr(pEnd)) {
                mGroupTable->item[i].address = NULL;
            }
        }
    }
}

void SoundArchivePlayer::InvalidateWaveData(const void* pStart,
                                            const void* pEnd) {
    if (mFileTable != NULL) {
        for (u32 i = 0; i < mFileTable->count; ++i) {
            const void* address = mFileTable->item[i].waveDataAddress;
            if (ut::GetIntPtr(pStart) <= ut::GetIntPtr(address) &&
                ut::GetIntPtr(address) <= ut::GetIntPtr(pEnd)) {
                mFileTable->item[i].waveDataAddress = NULL;
            }
        }
    }

    if (mGroupTable != NULL) {
        for (u32 i = 0; i < mGroupTable->count; ++i) {
            const void* address = mGroupTable->item[i].waveDataAddress;
            if (ut::GetIntPtr(pStart) <= ut::GetIntPtr(address) &&
                ut::GetIntPtr(address) <= ut::GetIntPtr(pEnd)) {
                mGroupTable->item[i].waveDataAddress = NULL;
            }
        }
    }
}

detail::Channel* SoundArchivePlayer::SeqNoteOnCallback::NoteOn(detail::SeqPlayer* pPlayer, int bankNo,
                                                               const detail::NoteOnInfo& rInfo) {
    if (!mSoundArchivePlayer.IsAvailable()) {
        return NULL;
    }

    const SoundArchive& rArchive = mSoundArchivePlayer.GetSoundArchive();

    SoundArchive::SeqSoundInfo seqInfo;
    if (!rArchive.ReadSeqSoundInfo(pPlayer->GetId(), &seqInfo)) {
        return NULL;
    }

    SoundArchive::BankInfo bankInfo;
    if (!rArchive.ReadBankInfo(seqInfo.bankId, &bankInfo)) {
        return NULL;
    }

    const void* pBankData = mSoundArchivePlayer.detail_GetFileAddress(bankInfo.fileId);
    if (pBankData == NULL) {
        return NULL;
    }

    detail::Bank bank(pBankData);

    const void* pWaveData = mSoundArchivePlayer.detail_GetFileWaveDataAddress(bankInfo.fileId);
    if (pWaveData == NULL) {
        return NULL;
    }

    bank.SetWaveDataAddress(pWaveData);
    return bank.NoteOn(rInfo);
}

bool SoundArchivePlayer::WsdCallback::GetWaveSoundData(detail::WaveSoundInfo* pSoundInfo,
                                                       detail::WaveSoundNoteInfo* pNoteInfo,
                                                       detail::WaveInfo* pWaveInfo, const void* pWsdData, int index,
                                                       int noteIndex, u32 callbackArg) const {
    if (!mSoundArchivePlayer.IsAvailable()) {
        return false;
    }

    const SoundArchive& rArchive = mSoundArchivePlayer.GetSoundArchive();

    const void* pWaveData = mSoundArchivePlayer.detail_GetFileWaveDataAddress(callbackArg);
    if (pWaveData == NULL) {
        return false;
    }

    detail::WsdFileReader reader(pWsdData);

    if (!reader.ReadWaveSoundInfo(pSoundInfo, index)) {
        return false;
    }

    if (!reader.ReadWaveSoundNoteInfo(pNoteInfo, index, noteIndex)) {
        return false;
    }

    if (!reader.ReadWaveInfo(pNoteInfo->waveIndex, pWaveInfo, pWaveData)) {
        return false;
    }

    return true;
}

} // namespace snd
} // namespace nw4r
