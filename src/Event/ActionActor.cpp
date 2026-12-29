#include "Event/ActionActor.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/ModelChunk.h"
#include "atn/NodeChunk.h"
#include "atn/PBoneInterface.h"
#include "atn/RenderManager.h"
#include "db/EquipParam.h"
#include "std/ios_base/Init.h"

// Distance of two points, weak at 0x805523E0; the name is descriptive.
inline float GetDistance(const atn::Vector3& a, const atn::Vector3& b) {
    return (b - a).GetLength();
}

// Limits a value. The instance for float is weak at 0x80552434,
// behind the other weak functions of UpdateActorPosition: a template.
// The names are descriptive.
template <typename T>
inline T Clamp(T value, T min, T max) {
    return atn::Max(min, atn::Min(max, value));
}

// The names of these are descriptive.
static inline float RandomRange(float range) {
    float value = 2.0f * range * (rand() / 32767.0f);
    return value - range;
}

// Frames until the fade in of an action is over.
static inline float CalcFadeInRest(float frame, int start, int fadeIn) {
    float rest = start + fadeIn - frame;
    if (rest < Event::Manager::GetInstance()->GetFrameStep()) {
        rest = 0.0f;
    }
    return rest;
}
static inline float GetFadeInRest(Event::Action* action) {
    return CalcFadeInRest(action->GetSequence()->GetFrame(), action->GetStartFrame(), action->GetFadeIn());
}

inline void Event::Actor::SetDirection(const atn::Vector3& direction) {
    SetRotation(atn::GetRotationFromDirection(direction));
}

// Turns a displacement that takes some frames into the part of one update. The name is descriptive.
void DisplacementToVelocity(atn::Vector3* displacement, float frames) {
    float length = displacement->GetLength();
    if (length > 0.0f) {
        float velocity = length / frames;
        float step = Event::Manager::s_Instance->mFrameStep;
        velocity = velocity * step;
        displacement->Normalize();
        *displacement *= velocity;
    }
}

// Moves the actor of an ActionActorPosition; rest: frames until the fade in is over. Descriptive name.
void UpdateActorPosition(Event::Action* action, float rest) {
    Event::Section* section = action->GetSection();
    Event::Sequence* sequence = action->GetSequence();
    Event::Actor* actor = sequence->GetActors().Find(section->GetId());
    atn::Vector3 oldPosition = actor->GetPosition();
    int syncUse = 0;
    int syncMot = 0;
    int type = action->GetParam(0)->GetInt();
    if (type == Event::ActionActorPosition::TYPE_POINT) {
        // Position relative to an actor or one of its nodes.
        int targetId = action->GetParam(1)->GetActorId();
        Event::Actor* target = sequence->GetActors().Find(targetId);
        atn::Vector3 offset = action->GetParamVector(3);
        int isLocalPos = action->GetParam(6)->GetFlag();
        int isLocalAng = action->GetParam(10)->GetFlag();
        if (target->IsWorld()) {
            offset = sequence->ToWorldPosition(offset);
        }
        atn::Vector3 position = target->GetPosition();
        atn::Vector3 current = actor->GetPosition();
        const atn::Matrix3x4* matrix = 0;
        atn::ModelBase* model = target->GetModel();
        if (model != 0) {
            unsigned int nodeId = action->GetParam(2)->GetNodeId();
            matrix = model->GetNodeMatrixByCrc(nodeId);
            if (matrix != 0) {
                position.Set(0.0f, 0.0f, 0.0f);
            }
        }
        position += offset;
        atn::Vector3 rotation = atn::constant::VEC3_ZERO;
        atn::Vector3 direction = position - current;
        int facing = action->GetParam(11)->GetFlag();
        if (facing) {
            if (matrix == 0) {
                rotation = atn::GetRotationFromDirection(direction);
            }
        } else {
            rotation = action->GetParamRotation(7);
            atn::DegreeToRadian(rotation);
            if (target->IsWorld()) {
                rotation.y = sequence->ToWorldAngle(rotation.y);
            }
            if (isLocalAng && matrix == 0) {
                rotation += action->GetParamRotation(14);
            }
        }
        if (rest > 0.0f) {
            float rate = 1.0f - rest / action->GetFadeIn();
            rate = Event::Manager::GetInstance()->GetTransCurveValue(actor->GetPositionTransCurve(), rate);
            atn::Vector3 start = actor->GetStartPosition();
            atn::Vector3 way = position - start;
            float length = way.GetLength();
            if (length > 0.0f) {
                way.Normalize();
                length *= rate;
            }
            if (matrix == 0) {
                actor->SetPosition(start + length * way);
            } else {
                atn::Matrix3x4 nodeMatrix(*matrix);
                atn::Vector3 nodeWay = position + nodeMatrix.GetTranslation() - start;
                float nodeLength = nodeWay.GetLength();
                if (nodeLength > 0.0f) {
                    nodeWay.Normalize();
                    nodeLength *= rate;
                }
                atn::Vector3 nodePosition = start + nodeLength * nodeWay;
                offset = nodePosition - nodeMatrix.GetTranslation();
            }
            if (!facing || direction.GetLength() > 0.0f) {
                atn::Vector3 startRotation = actor->GetStartRotation();
                atn::Vector3 turn = rotation - startRotation;
                DisplacementToVelocity(&turn, rest);
                rotation = startRotation + turn;
                actor->SetRotation(rotation);
                actor->SetStartRotation(rotation);
            }
        } else {
            if (matrix == 0) {
                actor->SetStartPosition(position);
            } else {
                atn::Vector3 nodePosition = position + matrix->GetTranslation();
                actor->SetStartPosition(nodePosition);
            }
            actor->SetPosition(position);
            if (!facing || direction.GetLength() > 0.0f) {
                actor->SetRotation(rotation);
                actor->SetStartRotation(rotation);
            }
        }
        atn::Matrix3x4 local = atn::Matrix3x4::GetIdentity();
        if (matrix != 0 &&
            (actor->GetState() == Event::Actor::STATE_PLAYER || actor->GetState() == Event::Actor::STATE_CHARA)) {
            atn::Matrix3x4 nodeRotation(*matrix);
            nodeRotation.ClearTranslation();
            if (!facing && !isLocalAng) {
                rotation += atn::GetRotationFromDirection(nodeRotation.GetRow2());
            }
            if (!isLocalPos) {
                nodeRotation.Transpose();
                offset.Transform(nodeRotation);
                position = offset;
            }
            local = atn::EulerMatrixYXZ(rotation);
            local.SetTranslation(position);
        }
        actor->SetParentMatrix(matrix, 1, 1, local);
        syncUse = action->GetParam(12)->GetFlag();
        syncMot = action->GetParam(13)->GetMotionNo();
    } else if (type == Event::ActionActorPosition::TYPE_PATH) {
        // Position on a path.
        if (action->GetParam(1)->GetDataId() != -1) {
            float rate = Clamp(1.0f - rest / action->GetFadeIn(), 0.0f, 1.0f);
            atn::Vector3 position = sequence->ToWorldPosition(actor->GetPathPosition(rate));
            actor->SetPosition(position);
            int facing = action->GetParam(2)->GetInt();
            if (facing != Event::ActionActorPosition::FACING_NONE) {
                float before = Clamp(rate - 0.001f, 0.0f, 1.0f);
                float after = Clamp(rate + 0.001f, 0.0f, 1.0f);
                atn::Vector3 from = sequence->ToWorldPosition(actor->GetPathPosition(before));
                atn::Vector3 to = sequence->ToWorldPosition(actor->GetPathPosition(after));
                if (facing == Event::ActionActorPosition::FACING_HORIZONTAL) {
                    actor->SetRotationY(atn::GetRotationFromDirection(to - from).y);
                } else if (facing == Event::ActionActorPosition::FACING_3D) {
                    actor->SetDirection(to - from);
                }
            }
        }
        syncUse = action->GetParam(3)->GetFlag();
        syncMot = action->GetParam(4)->GetMotionNo();
    } else if (type == Event::ActionActorPosition::TYPE_POINT_POSITION) {
        // Position without a rotation.
        int targetId = action->GetParam(1)->GetActorId();
        Event::Actor* target = sequence->GetActors().Find(targetId);
        atn::Vector3 position = target->GetPosition();
        atn::Vector3 offset = action->GetParamVector(3);
        if (target->IsWorld()) {
            offset = sequence->ToWorldPosition(offset);
        }
        atn::ModelBase* model = target->GetModel();
        if (model != 0) {
            const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(action->GetParam(2)->GetNodeId());
            if (matrix != 0) {
                position = matrix->GetTranslation();
                atn::Matrix3x4 nodeRotation(*matrix);
                nodeRotation.ClearTranslation();
                if (action->GetParam(6)->GetFlag()) {
                    offset.Transform(nodeRotation);
                }
            }
        }
        position += offset;
        if (rest > 0.0f) {
            float rate = 1.0f - rest / action->GetFadeIn();
            rate = Event::Manager::GetInstance()->GetTransCurveValue(actor->GetPositionTransCurve(), rate);
            atn::Vector3 start = actor->GetStartPosition();
            atn::Vector3 way = position - start;
            float length = way.GetLength();
            if (length > 0.0f) {
                way.Normalize();
                length *= rate;
            }
            actor->SetPosition(start + length * way);
        } else {
            actor->SetStartPosition(position);
            actor->SetPosition(position);
        }
        syncUse = action->GetParam(8)->GetFlag();
        syncMot = action->GetParam(9)->GetMotionNo();
    } else if (type == Event::ActionActorPosition::TYPE_POINT_ORIENTATION) {
        // Rotation without a position.
        int targetId = action->GetParam(1)->GetActorId();
        Event::Actor* target = sequence->GetActors().Find(targetId);
        const atn::Matrix3x4* matrix = action->GetNodeMatrix(1);
        int isLocalAng = action->GetParam(6)->GetFlag();
        atn::Vector3 rotation = action->GetParamRotation(3);
        atn::DegreeToRadian(rotation);
        if (target->IsWorld()) {
            rotation.y = sequence->ToWorldAngle(rotation.y);
        }
        atn::Vector3 startRotation = actor->GetStartRotation();
        if (isLocalAng && matrix == 0) {
            rotation += action->GetParamRotation(7);
        }
        if (rest > 0.0f) {
            if (matrix == 0) {
                atn::Vector3 turn = rotation - startRotation;
                DisplacementToVelocity(&turn, rest);
                rotation = startRotation + turn;
                actor->SetRotation(rotation);
                actor->SetStartRotation(rotation);
            }
        } else {
            if (matrix == 0) {
                actor->SetRotation(rotation);
            }
            actor->SetStartRotation(rotation);
        }
        atn::Matrix3x4 local = atn::Matrix3x4::GetIdentity();
        if (matrix != 0) {
            local = atn::EulerMatrixYXZ(rotation);
        }
        actor->SetParentMatrix(matrix, 0, 1, local);
    }
    if (syncUse) {
        actor->FitMotionSpeed(GetDistance(oldPosition, actor->GetPosition()), syncMot);
    }
}

