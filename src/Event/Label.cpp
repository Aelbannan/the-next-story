#include "Event/Sequence.h"
#include "Event/FullName.h"

namespace Event {

// Attributes of a label in the file of the sequence.
static const ActionType::Param s_LabelParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"id", CalcCrc32("id", 0), 0, ToParamDefault(0)},
    {"frame", CalcCrc32("frame", 0), 0, ToParamDefault(0)},
};

Label::Label(Cut* cut, int id) : mCut(cut), mFrame(0) {
    mId = id;
}

// Removed by the linker. Reconstructed from the "." and the two errors of basic_string at 0x8075DD20, in front of
// __sinit; Channel, Section, Action and Cut have the same; the name and body are not proven.
std::string GetFullName(const Label* label) {
    std::string name = GetFullName(label->mCut);
    name += ".";
    name += label->GetName();
    return name;
}

}  // namespace Event
