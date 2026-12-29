#ifndef EVENT_MOTIONDATA_H
#define EVENT_MOTIONDATA_H

#include "Event/CommonData.h"
#include "atn/Motion.h"

namespace Event {

class MotionData : public CommonData {
public:
    MotionData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mMotion(0) {}

    virtual void load();
    virtual void release();
    virtual int check() const;

    atn::Motion* GetMotion() const { return mMotion; }  // inlined in Event::Actor::SetMotion, the name is descriptive

private:
    atn::Motion* mMotion;  // +0x18
};

}  // namespace Event

#endif  // EVENT_MOTIONDATA_H