namespace Event {

// Gives the points of a path to the actor. The name is descriptive.
static inline void SetPath(Actor* actor, const Path* path) {
    std::vector<atn::Vector3> points(path->mPoints.size());
    for (int i = 0; i < (int)path->mPoints.size(); i++) {
        points[i] = path->mPoints[i].mPosition;
    }
    actor->mPath.Create(points);
}

int ActionActorPosition::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        int type = action->GetParamInt(0);
        if (type == TYPE_POINT) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(section->GetId());
            action->SetParamRotation(14, actor->GetRotation());
            if (action->GetParamInt(12) != 0) {
                actor->SetMotion(Actor::MOTION_PART_ALL, action->GetParamInt(13), 1, 10, sequence, 0, 1, 1.0f, 0.0f);
            }
            if (action->GetFadeIn() > 0) {
                actor->mPositionTransCurve = Manager::GetInstance()->AddTransCurve(action->GetParamInt(17));
            }
            UpdateActorPosition(action, GetFadeInRest(action));
        } else if (type == TYPE_PATH) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(section->GetId());
            int pathId = action->GetParamInt(1);
            if (pathId != -1) {
                Path* path = sequence->mPaths.Find(pathId);
                if (path != 0) {
                    SetPath(actor, path);
                }
            }
            if (action->GetParamInt(3) != 0) {
                actor->SetMotion(Actor::MOTION_PART_ALL, action->GetParamInt(4), 1, 10, sequence, 0, 1, 1.0f, 0.0f);
            }
        } else if (type == TYPE_POINT_POSITION) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(section->GetId());
            if (action->GetParamInt(8) != 0) {
                actor->SetMotion(Actor::MOTION_PART_ALL, action->GetParamInt(9), 1, 10, sequence, 0, 1, 1.0f, 0.0f);
            }
            if (action->GetFadeIn() > 0) {
                actor->mPositionTransCurve = Manager::GetInstance()->AddTransCurve(action->GetParamInt(10));
            }
        } else if (type == TYPE_POINT_ORIENTATION) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(section->GetId());
            action->SetParamRotation(7, actor->GetRotation());
        }
        break;
    }
    case MODE_END: {
        int type = action->GetParamInt(0);
        if ((type == TYPE_POINT || type == TYPE_POINT_POSITION) && action->GetFadeIn() > 0) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            Actor* actor = sequence->GetActors().Find(section->GetId());
            Manager::s_Instance->RemoveTransCurve(actor->mPositionTransCurve);
        }
        break;
    }
    case MODE_SKIP:
        if (action->GetParamInt(0) == TYPE_PATH) {
            int pathId = action->GetParamInt(1);
            if (pathId != -1) {
                Section* section = action->GetSection();
                Sequence* sequence = action->GetSequence();
                Actor* actor = sequence->GetActors().Find(section->GetId());
                Path* path = sequence->mPaths.Find(pathId);
                if (path != 0) {
                    SetPath(actor, path);
                }
            }
        }
        UpdateActorPosition(action, 0.0f);
        break;
    case MODE_IMPORT:
        if (action->GetParamInt(0) == TYPE_POINT) {
            Sequence* sequence = action->GetSequence();
            Actor* target = sequence->GetActors().Find(action->GetParamInt(1));
            if (target->GetState() == Actor::STATE_WORLD) {
                action->ParamToWorld(3);
                float angle = sequence->ToWorldAngle(atn::math::DegreeToRadian(action->GetParamFloat(8)));
                action->SetParam(8, Param::TYPE_ANGLE, atn::RadToDeg(angle));
            }
        }
        break;
    }
    return 0;
}

