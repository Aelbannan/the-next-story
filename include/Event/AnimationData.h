#pragma once
#ifndef EVENT_ANIMATIONDATA_H
#define EVENT_ANIMATIONDATA_H

#include "Event/CommonData.h"
#include "atn/D2A_Task.h"

namespace Event {

class AnimationData : public CommonData {
public:
    // Values of mType, named after the end of the file names.
    enum { TYPE_NONE = 0, TYPE_D2A = 1 };
    AnimationData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mType(TYPE_NONE) {
        mObject = 0;
    }

    virtual void load();
    virtual void release();
    virtual int check() const;

    atn::D2A_Task* GetObject() const { return mObject; }
    int GetType() const { return mType; }

private:
    atn::D2A_Task* mObject;
    int mType;
};

}  // namespace Event

#endif  // EVENT_ANIMATIONDATA_H
