#pragma once
#ifndef EVENT_ACTIONACTORBEHAVIOR_H
#define EVENT_ACTIONACTORBEHAVIOR_H

#include "Event/ActionProcessor.h"

namespace Event {

class ActionActorBehavior : public ActionProcessor, public atn::SingletonNoStatic<ActionActorBehavior> {
public:
    // Values of the parameter pace of the types moveto and follow. Names from the texts of s_ActorBehaviorPaces in
    // Event/ActionType.cpp, in this order.
    enum { PACE_WALK = 0, PACE_RUN = 1 };
    virtual int Update(Action* action);            // 0x80551104
    virtual int Notify(Action* action, int mode);  // 0x805510FC
    static ActionActorBehavior* instance_;
};

}  // namespace Event

#endif  // EVENT_ACTIONACTORBEHAVIOR_H