int ActionActorPosition::Update(Action* action) {
    UpdateActorPosition(action, GetFadeInRest(action));
    return 0;
}

int ActionActorMotion::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        int transition = action->GetParamInt(0);
        int motion = action->GetParamInt(1);
        float speed = action->GetParamFloat(2);
        float start = (float)action->GetParamInt(3);
        int loop = action->GetParamInt(4);
        int partMot = action->GetParamInt(5);
        int upMot = action->GetParamInt(6);
        float upSpeed = action->GetParamFloat(7);
        float upStart = (float)action->GetParamInt(8);
        int upLoop = action->GetParamInt(9);
        int useRefMatrix = action->GetParamInt(10);
        int eyeMotion = action->GetParamInt(11);
        actor->SetRefMatrix(useRefMatrix);
        int slot = actor->AddMotion(action);
        if (slot != -1) {
            if (partMot) {
                actor->SetMotion(Actor::MOTION_PART_LOWER, motion, loop, transition, sequence, slot, eyeMotion, speed,
                                 start);
                actor->SetMotion(Actor::MOTION_PART_UPPER, upMot, upLoop, transition, sequence, slot, eyeMotion,
                                 upSpeed, upStart);
            } else {
                actor->SetMotion(Actor::MOTION_PART_ALL, motion, loop, transition, sequence, slot, eyeMotion, speed,
                                 start);
                actor->EndMotion(Actor::MOTION_PART_UPPER, 0, 0);
            }
        }
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        actor->RemoveMotion(action);
        break;
    }
    }
    return 0;
}

int ActionActorFacial::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        int motionNo = action->GetParamInt(0);
        float speed = action->GetParamFloat(1);
        float start = (float)action->GetParamInt(2);
        int eyes = action->GetParamInt(4);
        int neck = action->GetParamInt(5);
        int hair = action->GetParamInt(6);
        actor->SetFacialMotion(motionNo, sequence, eyes, neck, hair, action->GetParamFloat(7));
    }
    return 0;
}

}  // namespace Event

// "cont_cam_eye": the eyes of the actor look at the camera, with a random blur. The name is descriptive.
void LookAtCamera(Event::Action* action, float frame) {
    Event::Section* section = action->GetSection();
    Event::Sequence* sequence = action->GetSequence();
    Event::Actor* actor = sequence->GetActors().Find(section->GetId());
    float time = frame - action->mStartFrame;
    float rate = 1.0f;
    Event::Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
    unsigned int nodeId = action->GetParam(1)->GetNodeId();
    atn::Vector3 position = atn::RenderManager::Order()->GetCamera().GetPosition();
    float eyeSpeedMax = action->GetParamFloat(14);
    int fadeIn = action->GetFadeIn();
    int fadeOut = action->GetFadeOut();
    int length = action->GetLength();
    if (fadeIn > time && fadeIn >= 1) {
        eyeSpeedMax *= time / fadeIn;
    } else if (length - fadeOut < time && fadeOut >= 1) {
        eyeSpeedMax *= (length - time) / fadeOut;
    }
    eyeSpeedMax = atn::math::DegreeToRadian(eyeSpeedMax);
    float blrX = fabsf(atn::math::DegreeToRadian(action->GetParamFloat(10)));
    float blrY = fabsf(atn::math::DegreeToRadian(action->GetParamFloat(11)));
    atn::Vector3 offset = atn::constant::VEC3_ZERO;
    offset.x = RandomRange(blrX);
    offset.y = RandomRange(blrY);
    actor->LookAt(target, nodeId, position, 0, offset, 1, rate, eyeSpeedMax);
}

// "blr_x", "blr_y": moves the eyes a part of the way to the next random direction. The name is descriptive.
void UpdateEyesBlur(Event::Action* action, atn::Vector3* offset, const atn::Vector3* goal, int angOnly,
                            float frames) {
    Event::Section* section = action->GetSection();
    Event::Sequence* sequence = action->GetSequence();
    Event::Actor* actor = sequence->GetActors().Find(section->GetId());
    float rate = 1.0f;
    Event::Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
    unsigned int nodeId = action->GetParam(1)->GetNodeId();
    *offset = atn::Lerp(*offset, *goal, 1.0f / frames);
    if (angOnly) {
        atn::Vector3 angle;
        angle.x = atn::math::DegreeToRadian(action->GetParamFloat(6));
        angle.y = atn::math::DegreeToRadian(action->GetParamFloat(7));
        angle.z = atn::math::DegreeToRadian(action->GetParamFloat(8));
        actor->LookAt(target, nodeId, angle, angOnly, *offset, 0, rate, 0.0f);
    } else {
        atn::Vector3 position = action->GetParamVector(2);
        if (target->GetState() == Event::Actor::STATE_WORLD) {
            position = sequence->ToWorldPosition(position);
        }
        actor->LookAt(target, nodeId, position, angOnly, *offset, 0, rate, 0.0f);
    }
}

