#include "Event/Action.h"

#include "Event/FullName.h"
#include "Event/Sequence.h"
#include "Event/Actor.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "revolution/MTX.h"
#include "atn/MathConstant.h"

#include <algorithm>

namespace Event {

Action::Action(Channel* channel, int variant)
    : mChannel(channel), mType(0), mStartFrame(0), mEndFrame(0), mFadeIn(0), mFadeOut(0) {
    Init(channel->mType, variant);
}

// Inlined in Event::Action::Init: a function of its own is inferred from the registers of the two
// vectors. Descriptive name.
void Action::Clear() {
    mType = 0;
    mStartFrame = 0;
    mEndFrame = 0;
    mParams.clear();
    mForcePoints.clear();
    mWork.mSound = 0;  // the longest member, so that all of them are 0
}

void Action::Init(int type, int variant) {
    Clear();

    int count;
    const ActionType::Param* params = GetActionTypeParams(type, &count, variant);
    if (params == 0 || count == 0) {
        return;
    }

    mType = type;
    mParams.resize(count);
    for (int i = 0; i < count; i++) {
        mParams[i].mValue.mInt = params[i].mDefault;
        mParams[i].mType = params[i].mType;
    }

    mForcePoints.push_back(ForcePoint(0.0f, 1.0f));
    mForcePoints.push_back(ForcePoint(1.0f, 1.0f));
}

Section* Action::GetSection() {
    return mChannel->mSection;
}

const Section* Action::GetSection() const {
    return mChannel->mSection;
}

Cut* Action::GetCut() {
    return mChannel->mSection->mCut;
}

Sequence* Action::GetSequence() {
    return mChannel->mSection->mCut->mSequence;
}

const Sequence* Action::GetSequence() const {
    return mChannel->mSection->mCut->mSequence;
}

// Three parameters as a vector.
atn::Vector3 Action::GetParamVector(int index) {
    atn::Vector3 result;
    result.x = GetParamFloat(index);
    result.y = GetParamFloat(index + 1);
    result.z = GetParamFloat(index + 2);
    return result;
}

// Position relative to an actor: the actor, then the offset.
atn::Vector3 Action::GetActorPosition(int index) const {
    const Sequence* sequence = GetSequence();
    const Actor* actor = sequence->GetActors().Find(GetParamInt(index));
    atn::Vector3 offset;
    offset.x = GetParamFloat(index + 1);
    offset.y = GetParamFloat(index + 2);
    offset.z = GetParamFloat(index + 3);
    if (actor->GetState() == Event::Actor::STATE_WORLD) {
        return sequence->ToWorldPosition(offset);
    }
    float rotation = actor->GetRotationY();
    atn::Matrix3x4 matrix = atn::RotMatrix('y', rotation);
    offset.Transform(matrix);
    offset += actor->GetPosition();
    return offset;
}

atn::Vector3 Action::GetNodePosition(int index) {
    const Sequence* sequence = GetSequence();
    const Actor* actor = sequence->GetActors().Find(GetParamInt(index));
    atn::Vector3 offset;
    offset.x = GetParamFloat(index + 2);
    offset.y = GetParamFloat(index + 3);
    offset.z = GetParamFloat(index + 4);
    if (actor->GetState() == Event::Actor::STATE_WORLD) {
        return sequence->ToWorldPosition(offset);
    }
    const atn::ModelBase* model = actor->GetModel();
    int nodeId = GetParamInt(index + 1);
    if (model != 0 && nodeId != 0) {
        const atn::Matrix3x4* mtx = model->GetNodeMatrixByCrc(nodeId);
        if (mtx != 0) {
            atn::Vector3 rotation = atn::GetRotationFromDirection(atn::GetRow(*mtx, 2));
            float angle = rotation.y;
            atn::Matrix3x4 matrix = atn::RotMatrix('y', angle);
            offset.Transform(matrix);
            offset += atn::GetTranslation(*mtx);
        }
    } else {
        float rotation = actor->GetRotationY();
        atn::Matrix3x4 matrix = atn::RotMatrix('y', rotation);
        offset.Transform(matrix);
        offset += actor->GetPosition();
    }
    return offset;
}

// Matrix of a node of an actor: the actor, then the node.
const atn::Matrix3x4* Action::GetNodeMatrix(int index) const {
    const Sequence* sequence = GetSequence();
    const Actor* actor = sequence->GetActors().Find(GetParamInt(index));
    const atn::Matrix3x4* result = 0;
    atn::Vector3 position;
    position = atn::constant::VEC3_ZERO;
    const atn::ModelBase* model = actor->GetModel();
    if (model != 0) {
        result = model->GetNodeMatrixByCrc(GetParamInt(index + 1));
    }
    return result;
}

// Three parameters as a direction, turned from the space of the sequence into the world.
atn::Vector3 Action::GetWorldDirection(int index) {
    atn::Vector3 direction;
    direction.x = GetParamFloat(index);
    direction.y = GetParamFloat(index + 1);
    direction.z = GetParamFloat(index + 2);
    return GetSequence()->ToWorldDirection(direction);
}

atn::Vector3 Action::GetParamRotation(int index) {
    atn::Vector3 result;
    result.x = GetParamFloat(index);
    result.y = GetParamFloat(index + 1);
    result.z = GetParamFloat(index + 2);
    return result;
}

void Action::SetParamRotation(int index, const atn::Vector3& value) {
    SetParam(index, Param::TYPE_ANGLE, value.x);
    SetParam(index + 1, Param::TYPE_ANGLE, value.y);
    SetParam(index + 2, Param::TYPE_ANGLE, value.z);
}

// Turns a position given in the space of the sequence into a world position.
void Action::ParamToWorld(int index) {
    atn::Vector3 position;
    position.x = GetParamFloat(index);
    position.y = GetParamFloat(index + 1);
    position.z = GetParamFloat(index + 2);
    position = GetSequence()->ToWorldPosition(position);
    SetParam(index, Param::TYPE_OFFSET_X, position.x);
    SetParam(index + 1, Param::TYPE_OFFSET_Y, position.y);
    SetParam(index + 2, Param::TYPE_OFFSET_Z, position.z);
}

// The same for a direction.
void Action::ParamToWorldDirection(int index) {
    atn::Vector3 direction;
    direction.x = GetParamFloat(index);
    direction.y = GetParamFloat(index + 1);
    direction.z = GetParamFloat(index + 2);
    direction = GetSequence()->ToWorldDirection(direction);
    SetParam(index, Param::TYPE_FLOAT, direction.x);
    SetParam(index + 1, Param::TYPE_FLOAT, direction.y);
    SetParam(index + 2, Param::TYPE_FLOAT, direction.z);
}

// Index of the parameter with this ID in the description of the action, -1 if there is none.
int Action::GetParamIndex(unsigned int id) const {
    const ActionType* type = FindActionType(mType);
    const ActionType::Param* params = type->mParams;
    for (int i = 0; i < type->mParamCount; i++) {
        if (type->mSelector >= 0 && i >= type->mSelector) {
            const Param* selector = GetParam(type->mSelector);
            int variant = selector->mValue.mInt;
            params = type->mVariants[variant];
        }
        const ActionType::Param* param = &params[i];
        unsigned int paramId = param->mId;
        if (id == paramId) {
            return i;
        }
    }
    return -1;
}

const Param* Action::FindParam(unsigned int id) const {
    int index = GetParamIndex(id);
    if (index != -1) {
        return GetParam(index);
    }
    return 0;
}

Param* Action::FindParam(unsigned int id) {
    int index = GetParamIndex(id);
    if (index != -1) {
        return GetParam(index);
    }
    return 0;
}

// Position of a frame in the action, 0 at the start and 1 at the end.
float Action::GetRate(int frame) const {
    int length = mEndFrame - mStartFrame;
    int elapsed = frame - mStartFrame;
    return (float)elapsed / (float)length;
}

// Both are inlined in Event::Action::AddForcePoint, the stack slots show that the search and the sort are
// functions of their own. The names are descriptive.
static inline int FindForcePoint(const std::vector<Action::ForcePoint>& points, float rate) {
    for (int i = 0; i < (int)points.size(); i++) {
        if (rate == points[i].mRate) {
            return i;
        }
    }
    return -1;
}

static inline void SortForcePoints(std::vector<Action::ForcePoint>& points) {
    std::sort(points.begin(), points.end(), Action::CompareForcePoint);
}

// Adds a key to the curve or replaces the one at the same position, returns its index.
int Action::AddForcePoint(const ForcePoint& point) {
    ForcePoint clamped = point;
    clamped.mRate = atn::Max(0.0f, atn::Min(1.0f, clamped.mRate));
    clamped.mForce = atn::Max(0.0f, atn::Min(1.0f, clamped.mForce));

    int index = FindForcePoint(mForcePoints, clamped.mRate);
    if (index == -1) {
        mForcePoints.push_back(clamped);
    } else {
        mForcePoints[index] = clamped;
    }

    SortForcePoints(mForcePoints);

    for (int i = 0; i < (int)mForcePoints.size(); i++) {
        if (clamped.mRate == mForcePoints[i].mRate && clamped.mForce == mForcePoints[i].mForce) {
            return i;
        }
    }
    return -1;
}

// Value of the force curve at a position in the action.
float Action::GetForce(float rate) const {
    int count = mForcePoints.size();
    if (count == 0) {
        return 1.0f;
    }
    if (rate <= mForcePoints[0].mRate) {
        return mForcePoints[0].mForce;
    }
    const ForcePoint& last = mForcePoints[count - 1];
    if (rate >= last.mRate) {
        return last.mForce;
    }
    for (int i = 0; i < count - 1; i++) {
        if (rate <= mForcePoints[i + 1].mRate) {
            if (mForcePoints[i].mRate == mForcePoints[i + 1].mRate) {
                return 0.5f * (mForcePoints[i].mForce + mForcePoints[i + 1].mForce);
            }
            return (rate - mForcePoints[i].mRate) / (mForcePoints[i + 1].mRate - mForcePoints[i].mRate) *
                       (mForcePoints[i + 1].mForce - mForcePoints[i].mForce) +
                   mForcePoints[i].mForce;
        }
    }
    return 1.0f;
}

void Action::SetParamInt(int index, int value) {
    GetParam(index)->mValue.mInt = value;
}

// Removed by the linker. Reconstructed from the "." and the two errors of basic_string at 0x8075D960, the last texts of
// this file; Channel, Section, Label and Cut have the same. The name and body are not proven.
std::string GetFullName(const Action* action) {
    std::string name = GetFullName(action->mChannel);
    name += ".";
    name += action->GetName();
    return name;
}

Action::~Action() {}

}  // namespace Event
