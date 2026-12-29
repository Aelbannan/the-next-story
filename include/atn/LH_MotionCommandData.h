#ifndef ATN_LH_MOTIONCOMMANDDATA_H
#define ATN_LH_MOTIONCOMMANDDATA_H

#include "atn/LoadHandle.h"
#include "atn/MotionCommandData.h"

namespace atn {

// Default reader of a motion command file. The name is descriptive.
void ReadMotionCommands(MotionCommandData* sub, char* buffer, unsigned int size);  // 0x8011FFF8

class LH_MotionCommandData : public LoadHandle {
public:
    LH_MotionCommandData() : mCallback(ReadMotionCommands) {}

    virtual void LoadRequest(const char* name);

    void SetHoldBuffer(int holdBuffer);
    MotionCommandData* GetData() const;  // 0x80476CE4, name descriptive: the data of the file, null without a file

protected:
    MotionCommandCallback mCallback; // +0x08, copied into the core at +0x60
};

} // namespace atn

#endif // ATN_LH_MOTIONCOMMANDDATA_H
