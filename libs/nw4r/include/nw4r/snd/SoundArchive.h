// nw4r::snd::SoundArchive and detail::SoundArchiveFileReader.
// Layouts/signatures follow the retail NW4R headers (CO libs
// snd_SoundArchive.h / snd_SoundArchiveFile.h), trimmed to the members
// exercised by src/snd/SoundArchive.cpp and src/snd/DvdSoundArchive.cpp.
#pragma once
#ifndef NW4R_SND_SOUND_ARCHIVE_H
#define NW4R_SND_SOUND_ARCHIVE_H

#include "nw4r/ut/IOStream.h"

namespace nw4r {
namespace db {
void Panic(const char* file, int line, const char* fmt, ...);
void Warning(const char* file, int line, const char* fmt, ...);
}  // namespace db

namespace snd {

enum SoundType {
    SOUND_TYPE_INVALID,
    SOUND_TYPE_SEQ,
    SOUND_TYPE_STRM,
    SOUND_TYPE_WAVE
};

namespace detail {
class SoundArchiveFileReader;
}

class SoundArchive {
public:
    struct SoundInfo {
        u32 fileId;             // at 0x0
        u32 playerId;           // at 0x4
        s32 actorPlayerId;      // at 0x8
        s32 playerPriority;     // at 0xC
        s32 volume;             // at 0x10
        s32 remoteFilter;       // at 0x14
        s32 panMode;            // at 0x18
        s32 panCurve;           // at 0x1C
    };

    struct SeqSoundInfo {
        u32 dataOffset;      // at 0x0
        u32 bankId;          // at 0x4
        u32 allocTrack;      // at 0x8
        s32 channelPriority;  // at 0xC
        bool releasePriorityFixFlag;  // at 0x10
    };

    struct StrmSoundInfo {
        u32 startPosition;  // at 0x0
        u16 allocChannelCount;  // at 0x4
        u16 allocTrackFlag;  // at 0x6
    };

    struct WaveSoundInfo {
        s32 subNo;           // at 0x0
        s32 channelPriority;  // at 0x4
        bool releasePriorityFixFlag;  // at 0x8
    };

    struct Sound3DParam {
        u32 flags;       // at 0x0
        u8 decayCurve;   // at 0x4
        u8 decayRatio;   // at 0x5
        u8 pad6;         // at 0x6
    };

    struct BankInfo {
        u32 fileId;  // at 0x0
    };

    struct PlayerInfo {
        s32 playableSoundCount;  // at 0x0
        u32 heapSize;            // at 0x4
    };

    struct GroupInfo {
        u32 itemCount;             // at 0x0
        const char* extFilePath;   // at 0x4
        u32 offset;                // at 0x8
        u32 size;                  // at 0xC
        u32 waveDataOffset;        // at 0x10
        u32 waveDataSize;          // at 0x14
    };

    struct GroupItemInfo {
        u32 fileId;          // at 0x0
        u32 offset;          // at 0x4
        u32 size;            // at 0x8
        u32 waveDataOffset;  // at 0xC
        u32 waveDataSize;    // at 0x10
    };

    struct FileInfo {
        u32 fileSize;            // at 0x0
        u32 waveDataFileSize;    // at 0x4
        const char* extFilePath;  // at 0x8
        u32 filePosCount;        // at 0xC
    };

    struct FilePos {
        u32 groupId;  // at 0x0
        u32 index;    // at 0x4
    };

    struct SoundArchivePlayerInfo {
        s32 seqSoundCount;    // at 0x0
        s32 seqTrackCount;    // at 0x4
        s32 strmSoundCount;   // at 0x8
        s32 strmTrackCount;   // at 0xC
        s32 strmChannelCount;  // at 0x10
        s32 waveSoundCount;   // at 0x14
        s32 waveTrackCount;   // at 0x18
    };

    static const u32 INVALID_ID = 0xFFFFFFFF;

public:
    SoundArchive();
    virtual ~SoundArchive();

    virtual const void* detail_GetFileAddress(u32 id) const = 0;
    virtual const void* detail_GetWaveDataFileAddress(u32 id) const = 0;
    virtual int detail_GetRequiredStreamBufferSize() const = 0;
    virtual ut::FileStream* OpenStream(void* pBuffer, int bufferSize,
                                       u32 offset, u32 length) const = 0;
    virtual ut::FileStream* OpenExtStream(void* pBuffer, int bufferSize,
                                          const char* pExtPath, u32 offset,
                                          u32 length) const = 0;

    bool IsAvailable() const { return mFileReader != NULL; }

    void Setup(detail::SoundArchiveFileReader* pReader);
    void Shutdown();

    u32 GetPlayerCount() const;
    u32 GetGroupCount() const;

    const char* GetSoundLabelString(u32 id) const;
    u32 ConvertLabelStringToSoundId(const char* pLabel) const;
    u32 ConvertLabelStringToGroupId(const char* pLabel) const;

    u32 GetSoundUserParam(u32 id) const;
    SoundType GetSoundType(u32 id) const;

