#include "Event/Sequence.h"
#include "Event/FullName.h"
#include "MemoryTag.h"

namespace Event {

static const ActionType::Selection s_TypeSelection[] = {
    {"director", "director"},
    {"camera", "camera"},
    {"character", "character"},
    {"dialog", "dialog"},
};
static const ActionType::Selection s_CameraSelection[] = {
    {"main", "main"},
    {"sub 1", "sub 1"},
    {"sub 2", "sub 2"},
    {"sub 3", "sub 3"},
};
static const ActionType::Selection s_DialogSelection[] = {
    {"left", "left"},
    {"right", "right"},
    {"sub", "sub"},
    {"narration", "narration"},
};

// Attributes of a section in the file of the sequence, one table for each type.
static const ActionType::Param s_DirectorParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"type", CalcCrc32("type", 0), 33, ToParamDefault(1), 4, s_TypeSelection},
    {"id", CalcCrc32("id", 0), 0, ToParamDefault(0)},
    {"channel_num", CalcCrc32("channel_num", 0), 0, ToParamDefault(0)},
};
static const ActionType::Param s_CameraParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"type", CalcCrc32("type", 0), 33, ToParamDefault(2), 4, s_TypeSelection},
    {"id", CalcCrc32("id", 0), 31, ToParamDefault(0), 4, s_CameraSelection},
    {"channel_num", CalcCrc32("channel_num", 0), 0, ToParamDefault(0)},
};
static const ActionType::Param s_CharacterParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"type", CalcCrc32("type", 0), 33, ToParamDefault(3), 4, s_TypeSelection},
    {"id", CalcCrc32("id", 0), 7, ToParamDefault(0)},
    {"channel_num", CalcCrc32("channel_num", 0), 0, ToParamDefault(0)},
};
static const ActionType::Param s_DialogParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"type", CalcCrc32("type", 0), 33, ToParamDefault(4), 4, s_TypeSelection},
    {"id", CalcCrc32("id", 0), 31, ToParamDefault(0), 4, s_DialogSelection},
    {"channel_num", CalcCrc32("channel_num", 0), 0, ToParamDefault(0)},
};

Section::Section(Cut* cut, int type) : mCut(cut), mType(0), mId(0), mEnabled(1) {}

Channel* Section::AddChannel() {
    mChannels.push_back(boost::shared_ptr<Channel>(new (MEMORY_TAG_4, "", "", 0) Channel(this)));
    return mChannels.back().get();
}

// Removed by the linker. Reconstructed from the "." and the two errors of basic_string at 0x8075DEA5, behind the texts
// of the function above and in front of __sinit; Channel, Label, Action and Cut have the same;
// the name and body are not proven.
std::string GetFullName(const Section* section) {
    std::string name = GetFullName(section->mCut);
    name += ".";
    name += section->GetName();
    return name;
}

}  // namespace Event
