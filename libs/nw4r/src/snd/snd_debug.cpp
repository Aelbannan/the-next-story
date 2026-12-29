#include <nw4r/snd/snd_debug.h>

#include <nw4r/types_nw4r.h>

namespace nw4r {
namespace snd {
namespace detail {

namespace {
u32 sDebugWarningFlag = 0x1F;
}

bool Debug_GetWarningFlag(DebugWarningFlag warning) {
    u32 flag = 0;

    switch (warning) {
    case DEBUG_WARNING_NOT_ENOUGH_INSTANCE:
        flag = 0x1F;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_SEQSOUND:
        flag = 1 << 0;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_STRMSOUND:
        flag = 1 << 1;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_WAVESOUND:
        flag = 1 << 2;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_SEQTRACK:
        flag = 1 << 3;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_STRMCHANNEL:
        flag = 1 << 4;
        break;
    }

    return (sDebugWarningFlag & flag) == flag;
}

DebugWarningFlag Debug_GetDebugWarningFlagFromSoundType(DebugSoundType type) {
    switch (type) {
    case DEBUG_SOUND_TYPE_SEQSOUND:
        return DEBUG_WARNING_NOT_ENOUGH_SEQSOUND;
    case DEBUG_SOUND_TYPE_STRMSOUND:
        return DEBUG_WARNING_NOT_ENOUGH_STRMSOUND;
    case DEBUG_SOUND_TYPE_WAVESOUND:
        return DEBUG_WARNING_NOT_ENOUGH_WAVESOUND;
    default:
        return DEBUG_WARNING_NOT_ENOUGH_SEQSOUND;
    }
}

const char* Debug_GetSoundTypeString(DebugSoundType type) {
    switch (type) {
    case DEBUG_SOUND_TYPE_SEQSOUND:
        return "seq";
    case DEBUG_SOUND_TYPE_STRMSOUND:
        return "strm";
    case DEBUG_SOUND_TYPE_WAVESOUND:
        return "wave";
    default:
        return "";
    }
}

} // namespace detail

} // namespace snd

} // namespace nw4r
