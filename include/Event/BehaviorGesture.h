#pragma once
#ifndef EVENT_BEHAVIORGESTURE_H
#define EVENT_BEHAVIORGESTURE_H

#include "Event/ActionProcessor.h"
#include "atn/Singleton.h"

namespace Event {

class BehaviorGesture : public ActionProcessor, public atn::Singleton<BehaviorGesture> {
public:
    virtual int Update(Action* action);
    virtual int Notify(Action* action, int mode);
};

}  // namespace Event

#endif  // EVENT_BEHAVIORGESTURE_H
