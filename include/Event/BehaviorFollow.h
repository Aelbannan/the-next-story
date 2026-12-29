#pragma once
#ifndef EVENT_BEHAVIORFOLLOW_H
#define EVENT_BEHAVIORFOLLOW_H

#include "Event/ActionProcessor.h"
#include "atn/Singleton.h"

namespace Event {

class BehaviorFollow : public ActionProcessor, public atn::Singleton<BehaviorFollow> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
};

}  // namespace Event

#endif  // EVENT_BEHAVIORFOLLOW_H