// Turns the eyes while the action fades in and after it. angOnly is the parameter that the table calls "ang_onry". The
// name of the function is descriptive.
void UpdateEyes(Event::Action* action, int length, const atn::Vector3* start, int angOnly, float rest,
                            float frame) {
    Event::Section* section = action->GetSection();
    Event::Sequence* sequence = action->GetSequence();
    Event::Actor* actor = sequence->GetActors().Find(section->GetId());
    float speed = 1.0f;
    Event::Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
    unsigned int nodeId = action->GetParam(1)->GetNodeId();
    int fadeIn = action->mFadeIn;
    float rate = 1.0f;
    if (rest > 0.0f) {
        rate -= rest / fadeIn;
        int curve = actor->mEyesTransCurve;
        rate = Event::Manager::GetInstance()->GetTransCurveValue(curve, rate);
    }
    if (angOnly) {
        atn::Vector3 angle;
        angle.x = atn::math::DegreeToRadian(action->GetParamFloat(6));
        angle.y = atn::math::DegreeToRadian(action->GetParamFloat(7));
        angle.z = atn::math::DegreeToRadian(action->GetParamFloat(8));
        atn::Vector3 rotation;
        rotation = atn::constant::VEC3_ZERO;
        rotation += angle;
        if (1.0f == rate) {
            rotation = angle;
            actor->mEyesRotation = angle;
        } else {
            atn::Vector3 from = actor->mEyesRotation;
            atn::Vector3 turn = rotation - from;
            rotation = from + rate * turn;
        }
        actor->LookAt(target, nodeId, rotation, angOnly, atn::constant::VEC3_ZERO, 0, speed, 0.0f);
    } else {
        atn::Vector3 offset;
        offset.x = action->GetParamFloat(2);
        offset.y = action->GetParamFloat(3);
        offset.z = action->GetParamFloat(4);
        atn::Vector3 present = actor->mEyesPosition;
        atn::Vector3 position = target->GetPosition();
        if (target->GetModel() != 0) {
            const atn::Matrix3x4* matrix = target->GetModel()->GetNodeMatrixByCrc(nodeId);
            if (matrix != 0) {
                position = matrix->GetTranslation();
            }
        }
        position += offset;
        if (1.0f == rate) {
            atn::Vector3 direction = position - actor->GetPosition();
            if (direction.GetLength() > 0.0f) {
                direction.Normalize();
                atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
                atn::Vector3 actorRotation = atn::GetRotationFromDirection(actor->GetDirection());
                rotation -= actorRotation;
            }
            position = offset;
            actor->mEyesPosition = position;
        } else {
            atn::Vector3 from = actor->mEyesPosition;
            atn::Vector3 way = position - from;
            float distance = way.GetLength();
            if (distance > 0.0f) {
                distance *= rate;
                way.Normalize();
            }
            position = from + distance * way;
            present = position;
        }
        actor->LookAt(target, nodeId, position, angOnly, atn::constant::VEC3_ZERO, 0, speed, 0.0f);
    }
}

namespace Event {

int ActionActorEyes::Update(Action* action) {
    float frame = action->GetSequence()->GetFrame();
    float blrInter = action->GetParamFloat(12);
    int contCamEye = action->GetParamInt(13);
    int angOnly = action->GetParamInt(9);
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    Actor* actor = sequence->GetActors().Find(section->GetId());
    int start = action->GetStartFrame();
    float time = frame - start;  // unused here; LookAtCamera has the same line, inferred from the stack places after it
    Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
    int end = action->GetEndFrame();
    int fadeOut = action->mFadeOut;
    int length = action->GetLength();
    if (fadeOut > 0 && end - sequence->GetFrame() < fadeOut) {
        return 0;
    }
    if (contCamEye) {
        LookAtCamera(action, frame);
        return 0;
    }
    int isRandom = 1;
    if (blrInter <= 0.0f) {
        isRandom = 0;
    }
    if (start + action->GetFadeIn() > frame || end - fadeOut < frame) {
        isRandom = 0;
    }
    if (isRandom) {
        if (actor->mEyesBlur.mFrame <= 0) {
            target = sequence->GetActors().Find(action->GetParamInt(0));
            float blrX = fabsf(atn::math::DegreeToRadian(action->GetParamFloat(10)));
            float blrY = fabsf(atn::math::DegreeToRadian(action->GetParamFloat(11)));
            actor->mEyesBlur.mGoal.Set(RandomRange(blrX), RandomRange(blrY), 0.0f);
            actor->mEyesBlur.mFrame = (int)blrInter;
        } else {
            UpdateEyesBlur(action, &actor->mEyesBlur.mCurrent, &actor->mEyesBlur.mGoal, angOnly, blrInter);
            actor->mEyesBlur.mFrame--;
        }
    } else {
        UpdateEyes(action, length, &actor->mEyesBlur.mStart, angOnly,
                    CalcFadeInRest(action->GetSequence()->GetFrame(), start, action->GetFadeIn()), frame);
        return 0;
    }
    return 0;
}

int ActionActorEyes::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        // The speed, the target and the node are not used here, but the game reads what they need.
        int fadeIn = action->GetFadeIn();
        float speed = fadeIn > 0 ? 2.0f / fadeIn : 1.0f;
        Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
        unsigned int nodeId = action->GetParam(1)->GetNodeId();
        int angOnly = action->GetParamInt(9);
        if (action->GetFadeIn() > 0) {
            actor->mEyesTransCurve = Manager::s_Instance->AddTransCurve(action->GetParamInt(15));
        }
        if (angOnly) {
            if (actor->mResetEyes) {
                atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
                actor->mEyesRotation = rotation;
                actor->mResetEyes = 0;
            }
        } else if (actor->mResetEyes) {
            atn::Vector3 position = actor->GetPosition();
            if (actor->GetModel() != 0) {
                const atn::Matrix3x4* eye = actor->GetModel()->GetNodeMatrix("eye_R");
                const atn::Matrix3x4* reference = actor->GetModel()->GetNodeMatrix("reference");
                if (eye != 0 && reference != 0) {
                    float height = eye->GetTranslation().y - reference->GetTranslation().y;
                    atn::Vector3 center = reference->GetTranslation();
                    center.y += height;
                    float distance = (center - position).GetLength();
                    position = center;
                }
            }
            position += actor->GetDirection() * 10.0f;
            actor->mEyesPosition = position;
            actor->mResetEyes = 0;
            actor->mEyesBlur.mResetPosition = position;
        }
        actor->mEyesBlur.mFrame = 0;
        break;
    }
    case MODE_FADE_OUT: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        if (action->GetFadeIn() > 0) {
            Manager::GetInstance()->RemoveTransCurve(actor->mEyesTransCurve);
        }
        if (action->GetParamInt(5) == 0) {
            int fadeOut = action->GetFadeOut();
            float speed = fadeOut > 0 ? 2.0f / fadeOut : 1.0f;
            actor->EndEyes(speed);
        }
        break;
    }
    case MODE_END: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        if (action->GetParamInt(5) == 0) {
            actor->EndEyes(1.0f);
            actor->mEyesBlur.mStart = atn::constant::VEC3_ZERO;
        } else {
            atn::Vector3 angle;
            angle.x = atn::math::DegreeToRadian(action->GetParamFloat(6));
            angle.y = atn::math::DegreeToRadian(action->GetParamFloat(7));
            angle.z = atn::math::DegreeToRadian(action->GetParamFloat(8));
            actor->mEyesBlur.mStart = angle;
        }
    }
    // BUG: the break is missing, the position is converted a second time.
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        int targetId = action->GetParamInt(0);
        Actor* target = sequence->GetActors().Find(targetId);
        if (target->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(2);
        }
        break;
    }
    }
    return 0;
}

int ActionActorPose::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        PoseData* pose = sequence->mPoses.Find(action->GetParam(0)->GetDataId());
        atn::ModelBase* model = actor->GetModel();
        if (model != 0) {
            atn::SimpleVector<atn::ModelNodeVariation> variations(actor->mSavedState.mNodeVars);
            for (int i = 0; i < (int)pose->GetElements().size(); i++) {
                const atn::ModelNodeVariation& element = pose->GetElements()[i];
                int index = -1;
                for (int j = 0; j < (int)variations.size(); j++) {
                    if (element.mNameCrc == variations[j].mNameCrc) {
                        index = j;
                        break;
                    }
                }
                if (index >= 0) {
                    variations[index] = element;
                } else {
                    variations.push_back(element);
                }
            }
            model->SetNodeVariations(variations);
        }
    }
    return 0;
}

