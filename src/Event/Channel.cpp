#include "Event/Action.h"
#include "Event/FullName.h"
#include "MemoryTag.h"

namespace Event {

// Attributes of a channel in the file of the sequence.
static const ActionType::Param s_ChannelParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"type", CalcCrc32("type", 0), 32, ToParamDefault(0)},
    {"action_num", CalcCrc32("action_num", 0), 0, ToParamDefault(0)},
};

Channel::Channel(Section* section) : mSection(section), mType(0), mEnabled(1) {}

Action* Channel::AddAction(int variant) {
    mActions.push_back(boost::shared_ptr<Action>(new (MEMORY_TAG_4, "", "", 0) Action(this, variant)));
    return mActions.back().get();
}

// Removed by the linker. Reconstructed from the "." and the two errors of basic_string at 0x8075DA3D, behind the texts
// of the function above and in front of __sinit; Label, Section, Action and Cut have the same;
// the name and body are not proven.
std::string GetFullName(const Channel* channel) {
    std::string name = GetFullName(channel->mSection);
    name += ".";
    name += channel->GetName();
    return name;
}

}  // namespace Event
