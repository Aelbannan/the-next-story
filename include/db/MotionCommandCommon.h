#pragma once
#ifndef DB_MOTIONCOMMANDCOMMON_H
#define DB_MOTIONCOMMANDCOMMON_H

#include "atn/LH_MotionCommandData.h"
#include "atn/Task.h"

namespace db {

// Keeps the motion commands that all characters share. sizeof 0x58, created by SetTask with the constructor
// inlined, primary vtable 0x807830C0.
class MotionCommandCommon : public atn::Task {
public:
    // 0x80218720, the name is in LastWorld_tools.rso.
    static MotionCommandCommon* SetTask(atn::Task* parent);

    explicit MotionCommandCommon(atn::Task* parent);
    virtual ~MotionCommandCommon();  // slot 0, 0x802187E4
    virtual bool Query();            // slot 1, 0x80218858

    const atn::MotionCommandData* GetData() const { return mData; }  // inlined in 0x8012111C, name descriptive

    static MotionCommandCommon* instance_;  // 0x8087F2A8

private:
    atn::LH_MotionCommandData mHandle;  // +0x48
    atn::MotionCommandData* mData;      // +0x54: 0 until the file has been loaded
};

}  // namespace db

#endif  // DB_MOTIONCOMMANDCOMMON_H
