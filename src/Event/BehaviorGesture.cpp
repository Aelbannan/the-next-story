#include "Event/BehaviorGesture.h"
#include "Event/Action.h"
#include "Event/Actor.h"
#include "Event/Sequence.h"
#include "atn/Pad.h"
#include "atn/Vector3.h"

using atn::Vector3;

namespace Event {

int BehaviorGesture::Update(Action* action) {
    Actor* actor = FindActor(action);
    int keys[4];
    int motions[4];
    // BUG: parameter 0 is the type, so keys and motions are read one place too early.
    keys[0] = action->GetParamInt(0);
    motions[0] = action->GetParamInt(1);
    keys[1] = action->GetParamInt(2);
    motions[1] = action->GetParamInt(3);
    keys[2] = action->GetParamInt(4);
    motions[2] = action->GetParamInt(5);
    keys[3] = action->GetParamInt(6);
    motions[3] = action->GetParamInt(7);
    for (int i = 0; i < 4; i++) {
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, static_cast<atn::Pad::Key>(keys[i]))) {
            actor->SetMotion(0, motions[i], 0, 10, 0, 0, 1, 1.0f, 0.0f);
        }
    }
    return 0;
}

int BehaviorGesture::Notify(Action* action, int mode) {
    return 0;
}

}  // namespace Event