int ActionActorHeading::Update(Action* action) {
    if (!(action->GetSequence()->GetFrame() >= 1.0f)) {
        return 0;
    }
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    Actor* actor = sequence->GetActors().Find(section->GetId());
    Actor* target = sequence->GetActors().Find(action->GetParamInt(0));
    unsigned int nodeId = action->GetParam(1)->GetNodeId();
    atn::Vector3 offset;
    offset.x = action->GetParamFloat(2);
    offset.y = action->GetParamFloat(3);
    offset.z = action->GetParamFloat(4);
    atn::Vector3 angle;
    angle.x = atn::math::DegreeToRadian(action->GetParamFloat(5));
    angle.y = atn::math::DegreeToRadian(action->GetParamFloat(6));
    angle.z = atn::math::DegreeToRadian(action->GetParamFloat(7));
    if (target->GetState() == Actor::STATE_WORLD) {
        offset = sequence->ToWorldPosition(offset);
    }
    float rate = 1.0f;
    if (action->GetFadeIn() > 0) {
        float frame = sequence->GetFrame();
        float rest = action->GetFadeIn() + action->GetStartFrame() - frame;
        if (rest > 0.0f) {
            int curve = actor->mHeadingTransCurve;
            rate = Manager::GetInstance()->GetTransCurveValue(curve, rate - rest / action->GetFadeIn());
        }
    }
    if (action->GetFadeOut() > 0) {
        float frame = sequence->GetFrame();
        float rest = action->GetEndFrame() - frame;
        if (rest < action->GetFadeOut()) {
            return 0;
        }
    }
    atn::Vector3 position = actor->GetPosition();
    if (actor->GetModel() != 0) {
        unsigned int neckId = atn::crc32("neck");
        const atn::Matrix3x4* matrix = actor->GetModel()->GetNodeMatrixByCrc(neckId);
        if (matrix != 0) {
            position = matrix->GetTranslation();
        }
    }
    if (0.0f != angle.GetSquareLength()) {
        if (1.0f == rate) {
            atn::Vector3 direction = actor->GetDirection();
            direction.Transform(atn::EulerMatrix(angle));
            position += direction * 10.0f;
            actor->mHeadingPosition = position;
            actor->mHeadingRotation = angle;
        } else {
            atn::Vector3 from = actor->mHeadingRotation;
            atn::Vector3 turn = angle - from;
            turn *= rate;
            angle = from + turn;
        }
        actor->SetHeadingRotation(angle, 1.0f);
    } else {
        atn::Vector3 goal = target->GetPosition();
        if (target->GetModel() != 0) {
            const atn::Matrix3x4* matrix = target->GetModel()->GetNodeMatrixByCrc(nodeId);
            if (matrix != 0) {
                goal = matrix->GetTranslation();
            }
        }
        goal += offset;
        if (1.0f == rate) {
            atn::Vector3 direction = goal - position;
            if (direction.GetLength() > 0.0f) {
                direction.Normalize();
                atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
                atn::Vector3 actorRotation = atn::GetRotationFromDirection(actor->GetDirection());
                rotation -= actorRotation;
                actor->mHeadingRotation = rotation;
            }
            actor->mHeadingPosition = goal;
        } else {
            atn::Vector3 from = actor->mHeadingPosition;
            atn::Vector3 way = goal - from;
            float distance = way.GetLength();
            if (distance > 0.0f) {
                distance *= rate;
                way.Normalize();
            }
            goal = from + distance * way;
        }
        actor->SetHeadingPosition(goal, 1.0f);
    }
    return 0;
}

int ActionActorHeading::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        if (action->GetFadeIn() > 0) {
            actor->mHeadingTransCurve = Manager::s_Instance->AddTransCurve(action->GetParamInt(9));
        }
        if (actor->mResetHeading) {
            atn::Vector3 position = actor->GetPosition();
            if (actor->GetModel() != 0) {
                const atn::Matrix3x4* neck = actor->GetModel()->GetNodeMatrix("neck");
                const atn::Matrix3x4* reference = actor->GetModel()->GetNodeMatrix("reference");
                if (neck != 0 && reference != 0) {
                    float height = neck->GetTranslation().y - reference->GetTranslation().y;
                    atn::Vector3 center = reference->GetTranslation();
                    center.y += height;
                    float distance = (center - position).GetLength();
                    if (distance <= height) {
                        position = center;
                    }
                }
            }
            position += actor->GetDirection() * 10.0f;
            actor->mHeadingPosition = position;
            actor->mResetHeading = 0;
        }
        break;
    }
    case MODE_END:
        if (action->GetFadeIn() > 0) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            int id = section->GetId();
            Actor* actor = sequence->GetActors().Find(id);
            Manager::GetInstance()->RemoveTransCurve(actor->mHeadingTransCurve);
        }
        break;
    case MODE_FADE_OUT:
        if (action->GetParamInt(8) == 0) {
            Section* section = action->GetSection();
            Sequence* sequence = action->GetSequence();
            int id = section->GetId();
            Actor* actor = sequence->GetActors().Find(id);
            int fadeOut = action->GetFadeOut();
            float speed = fadeOut > 0 ? 1.0f / fadeOut : 1.0f;
            actor->EndHeading(speed);
        }
        break;
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        int targetId = action->GetParamInt(0);
        Actor* target = sequence->GetActors().Find(targetId);
        if (target->GetState() == Actor::STATE_WORLD) {
            action->ParamToWorld(2);
        }
        break;
    }
    }
    return 0;
}

