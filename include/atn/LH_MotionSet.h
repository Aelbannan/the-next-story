#ifndef ATN_LH_MOTIONSET_H
#define ATN_LH_MOTIONSET_H

#include "atn/LoadHandle.h"

namespace atn {

class Model;

class LH_MotionSet : public LoadHandle {
public:
    // The function finds the number of a motion by its name. Inlined at 0x80135538.
    explicit LH_MotionSet(int (*getMotionNo)(const char* name)) : mGetMotionNo(getMotionNo) {}

    virtual void LoadRequest(const char* name);

    // 0x80477694, name descriptive: loads the file without sharing it with other handles
    void LoadUnshared(const char* name);
    void LoadMotion(Model& model);       // 0x804776F4: gives the motions to a model

protected:
    int (*mGetMotionNo)(const char* name); // +0x08, copied into the core at +0x64
};

} // namespace atn

#endif // ATN_LH_MOTIONSET_H
