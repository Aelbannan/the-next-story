#include "db/MotionCommandCommon.h"

#include "MemoryTag.h"

namespace db {

static const char* const sFileName = "/boot/motion_command_common.csv";

MotionCommandCommon* MotionCommandCommon::instance_;

inline MotionCommandCommon::MotionCommandCommon(atn::Task* parent) : atn::Task(parent), mData(0) {
    mHandle.LoadRequest(sFileName);
}

MotionCommandCommon* MotionCommandCommon::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) MotionCommandCommon(parent);
    }
    return instance_;
}

MotionCommandCommon::~MotionCommandCommon() {
    instance_ = 0;
}

bool MotionCommandCommon::Query() {
    if (mHandle.IsLoading()) {
        return false;
    }
    mData = mHandle.GetData();
    FreezeTask();
    return true;
}

}  // namespace db