int ActionActorNode::Update(Action* action) {
    float frame = action->GetSequence()->GetFrame();
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    int id = section->mId;
    Actor* owner = sequence->GetActors().Find(id);
    Actor* actor = sequence->GetActors().Find(id);
    atn::ModelBase* model = owner->GetModel();
    if (model == 0) {
        return 0;
    }
    atn::ModelChunk* chunk = model->GetChunk();
    if (chunk == 0) {
        return 0;
    }
    unsigned int nodeId = action->GetParam(0)->GetNodeId();
    if (nodeId == 0) {
        return 0;
    }
    atn::Vector3 goalTranslation;
    goalTranslation.x = action->GetParamFloat(1);
    goalTranslation.y = action->GetParamFloat(2);
    goalTranslation.z = action->GetParamFloat(3);
    atn::Vector3 goalRotation = action->GetParamRotation(4);
    atn::DegreeToRadian(goalRotation);
    int nodeNo = model->GetNodeNoByCrc(nodeId, 0);
    const atn::ModelNodeVariation* variation = model->GetNodeVariation(chunk->mNodes[nodeNo]->mName);
    atn::Vector3 translation;
    atn::Vector3 rotation;
    translation = goalTranslation;
    rotation = goalRotation;
    atn::Vector3 scale = variation != 0 ? variation->mScale : atn::Vector3(1.0f, 1.0f, 1.0f);
    unsigned int flags = variation != 0 ? variation->mFlags : 0;
    int fadeIn = action->GetFadeIn();
    int start = action->GetStartFrame();
    int end = action->GetEndFrame();
    int fadeOut = action->mFadeOut;
    int length = action->GetLength();
    float rate = 1.0f;
    if (frame <= start + fadeIn && fadeIn >= 1) {
        float rest = GetFadeInRest(action);
        if (rest > 0.0f) {
            rate -= rest / fadeIn;
        }
        int curve = actor->mNodeTransCurve;
        rate = Manager::GetInstance()->GetTransCurveValue(curve, rate);
        if (1.0f == rate) {
            atn::Vector3 newTranslation = actor->GetNodeTranslation(nodeNo) + goalTranslation;
            atn::Vector3 newRotation = actor->GetNodeRotation(nodeNo) + goalRotation;
            actor->SetNodeTranslation(nodeNo, newTranslation);
            actor->SetNodeRotation(nodeNo, newRotation);
        } else {
            atn::Vector3 oldTranslation = actor->GetNodeTranslation(nodeNo);
            atn::Vector3 oldRotation = actor->GetNodeRotation(nodeNo);
            atn::Vector3 way = translation - oldTranslation;
            atn::Vector3 turn = rotation - oldRotation;
            float distance = way.GetLength();
            if (distance > 0.0f) {
                distance *= rate;
                way.Normalize();
            }
            translation = oldTranslation + distance * way;
            rotation = oldRotation + rate * turn;
        }
    } else if (frame >= length - fadeOut && fadeOut >= 1) {
        // BUG: compares the frame of the sequence with the length instead of the end.
        rate = 1.0f - (frame - (end - fadeOut)) / fadeOut;
        translation *= rate;
        rotation *= rate;
    }
    model->SetNodeVariation(chunk->mNodes[nodeNo]->mName, translation, rotation, scale, flags);
    return 0;
}

int ActionActorNode::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        if (action->GetFadeIn() > 0) {
            actor->mNodeTransCurve = Manager::GetInstance()->AddTransCurve(action->GetParamInt(7));
        }
        if (actor->mResetNodes || action->GetLength() == 0) {
            actor->mNodeTranslations.clear();
            actor->mNodeRotations.clear();
            actor->mResetNodes = 0;
        }
        break;
    }
    case MODE_FADE_OUT: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        if (action->GetFadeOut() >= 1) {
            actor->mResetNodes = 1;
        }
    }
    case MODE_END: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = section->mId;
        Actor* actor = sequence->GetActors().Find(id);
        if (action->GetParamInt(8) == 0) {
            Actor* owner = sequence->GetActors().Find(id);
            actor = sequence->GetActors().Find(id);
            atn::ModelBase* model = owner->GetModel();
            if (model == 0) {
                return 0;
            }
            atn::ModelChunk* chunk = model->GetChunk();
            int nodeNo = model->GetNodeNoByCrc(action->GetParamInt(0), 0);
            model->GetNodeVariation(chunk->mNodes[nodeNo]->mName);
            atn::Vector3 scale(1.0f, 1.0f, 1.0f);
            model->SetNodeVariation(chunk->mNodes[nodeNo]->mName, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                    scale, 0);
            actor->mResetNodes = 1;
        }
        break;
    }
    }
    return 0;
}

// Does this moving part belong to the hair of the player with this number. The name is descriptive.
// The numbers are those of the models pc101 (0) to pc107 (6) and not db::PLAYER_TYPE_.
// BUG: the breaks are missing, so a player also gets the names of the cases below.
int ActionActorSetting::IsHair(int player, const char* name) {
    switch (player) {
    case 0:
    case 2:
    case 3:
        if (strcmp(name, "hair_b") == 0 || strcmp(name, "hair_f") == 0) {
            return 1;
        }
    case 1:
        if (strcmp(name, "hair_b") == 0) {
            return 1;
        }
    case 4:
        if (strcmp(name, "hair_f") == 0 || strcmp(name, "hair_b_long1") == 0) {
            return 1;
        }
    case 5:
        if (strcmp(name, "hair_b1") == 0 || strcmp(name, "hair_l") == 0 || strcmp(name, "hair_r") == 0) {
            return 1;
        }
    case 6:
        if (strcmp(name, "hair_b1") == 0 || strcmp(name, "hair_f") == 0) {
            return 1;
        }
    }
    return 0;
}

// The same for the earrings, the waist cloth and the bust. The names are descriptive.
// BUG: the break is missing, so player 0 also gets the right earring.
int ActionActorSetting::IsEarring(int player, const char* name) {
    switch (player) {
    case 0:
        if (strcmp(name, "earring_L") == 0) {
            return 1;
        }
    case 2:
    case 6:
        if (strcmp(name, "earring_L") == 0 || strcmp(name, "earring_R") == 0) {
            return 1;
        }
    }
    return 0;
}

// BUG: the break is missing, so players 0, 1 and 3 also get the names of player 5.
int ActionActorSetting::IsWaistcloth(int player, const char* name) {
    switch (player) {
    case 0:
    case 1:
    case 3:
        if (strcmp(name, "waistcloth_L2") == 0 || strcmp(name, "waistcloth_R2") == 0) {
            return 1;
        }
    case 5:
        if (strcmp(name, "waistcloth_L1") == 0 || strcmp(name, "waistcloth_R1") == 0) {
            return 1;
        }
    }
    return 0;
}

int ActionActorSetting::IsBust(int player, const char* name) {
    switch (player) {
    case 2:
    case 5:
    case 6:
        if (strcmp(name, "bust_L") == 0 || strcmp(name, "bust_R") == 0) {
            return 1;
        }
    }
    return 0;
}

// "pbone": lets only the selected parts of a player move. The name is descriptive.
void ActionActorSetting::SetPBonesEnabled(Actor* actor, int hair, int earring, int waistcloth, int bust) {
    CharaTask* chara = actor->GetChara();
    if (chara == 0) {
        return;
    }
    std::string name = atn::FileGetLeaf(chara->mModel.GetName());
    name = name.substr(0, 5);
    int player = -1;
    if (name.compare("pc101") == 0) {
        player = 0;
    } else if (name.compare("pc102") == 0) {
        player = 1;
    } else if (name.compare("pc103") == 0) {
        player = 2;
    } else if (name.compare("pc104") == 0) {
        player = 3;
    } else if (name.compare("pc105") == 0) {
        player = 4;
    } else if (name.compare("pc106") == 0) {
        player = 5;
    } else if (name.compare("pc107") == 0) {
        player = 6;
    }
    const atn::static_vector<atn::PBoneInterface*, 8>& bones = chara->mModel.GetPBones();
    int isHair = 0;
    int isEarring = 0;
    int isWaistcloth = 0;
    int isBust = 0;
    for (int i = 0; i < (int)bones.size(); i++) {
        const char* boneName = bones[i]->GetName();
        if (hair) {
            isHair = IsHair(player, boneName);
        }
        if (earring) {
            isEarring = IsEarring(player, boneName);
        }
        if (waistcloth) {
            isWaistcloth = IsWaistcloth(player, boneName);
        }
        if (bust) {
            isBust = IsBust(player, boneName);
        }
        if (isHair || isEarring || isWaistcloth || isBust) {
            bones[i]->SetEnabled(1);
        } else {
            bones[i]->SetEnabled(0);
        }
    }
}