    bool ReadSoundInfo(u32 id, SoundInfo* pInfo) const;
    bool ReadSeqSoundInfo(u32 id, SeqSoundInfo* pInfo) const;
    bool detail_ReadStrmSoundInfo(u32 id, StrmSoundInfo* pInfo) const;
    bool detail_ReadWaveSoundInfo(u32 id, WaveSoundInfo* pInfo) const;

    bool ReadPlayerInfo(u32 id, PlayerInfo* pInfo) const;
    bool ReadSoundArchivePlayerInfo(SoundArchivePlayerInfo* pInfo) const;

    bool detail_ReadSound3DParam(u32 id, Sound3DParam* pParam) const;
    bool ReadBankInfo(u32 id, BankInfo* pInfo) const;
    bool detail_ReadGroupInfo(u32 id, GroupInfo* pInfo) const;
    bool detail_ReadGroupItemInfo(u32 groupId, u32 itemId,
                                  GroupItemInfo* pInfo) const;

    u32 detail_GetFileCount() const;
    bool detail_ReadFileInfo(u32 id, FileInfo* pInfo) const;
    bool detail_ReadFilePos(u32 fileId, u32 posId, FilePos* pPos) const;

    ut::FileStream* detail_OpenFileStream(u32 id, void* pBuffer,
                                          int bufferSize) const;

    void SetExternalFileRoot(const char* pExtFileRoot);

protected:
    static const int FILE_PATH_MAX = 256;

private:
    detail::SoundArchiveFileReader* mFileReader;  // at 0x4
    char mExtFileRoot[FILE_PATH_MAX];             // at 0x8
};

namespace detail {

namespace SoundArchiveFile {
struct StringTree {
    u32 rootIdx;
    u32 nodeTable[2];
};
struct StringTable {
    u32 offsetTable[2];
};
struct StringBlock {
    StringTable stringTable;
    u32 reserved[4];
};
}  // namespace SoundArchiveFile

class SoundArchiveFileReader {
public:
    SoundArchiveFileReader();

    void Init(const void* pSoundArchiveBin);
    void SetStringChunk(const void* pChunk, u32 size);
    void SetInfoChunk(const void* pChunk, u32 size);

    const char* GetSoundLabelString(u32 id) const;
    u32 GetPlayerCount() const;
    u32 GetGroupCount() const;
    u32 GetSoundUserParam(u32 id) const;
    SoundType GetSoundType(u32 id) const;
    bool ReadSoundInfo(u32 id, SoundArchive::SoundInfo* pInfo) const;
    bool ReadSeqSoundInfo(u32 id, SoundArchive::SeqSoundInfo* pInfo) const;
    bool ReadStrmSoundInfo(u32 id, SoundArchive::StrmSoundInfo* pInfo) const;
    bool ReadWaveSoundInfo(u32 id, SoundArchive::WaveSoundInfo* pInfo) const;
    bool ReadSound3DParam(u32 id, SoundArchive::Sound3DParam* pParam) const;
    bool ReadBankInfo(u32 id, SoundArchive::BankInfo* pInfo) const;
    bool ReadPlayerInfo(u32 id, SoundArchive::PlayerInfo* pInfo) const;
    bool ReadGroupInfo(u32 id, SoundArchive::GroupInfo* pInfo) const;
    bool ReadGroupItemInfo(u32 groupId, u32 itemId,
                           SoundArchive::GroupItemInfo* pInfo) const;
    bool ReadSoundArchivePlayerInfo(
        SoundArchive::SoundArchivePlayerInfo* pInfo) const;
    u32 GetFileCount() const;
    bool ReadFileInfo(u32 id, SoundArchive::FileInfo* pInfo) const;
    bool ReadFilePos(u32 fileId, u32 posId, SoundArchive::FilePos* pPos) const;

    u32 ConvertLabelStringToSoundId(const char* pLabel) const {
        return ConvertLabelStringToId(mStringTreeSound, pLabel);
    }
    u32 ConvertLabelStringToGroupId(const char* pLabel) const {
        return ConvertLabelStringToId(mStringTreeGroup, pLabel);
    }

    u32 GetLabelStringChunkOffset() const { return mHeader[4]; }
    u32 GetLabelStringChunkSize() const { return mHeader[5]; }
    u32 GetInfoChunkOffset() const { return mHeader[6]; }
    u32 GetInfoChunkSize() const { return mHeader[7]; }

private:
    u32 ConvertLabelStringToId(const SoundArchiveFile::StringTree* pTree,
                               const char* pLabel) const;

    u32 mHeader[10];  // retail Header at 0x0 (0x28 bytes)
    const void* mInfo;  // at 0x28
    const SoundArchiveFile::StringBlock* mStringBase;  // at 0x2C
    const SoundArchiveFile::StringTable* mStringTable;  // at 0x30
    const SoundArchiveFile::StringTree* mStringTreeSound;  // at 0x34
    const SoundArchiveFile::StringTree* mStringTreePlayer;  // at 0x38
    const SoundArchiveFile::StringTree* mStringTreeGroup;  // at 0x3C
    const SoundArchiveFile::StringTree* mStringTreeBank;  // at 0x40
};

}  // namespace detail

}  // namespace snd
}  // namespace nw4r

#endif  // NW4R_SND_SOUND_ARCHIVE_H
