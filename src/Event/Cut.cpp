#include "Event/Sequence.h"
#include "Event/FullName.h"
#include "MemoryTag.h"

namespace Event {

static const ActionType::Selection s_SkipSelection[] = {
    {"none", "none"},
    {"next", "next"},
    {"all", "all"},
    {"fast", "fast"},
};
static const ActionType::Selection s_FadeSelection[] = {
    {"none", "none"},
    {"fade to black", "fade to black"},
    {"fade to white", "fade to white"},
    {"capture fade", "capture fade"},
};

// Attributes of a cut in the file of the sequence.
static const ActionType::Param s_CutParams[] = {
    {"name", CalcCrc32("name", 0), 28, ToParamDefault("")},
    {"id", CalcCrc32("id", 0), 0, ToParamDefault(0)},
    {"skip", CalcCrc32("skip", 0), 31, ToParamDefault(3), 4, s_SkipSelection},
    {"cinematic", CalcCrc32("cinematic", 0), 2, ToParamDefault(1)},
    {"next_cut", CalcCrc32("next_cut", 0), 26, ToParamDefault(-1)},
    {"in_effect", CalcCrc32("in_effect", 0), 31, ToParamDefault(0), 4, s_FadeSelection},
    {"in_duration", CalcCrc32("in_duration", 0), 0, ToParamDefault(0)},
    {"out_effect", CalcCrc32("out_effect", 0), 31, ToParamDefault(0), 4, s_FadeSelection},
    {"out_duration", CalcCrc32("out_duration", 0), 0, ToParamDefault(0)},
    {"label_num", CalcCrc32("label_num", 0), 0, ToParamDefault(0)},
    {"section_num", CalcCrc32("section_num", 0), 0, ToParamDefault(0)},
    {"length", CalcCrc32("length", 0), 0, ToParamDefault(0)},
};

Cut::Cut(Sequence* sequence, int id)
    : mSequence(sequence), mSkip(SKIP_NONE), mCinematic(1), mInEffect(EFFECT_NONE), mInDuration(0),
      mOutEffect(EFFECT_NONE),
      mOutDuration(0),
      mNextCut(-1), mLength(0), mLightCommandInfo(0, 0, 0, 0) {
    mId = id;
}

int Cut::GetNextCutId() const {
    return mNextCut;
}

Label* Cut::AddLabel(int id) {
    Sequence* sequence = mSequence;
    if (id == -1) {
        id = ++sequence->mMaxLabelId;
    } else if (id > sequence->mMaxLabelId) {
        sequence->mMaxLabelId = id;
    }
    mLabels.push_back(boost::shared_ptr<Label>(new (MEMORY_TAG_4, "", "", 0) Label(this, id)));
    return mLabels.back().get();
}

Section* Cut::AddSection(int type) {
    mSections.push_back(boost::shared_ptr<Section>(new (MEMORY_TAG_4, "", "", 0) Section(this, type)));
    return mSections.back().get();
}

const char* Cut::GetSkipTypeName(int type) const {
    switch (type) {
    case SKIP_NONE:
        return "none";
    case SKIP_NEXT:
        return "next";
    case SKIP_ALL:
        return "all";
    case SKIP_FAST:
        return "fast";
    case 4:
        return "unknow";
    default:
        return "<error>";
    }
}

// Removed by the linker. Reconstructed from the three errors of basic_string at 0x8075DC3B, behind the texts of the
// function above and in front of __sinit; Channel, Section, Label and Action have the same with a ".";
// the name and body are not proven.
std::string GetFullName(const Cut* cut) {
    return cut->GetName();
}

}  // namespace Event
