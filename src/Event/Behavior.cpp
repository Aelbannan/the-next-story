#include "Event/BehaviorFollow.h"
#include "Event/BehaviorGesture.h"
#include "Event/BehaviorMoveTo.h"

// The three objects behind the action "actor.behavior". The name of the file is descriptive.

namespace Event {

// Pointer that starts as 0. The name is descriptive. The array below is constructed with its constructor (0x8010DB68).
class BehaviorPointer {
public:
    BehaviorPointer() : mProcessor(0) {}
    BehaviorPointer& operator=(ActionProcessor* processor) {
        mProcessor = processor;
        return *this;
    }
    operator ActionProcessor*() const { return mProcessor; }

private:
    ActionProcessor* mProcessor;
};

// In the order of the types of the parameter "type" (Event::ActionType, s_ActorBehaviorTypes).
enum { BEHAVIOR_MOVE_TO, BEHAVIOR_FOLLOW, BEHAVIOR_GESTURE, BEHAVIOR_NUM };
static BehaviorPointer sBehaviors[BEHAVIOR_NUM];

}  // namespace Event

using namespace Event;

// 0x8010D98C
void CreateBehaviors() {
    for (int i = 0; i < BEHAVIOR_NUM; i++) {
        sBehaviors[i] = 0;
    }
    sBehaviors[BEHAVIOR_MOVE_TO] = BehaviorMoveTo::GetInstance();
    sBehaviors[BEHAVIOR_FOLLOW] = BehaviorFollow::GetInstance();
    sBehaviors[BEHAVIOR_GESTURE] = BehaviorGesture::GetInstance();
}

// 0x8010DB54
ActionProcessor* GetBehavior(int type) {
    return sBehaviors[type];
}
