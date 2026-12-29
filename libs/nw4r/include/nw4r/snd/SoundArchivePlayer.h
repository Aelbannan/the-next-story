// nw4r::snd::SoundArchivePlayer. Member offsets and method signatures
// follow the retail header (CO libs snd_SoundArchivePlayer.h), trimmed
// to the members exercised by src/nw4r/snd/SoundArchivePlayer.cpp.
#pragma once
#ifndef NW4R_SND_SOUND_ARCHIVE_PLAYER_H
#define NW4R_SND_SOUND_ARCHIVE_PLAYER_H

#include "nw4r/snd/SoundArchive.h"
#include "nw4r/snd/SoundStartable.h"

namespace nw4r {
namespace snd {

namespace detail {

struct DisposeCallbackLinkNode {
    ut::SndBuffer prev;
    ut::SndBuffer next;
};

class DisposeCallback : protected DisposeCallbackLinkNode {
public:
    virtual ~DisposeCallback();
    virtual void InvalidateData(ut::SndConstBuffer pStart,
                                ut::SndConstBuffer pEnd);
    virtual void InvalidateWaveData(ut::SndConstBuffer pStart,
                                    ut::SndConstBuffer pEnd);
};

}  // namespace detail

class SoundArchivePlayer : public detail::DisposeCallback,
                           public SoundStartable {
public:
    SoundArchivePlayer();
    virtual ~SoundArchivePlayer();

    virtual void InvalidateData(ut::SndConstBuffer pStart,
                                ut::SndConstBuffer pEnd);
    virtual void InvalidateWaveData(ut::SndConstBuffer pStart,
                                    ut::SndConstBuffer pEnd);

    virtual StartResult detail_SetupSound(SoundHandle* pHandle, u32 id,
                                          bool hold,
                                          const StartInfo* pStartInfo);
    virtual u32 detail_ConvertLabelStringToSoundId(const char* pLabel);

    bool IsAvailable() const { return mSoundArchive != NULL; }

    u32 GetRequiredMemSize(const SoundArchive* arc);
    u32 GetRequiredStrmBufferSize(const SoundArchive* arc);

    const SoundArchive& GetSoundArchive() const;

private:
    struct GroupAddress {
        ut::SndConstBuffer address;          // at 0x0
        ut::SndConstBuffer waveDataAddress;  // at 0x4
    };

    struct GroupTable {
        u32 count;            // at 0x0
        GroupAddress item[1]; // at 0x4
    };

    struct FileAddress {
        ut::SndConstBuffer address;          // at 0x0
        ut::SndConstBuffer waveDataAddress;  // at 0x4
    };

    struct FileTable {
        u32 count;           // at 0x0
        FileAddress item[1]; // at 0x4
    };

    const SoundArchive* mSoundArchive;  // at 0x10
    GroupTable* mGroupTable;            // at 0x14
    FileTable* mFileTable;              // at 0x18
    ut::SndBuffer mFileManager;         // at 0x1C
    // Remaining retail members (sound instances, player heap, parser)
    // are not exercised by the functions implemented in the TU.
};

}  // namespace snd
}  // namespace nw4r

#endif  // NW4R_SND_SOUND_ARCHIVE_PLAYER_H