int ActionActorSetting::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        switch (action->GetParamInt(0)) {
        case TYPE_DISPLAY:
            actor->SetVisible(action->GetParamInt(1));
            break;
        case TYPE_COLLISION:
            actor->SetCollision(action->GetParamInt(1));
            break;
        case TYPE_EQUIP: {
            int category = action->GetParam(1)->GetEquipmentCategory();
            actor->Equip(category, action->GetParam(1)->GetEquipmentNo());
            break;
        }
        case TYPE_EYES_BLINK: {
            CharaTask* chara = actor != 0 ? actor->GetChara() : 0;
            if (chara != 0) {
                int length = action->GetLength();
                if (length > 0) {
                    float blendR = action->GetParamFloat(4);
                    float fadeIn = action->GetFadeIn();
                    float fadeOut = action->GetFadeOut();
                    float frames = length;
                    if ((fadeIn >= 1.0f || fadeOut >= 1.0f) && frames >= 1.0f) {
                        chara->GetFaceControl().StartBlink(blendR, 1.0f, frames, fadeIn, fadeOut);
                        chara->GetFaceControl().mHoldBlink = 1;
                    } else if ((atn::Abs(fadeIn) < FLT_EPSILON && atn::Abs(fadeOut) < FLT_EPSILON) ||
                               0.0f == frames) {
                        chara->GetFaceControl().StartBlink(blendR, 1.0f, frames, 3.0f, 4.0f);
                        if (frames >= 1.0f) {
                            chara->GetFaceControl().mHoldBlink = 1;
                        }
                    } else {
                        chara->GetFaceControl().StartBlink(blendR, 1.0f, 0.0f, 0.0f, 0.0f);
                    }
                }
            }
            break;
        }
        case TYPE_TRIGGER: {
            int trigger = action->GetParamInt(1);
            actor->SetGimmickState(trigger, action->GetParamInt(2));
            break;
        }
        case TYPE_MODEL_EFFECT:
            actor->SetModelEffect(action->GetParamInt(1));
            break;
        case TYPE_NODE_VISIBILITY: {
            unsigned int nodeId = action->GetParam(1)->GetNodeId();
            int visible = action->GetParamInt(2);
            atn::ModelBase* model = actor->GetModel();
            if (model != 0) {
                action->mWork.mInt = model->GetNodeVisibleCrc(nodeId);
                model->SetNodeVisibleCrc(nodeId, visible);
            }
            break;
        }
        case TYPE_MOTION_COMMAND:
            actor->SetMotionCommand(action->GetParamInt(1));
            break;
        case TYPE_SHIELD_VISIBILITY: {
            CharaTask* chara = actor->GetChara();
            if (chara != 0) {
                if (action->GetParamInt(1) != 0) {
                    chara->mVisibleParts |= 1 << EquipParam::CATEGORY_SHIELD;
                } else {
                    chara->mVisibleParts &= ~(1 << EquipParam::CATEGORY_SHIELD);
                }
            }
            break;
        }
        case TYPE_STONE_EFFECT: {
            CharaTask* chara = actor->GetChara();
            if (chara != 0) {
                if (action->GetParamInt(1) != 0) {
                    chara->mStoneTime = chara->mStoneTimeMax - 1;
                } else {
                    chara->mStoneTime = 0;
                }
                chara->mEventStone = 1;
            }
            break;
        }
        case TYPE_PBONE: {
            int hair = action->GetParamInt(1);
            int earring = action->GetParamInt(2);
            SetPBonesEnabled(actor, hair, earring, action->GetParamInt(3), 0);
            break;
        }
        }
        break;
    }
    case MODE_SKIP: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = section->GetId();
        Actor* actor = sequence->GetActors().Find(id);
        if (action->GetParamInt(0) == TYPE_TRIGGER) {
            actor->SetGimmickState(action->GetParamInt(1), 1);
        }
        break;
    }
    case MODE_END: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = section->GetId();
        Actor* actor = sequence->GetActors().Find(id);
        int type = action->GetParamInt(0);
        if (type == TYPE_EYES_BLINK) {
            CharaTask* chara = actor != 0 ? actor->GetChara() : 0;
            if (chara != 0 && action->GetLength() > 0) {
                chara->GetFaceControl().mHoldBlink = 0;
            }
        } else if (type == TYPE_NODE_VISIBILITY) {
            unsigned int nodeId = action->GetParam(1)->GetNodeId();
            int visible = action->GetWork();
            atn::ModelBase* model = actor->GetModel();
            if (model != 0) {
                if (visible == -1) {
                    model->ClearNodeVisibleCrc(nodeId);
                } else {
                    model->SetNodeVisibleCrc(nodeId, visible != 0);
                }
            }
        } else if (type == TYPE_STONE_EFFECT) {
            CharaTask* chara = actor->GetChara();
            if (chara != 0) {
                if (action->GetParamInt(1) != 0) {
                    chara->mStoneTime = 0;
                } else {
                    chara->mStoneTime = chara->mStoneTimeMax - 1;
                    chara->mEventStone = 0;
                }
            }
        }
        break;
    }
    }
    return 0;
}

int ActionActorSetting::Update(Action* action) {
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    int id = section->GetId();
    Actor* actor = sequence->GetActors().Find(id);
    switch (action->GetParamInt(0)) {
    case TYPE_EYES_BLINK: {
        CharaTask* chara = actor != 0 ? actor->GetChara() : 0;
        if (chara != 0) {
            int length = action->GetLength();
            if (length == 0) {
                float blendR = action->GetParamFloat(4);
                float fadeIn = action->GetFadeIn();
                float fadeOut = action->GetFadeOut();
                float frames = length;
                if ((fadeIn >= 1.0f || fadeOut >= 1.0f) && frames >= 1.0f) {
                    chara->GetFaceControl().StartBlink(blendR, 1.0f, frames, fadeIn, fadeOut);
                    chara->GetFaceControl().mHoldBlink = 1;
                } else if ((atn::Abs(fadeIn) < FLT_EPSILON && atn::Abs(fadeOut) < FLT_EPSILON) ||
                           0.0f == frames) {
                    chara->GetFaceControl().StartBlink(blendR, frames, 0.0f, 3.0f, 4.0f);
                    if (frames >= 1.0f) {
                        chara->GetFaceControl().mHoldBlink = 1;
                    }
                } else {
                    chara->GetFaceControl().StartBlink(blendR, 1.0f, 0.0f, 0.0f, 0.0f);
                }
            }
        }
        break;
    }
    case TYPE_STONE_EFFECT: {
        int enable = action->GetParamInt(1);
        CharaTask* chara = actor != 0 ? actor->GetChara() : 0;
        if (chara != 0) {
            float max = chara->mStoneTimeMax;
            float value = Clamp<float>(chara->mStoneTime, 0.0f, max);
            float rest = action->GetEndFrame() - sequence->GetFrame();
            if (enable) {
                value = value - value / rest;
            } else {
                value = value + (max - value) / rest;
            }
            chara->mStoneTime = (int)Clamp(value, 0.0f, max - 1.0f);
        }
        break;
    }
    }
    return 0;
}

