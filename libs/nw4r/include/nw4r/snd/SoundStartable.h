// nw4r::snd::SoundStartable (retail snd_SoundStartable.h).
#pragma once
#ifndef NW4R_SND_SOUND_STARTABLE_H
#define NW4R_SND_SOUND_STARTABLE_H

#include "nw4r/ut/IOStream.h"

namespace nw4r {
namespace snd {

class SoundHandle;

class SoundStartable {
public:
    enum StartResult {
        START_SUCCESS,
        START_ERR_LOW_PRIORITY,
        START_ERR_INVALID_LABEL_STRING,
        START_ERR_INVALID_SOUNDID,
        START_ERR_NOT_DATA_LOADED,
        START_ERR_NOT_ENOUGH_PLAYER_HEAP,
        START_ERR_CANNOT_OPEN_FILE,
        START_ERR_NOT_AVAILABLE,
        START_ERR_CANNOT_ALLOCATE_TRACK,
        START_ERR_NOT_ENOUGH_INSTANCE,
        START_ERR_INVALID_PARAMETER,
        START_ERR_INVALID_SEQ_START_LOCATION_LABEL,
        START_ERR_USER = 128,
        START_ERR_UNKNOWN = 255
    };

    struct StartInfo {
        enum EnableFlag {
            ENABLE_START_OFFSET = (1 << 0),
            ENABLE_PLAYER_ID = (1 << 1),
            ENABLE_PLAYER_PRIORITY = (1 << 2),
            ENABLE_ACTOR_PLAYER_ID = (1 << 3),
            ENABLE_SEQ_SOUND_INFO = (1 << 4)
        };

        enum StartOffsetType {
            START_OFFSET_TYPE_MILLISEC,
            START_OFFSET_TYPE_TICK,
            START_OFFSET_TYPE_SAMPLE
        };

        struct SeqSoundInfo {
            const void* seqDataAddress;     // at 0x0
            const char* startLocationLabel;  // at 0x4
        };

        u32 enableFlag;                  // at 0x0
        StartOffsetType startOffsetType;  // at 0x4
        s32 startOffset;                 // at 0x8
        u32 playerId;                    // at 0xC
        s32 playerPriority;              // at 0x10
        s32 actorPlayerId;               // at 0x14
        SeqSoundInfo seqSoundInfo;       // at 0x18
    };

    virtual ~SoundStartable();

    virtual StartResult detail_SetupSound(SoundHandle* pHandle, u32 id,
                                          bool hold,
                                          const StartInfo* pStartInfo) = 0;
    virtual u32 detail_ConvertLabelStringToSoundId(const char* pLabel) = 0;

    StartResult detail_StartSound(SoundHandle* pHandle, u32 id,
                                  const StartInfo* pStartInfo);
};

}  // namespace snd
}  // namespace nw4r

#endif  // NW4R_SND_SOUND_STARTABLE_H
