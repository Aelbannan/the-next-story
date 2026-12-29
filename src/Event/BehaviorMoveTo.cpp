#include "Event/BehaviorMoveTo.h"
#include "Event/Action.h"
#include "Event/ActionActorBehavior.h"
#include "Event/Actor.h"
#include "Event/Sequence.h"

#include "CharaTask.h"
#include "atn/MatrixUtil.h"
#include "atn/Vector3.h"

using atn::Vector3;

namespace Event {

int BehaviorMoveTo::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Actor* actor = FindActor(action);
        if (actor->GetChara() != 0) {
            Vector3 goal = action->GetActorPosition(1);
            float distance = action->GetParamFloat(5);
            CharaPointMove* pointMove = &actor->GetChara()->GetAIData()->mPointMove;
            pointMove->SetPosition(goal, actor->GetChara()->GetPosition(), 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
            pointMove->mGoalDistance = distance;
            pointMove->Start();
            actor->SetHasArrived(0);
        }
        break;
    }
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(action->GetParam(1)->GetActorId());
        if (actor->GetState() == Event::Actor::STATE_WORLD) {
            action->ParamToWorld(2);
        }
        break;
    }
    }
    return 0;
}

int BehaviorMoveTo::Update(Action* action) {
    Actor* actor = FindActor(action);
    CharaTask* chara = actor->GetChara();
    if (chara == 0) {
        actor->SetHasArrived(1);
        return 0;
    }
    Vector3 rotation = chara->GetRotation();
    float scale = 0.0f;
    CharaPointMove* pointMove = &chara->GetAIData()->mPointMove;
    if (pointMove->IsStopped() != 0 || actor->GetHasArrived() == 1) {
        actor->SetHasArrived(1);
    } else {
        pointMove->Update();
        Vector3 move = pointMove->GetMoveVector();
        scale = move.GetLength();
        if (scale > 1.0f) {
            scale = 1.0f;
        }
        if (scale > 0.1f) {
            rotation = atn::GetRotationFromDirection(move.GetNormalize());
        }
    }
    float factor = (action->GetParamInt(6) == ActionActorBehavior::PACE_WALK) ? 0.5f : 1.0f;
    scale *= factor;
    chara->MoveWithTurn(scale, rotation, 1.0f, 0);
    return 0;
}

}  // namespace Event
