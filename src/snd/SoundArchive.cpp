// nw4r::snd::SoundArchive (retail snd_SoundArchive.cpp), built by the game with its own flags as DvdSoundArchive.cpp.
#include <nw4r/snd/snd_SoundArchive.h>
#include <nw4r/snd/snd_SoundArchiveFile.h>

#include "atn/AudioDevice.h"

#include <nw4r/db/db_assert.h>

#include <stdio.h>
#include <string.h>

namespace nw4r {
namespace snd {

SoundArchive::SoundArchive() : mFileReader(NULL) {
    mExtFileRoot[0] = '/';
    mExtFileRoot[1] = '\0';
}

SoundArchive::~SoundArchive() {}

bool SoundArchive::IsAvailable() const {
    return mFileReader != NULL;
}

void SoundArchive::Setup(detail::SoundArchiveFileReader* fileReader) {
#line 75 "snd_SoundArchive.cpp"
    NW4R_ASSERT_PTR(fileReader);
    mFileReader = fileReader;
}

void SoundArchive::Shutdown() {
    mFileReader = NULL;
    mExtFileRoot[0] = '/';
    mExtFileRoot[1] = '\0';
}

u32 SoundArchive::GetSoundCount() const {
    return mFileReader->GetSoundCount();
}

u32 SoundArchive::GetPlayerCount() const {
    return mFileReader->GetPlayerCount();
}

u32 SoundArchive::GetGroupCount() const {
    return mFileReader->GetGroupCount();
}

const char* SoundArchive::GetSoundLabelString(u32 id) const {
    return mFileReader->GetSoundLabelString(id);
}

u32 SoundArchive::ConvertLabelStringToSoundId(const char* pLabel) const {
    return mFileReader->ConvertLabelStringToSoundId(pLabel);
}

u32 SoundArchive::ConvertLabelStringToPlayerId(const char* pLabel) const {
    return mFileReader->ConvertLabelStringToPlayerId(pLabel);
}

u32 SoundArchive::ConvertLabelStringToGroupId(const char* pLabel) const {
    return mFileReader->ConvertLabelStringToGroupId(pLabel);
}

u32 SoundArchive::GetSoundUserParam(u32 id) const {
    return mFileReader->GetSoundUserParam(id);
}

SoundType SoundArchive::GetSoundType(u32 id) const {
    return mFileReader->GetSoundType(id);
}

bool SoundArchive::ReadSoundInfo(u32 id, SoundInfo* pInfo) const {
    return mFileReader->ReadSoundInfo(id, pInfo);
}

bool SoundArchive::ReadSeqSoundInfo(u32 id, SeqSoundInfo* pInfo) const {
    return mFileReader->ReadSeqSoundInfo(id, pInfo);
}

bool SoundArchive::detail_ReadStrmSoundInfo(u32 id,
                                            StrmSoundInfo* pInfo) const {
    return mFileReader->ReadStrmSoundInfo(id, pInfo);
}

bool SoundArchive::detail_ReadWaveSoundInfo(u32 id,
                                            WaveSoundInfo* pInfo) const {
    return mFileReader->ReadWaveSoundInfo(id, pInfo);
}

bool SoundArchive::ReadPlayerInfo(u32 id, PlayerInfo* pInfo) const {
    return mFileReader->ReadPlayerInfo(id, pInfo);
}

bool SoundArchive::ReadSoundArchivePlayerInfo(
    SoundArchivePlayerInfo* pInfo) const {
    return mFileReader->ReadSoundArchivePlayerInfo(pInfo);
}

bool SoundArchive::detail_ReadSound3DParam(u32 id,
                                           Sound3DParam* pParam) const {
    return mFileReader->ReadSound3DParam(id, pParam);
}

bool SoundArchive::ReadBankInfo(u32 id, BankInfo* pInfo) const {
    return mFileReader->ReadBankInfo(id, pInfo);
}

bool SoundArchive::detail_ReadGroupInfo(u32 id, GroupInfo* pInfo) const {
    return mFileReader->ReadGroupInfo(id, pInfo);
}

bool SoundArchive::detail_ReadGroupItemInfo(u32 groupId, u32 itemId,
                                            GroupItemInfo* pInfo) const {
    return mFileReader->ReadGroupItemInfo(groupId, itemId, pInfo);
}

u32 SoundArchive::detail_GetFileCount() const {
    return mFileReader->GetFileCount();
}

bool SoundArchive::detail_ReadFileInfo(u32 id, FileInfo* pInfo) const {
    return mFileReader->ReadFileInfo(id, pInfo);
}

bool SoundArchive::detail_ReadFilePos(u32 fileId, u32 posId,
                                     FilePos* pPos) const {
    return mFileReader->ReadFilePos(fileId, posId, pPos);
}

ut::FileStream* SoundArchive::detail_OpenFileStream(u32 id, void* pBuffer, int bufferSize) const {
    FileInfo fileInfo;
    if (!mFileReader->ReadFileInfo(id, &fileInfo)) {
        return NULL;
    }

    const char* pExtPath = fileInfo.extFilePath;
    if (pExtPath != NULL) {
        if (gStreamDirFlags[id / 32] & (1 << (id % 32))) {
            char path[FILE_PATH_MAX];
            const char* pName = strrchr(pExtPath, '/');
            if (pName != NULL) {
                sprintf(path, "%s%s\0", gStreamDirectory, pName);
            } else {
                sprintf(path, "%s/%s\0", gStreamDirectory, pExtPath);
            }
            return OpenExtStreamImpl(pBuffer, bufferSize, path, 0, fileInfo.fileSize);
        }
        return OpenExtStreamImpl(pBuffer, bufferSize, pExtPath, 0, fileInfo.fileSize);
    }

    FilePos filePos;
    if (!detail_ReadFilePos(id, 0, &filePos)) {
        return NULL;
    }

    GroupInfo groupInfo;
    if (!detail_ReadGroupInfo(filePos.groupId, &groupInfo)) {
        return NULL;
    }

    GroupItemInfo itemInfo;
    if (!detail_ReadGroupItemInfo(filePos.groupId, filePos.index, &itemInfo)) {
        return NULL;
    }

    u32 offset = groupInfo.offset + itemInfo.offset;
    u32 size = itemInfo.size;

    if (groupInfo.extFilePath != NULL) {
        return OpenExtStreamImpl(pBuffer, bufferSize, groupInfo.extFilePath, offset, size);
    }

    return OpenStream(pBuffer, bufferSize, offset, size);
}

// The game does not load groups by itself: the linker removed this function and the next one.
ut::FileStream* SoundArchive::detail_OpenGroupStream(u32 id, void* pBuffer, int bufferSize) const {
    GroupInfo groupInfo;
    if (!detail_ReadGroupInfo(id, &groupInfo)) {
        return NULL;
    }

    if (groupInfo.extFilePath != NULL) {
        return OpenExtStreamImpl(pBuffer, bufferSize, groupInfo.extFilePath, groupInfo.offset, groupInfo.size);
    }

    return OpenStream(pBuffer, bufferSize, groupInfo.offset, groupInfo.size);
}

ut::FileStream* SoundArchive::detail_OpenGroupWaveDataStream(u32 id, void* pBuffer, int bufferSize) const {
    GroupInfo groupInfo;
    if (!detail_ReadGroupInfo(id, &groupInfo)) {
        return NULL;
    }

    if (groupInfo.extFilePath != NULL) {
        return OpenExtStreamImpl(pBuffer, bufferSize, groupInfo.extFilePath, groupInfo.waveDataOffset,
                                 groupInfo.waveDataSize);
    }

    return OpenStream(pBuffer, bufferSize, groupInfo.waveDataOffset, groupInfo.waveDataSize);
}

ut::FileStream* SoundArchive::OpenExtStreamImpl(void* pBuffer, int bufferSize, const char* pExtPath, u32 offset,
                                                u32 size) const {
    char pathBuffer[FILE_PATH_MAX];
    const char* pPath;

    if (pExtPath[0] == '/') {
        pPath = pExtPath;
    } else {
        u32 fileLen = strlen(pExtPath);
        u32 dirLen = strlen(mExtFileRoot);

        if (fileLen + dirLen >= FILE_PATH_MAX) {
#line 366
            NW4R_WARNING("Too long file path \"%s/%s\"", mExtFileRoot, pExtPath);
            return NULL;
        }

        strncpy(pathBuffer, mExtFileRoot, dirLen + 1);
        strncat(pathBuffer, pExtPath, fileLen + 1);
        pPath = pathBuffer;
    }

    return OpenExtStream(pBuffer, bufferSize, pPath, offset, size);
}

void SoundArchive::SetExternalFileRoot(const char* pExtFileRoot) {
    u32 length = strlen(pExtFileRoot);
    u32 nullPos = length;

    if (pExtFileRoot[length - 1] != '/') {
        mExtFileRoot[length] = '/';
        nullPos++;
    }

#line 388
    NW4R_ASSERT(nullPos < FILE_PATH_MAX);

    mExtFileRoot[nullPos] = '\0';
    strncpy(mExtFileRoot, pExtFileRoot, length);
}

} // namespace snd
} // namespace nw4r
