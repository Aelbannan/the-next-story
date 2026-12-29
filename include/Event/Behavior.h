#pragma once
#ifndef EVENT_BEHAVIOR_H
#define EVENT_BEHAVIOR_H

namespace Event {
class ActionProcessor;
}

// The three objects behind the action "actor.behavior". The name of the header is descriptive.
void CreateBehaviors();                         // 0x8010D98C, name descriptive: sets them
Event::ActionProcessor* GetBehavior(int type);  // 0x8010DB54: BehaviorMoveTo, BehaviorFollow or BehaviorGesture

#endif  // EVENT_BEHAVIOR_H