int ActionActorWind::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = section->mId;
        Actor* actor = sequence->GetActors().Find(id);
        atn::Model* model = actor->GetModel();
        if (model != 0) {
            atn::Vector3 direction;
            direction = action->GetWorldDirection(0);
            float powMin = action->GetParamFloat(3);
            float powMax = action->GetParamFloat(4);
            model->SetPBoneForce(direction, powMax, powMin, action->GetLength());
        }
        break;
    }
    case MODE_IMPORT:
        action->ParamToWorldDirection(0);
        break;
    }
    return 0;
}

int ActionActorMaterial::Update(Action* action) {
    action->GetSequence();
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    Actor* actor = sequence->GetActors().Find(section->GetId());
    int start = action->GetStartFrame();
    int fadeIn = action->GetFadeIn();
    int fadeOut = action->GetFadeOut();
    int length = action->GetLength();
    atn::ModelBase* model = actor->GetModel();
    atn::ModelChunk* chunk = model->GetChunk();
    int materialNo = model->GetMaterialNoByCrc(action->GetParamInt(0));
    if (materialNo >= 0) {
        int visible = action->GetParamInt(1);
        model->SetMaterialVisible(chunk->mMaterialNames[materialNo].name, visible);
        if (visible) {
            atn::Color goal;
            goal.a = action->GetParamFloat(2);
            goal.r = action->GetParamFloat(3);
            goal.g = action->GetParamFloat(4);
            goal.b = action->GetParamFloat(5);
            atn::Color from = actor->GetStartColor(materialNo);
            float frame = action->GetSequence()->GetFrame();
            atn::Color color = atn::Color(
                model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name)->GetMatColor());
            atn::Color ambColor = atn::Color(
                model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name)->GetAmbColor());
            atn::Color specColor = atn::Color(
                model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name)->GetSpecColor());
            float rate = 1.0f;
            if (frame <= start + fadeIn && fadeIn >= 1) {
                // Inferred: the second test of the fade leaves no instruction, only the registers show it. ActionCloudMap::Notify
                // tests its fade twice in the same way (0x8056134C, 0x80561384).
                float rest = fadeIn > 0 ? GetFadeInRest(action) : 0.0f;
                if (rest > 0.0f) {
                    rate -= rest / fadeIn;
                }
                int curve = actor->mMaterialTransCurve;
                rate = Manager::GetInstance()->GetTransCurveValue(curve, rate);
                if (1.0f == rate) {
                    color.a = goal.a;
                    color.r = goal.r;
                    color.g = goal.g;
                    color.b = goal.b;
                } else {
                    color.a = rate * (goal.a - from.a) + from.a;
                    color.r = rate * (goal.r - from.r) + from.r;
                    color.g = rate * (goal.g - from.g) + from.g;
                    color.b = rate * (goal.b - from.b) + from.b;
                }
            }
            if (frame >= length - fadeOut && fadeOut >= 1) {
                atn::Color last;
                if (action->GetParamInt(6) != 0) {
                    last = actor->GetStartColor(materialNo);
                }
                if (action->GetParamInt(7) != 0) {
                    last = actor->GetOriginalColor(materialNo);
                }
                if (frame == length) {
                    color.a = last.a;
                    color.r = last.r;
                    color.g = last.g;
                    color.b = last.b;
                } else {
                    color.a += (last.a - color.a) / fadeOut;
                    color.r += (last.r - color.r) / fadeOut;
                    color.g += (last.g - color.g) / fadeOut;
                    color.b += (last.b - color.b) / fadeOut;
                }
            }
            model->SetMaterialColor(chunk->mMaterialNames[materialNo].name, color, specColor, ambColor);
        }
    }
    return 0;
}

int ActionActorMaterial::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        int fadeIn = action->GetFadeIn();
        int length = action->GetLength();
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        atn::ModelBase* model = actor->GetModel();
        atn::ModelChunk* chunk = model->GetChunk();
        int materialNo = model->GetMaterialNoByCrc(action->GetParamInt(0));
        if (action->GetFadeIn() > 0) {
            actor->mMaterialTransCurve = Manager::GetInstance()->AddTransCurve(action->GetParamInt(8));
        }
        if (actor->mResetMaterials) {
            actor->ResetMaterials();
            actor->mResetMaterials = 0;
        }
        if (materialNo >= 0) {
            atn::Material* material = model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name);
            if (length == 0 || fadeIn == 0) {
                atn::Color color;
                color.a = action->GetParamFloat(2);
                color.r = action->GetParamFloat(3);
                color.g = action->GetParamFloat(4);
                color.b = action->GetParamFloat(5);
                model->SetMaterialColor(chunk->mMaterialNames[materialNo].name, color,
                                        atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));
            }
        }
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        Actor* actor = sequence->GetActors().Find(section->GetId());
        atn::ModelBase* model = actor->GetModel();
        atn::ModelChunk* chunk = model->GetChunk();
        int materialNo = model->GetMaterialNoByCrc(action->GetParamInt(0));
        atn::Material* material = model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name);
        if (materialNo >= 0) {
            int isReset = 0;
            if (action->GetParamInt(6) != 0) {
                atn::Color color = actor->GetStartColor(materialNo);
                model->SetMaterialColor(chunk->mMaterialNames[materialNo].name, color,
                                        atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));
                model->SetMaterialVisible(chunk->mMaterialNames[materialNo].name, actor->mStartVisibles[materialNo]);
                isReset = 1;
            }
            if (action->GetParamInt(7) != 0) {
                atn::Color color = actor->GetOriginalColor(materialNo);
                model->SetMaterialColor(chunk->mMaterialNames[materialNo].name, color,
                                        atn::Color(material->GetSpecColor()),
                            atn::Color(material->GetAmbColor()));
                model->SetMaterialVisible(chunk->mMaterialNames[materialNo].name, actor->mOriginalVisibles[materialNo]);
                actor->mStartColors[materialNo] = atn::Color(color);
                // BUG: stores the color as the visibility.
                actor->mStartVisibles[materialNo] = color.ToArgb();
                isReset = 1;
            }
            if (!isReset) {
                atn::Color color = atn::Color(
                    model->GetMaterialVariation(chunk->mMaterialNames[materialNo].name)->GetMatColor());
                int visible = model->IsMaterialVisible(atn::crc32(chunk->mMaterialNames[materialNo].name));
                actor->mStartColors[materialNo] = atn::Color(color);
                actor->mStartVisibles[materialNo] = visible;
            }
        }
        break;
    }
    }
    return 0;
}

}  // namespace Event
