#include "atn/PictureMotion.h"

#include "HomeButtonMenu.h"
#include "atn/DrawHelper.h"
#include "atn/EffSystem.h"
#include "atn/EffectManager.h"
#include "atn/IRenderLayer.h"
#include "atn/MathUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelBase.h"
#include "atn/ModelInstance.h"
#include "atn/RenderManager.h"
#include "atn/Video.h"
#include "tns/frame_rate.hpp"
#include "tns/motion_math.hpp"

// The memory of the host: the heaps of the game have to be as full as they are without the setting.
#include "../tns/sys/host_alloc.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <math.h>
#include <string.h>
#include <unordered_map>
#include <wchar.h>

namespace atn {
namespace {

using tns::HostVector;
using tns::frame_rate::getLastStep;
using tns::frame_rate::isJump;
using tns::motion::lerp;
using tns::motion::lerpAngle;
using tns::motion::lerpColor;
using tns::motion::MatrixPath;

// What may be on its way in one update, beside what it did with the last one. A unit is 10 cm.
const float MAX_CAMERA_STEP = 15.0f;
const float MIN_CAMERA_COS = 0.92f;  // 23 degrees
const float MAX_MODEL_STEP = 10.0f;
const float MAX_PARTICLE_STEP = 15.0f;
const float MAX_SHAPE_STEP_3D = 30.0f;
// In the units of the layouts, 640 x 448. More for a shape that cannot be mixed up with another one.
const float MAX_SHAPE_STEP_2D = 40.0f;
const float MAX_SINGLE_SHAPE_STEP_2D = 160.0f;

Vector3 Mix(const Vector3& a, const Vector3& b, float rate) {
    return Vector3(lerp(a.x, b.x, rate), lerp(a.y, b.y, rate), lerp(a.z, b.z, rate));
}

Vector3 MixAngles(const Vector3& a, const Vector3& b, float rate) {
    return Vector3(lerpAngle(a.x, b.x, rate), lerpAngle(a.y, b.y, rate), lerpAngle(a.z, b.z, rate));
}

Color Mix(const Color& a, const Color& b, float rate) {
    return Color(lerp(a.r, b.r, rate), lerp(a.g, b.g, rate), lerp(a.b, b.b, rate), lerp(a.a, b.a, rate));
}

Matrix3x4 Mix(const Matrix3x4& a, const Matrix3x4& b, float rate) {
    Matrix3x4 result;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            result.m[i][j] = lerp(a.m[i][j], b.m[i][j], rate);
        }
    }
    return result;
}

bool IsEqual(const Matrix3x4& a, const Matrix3x4& b) { return memcmp(&a, &b, sizeof(a)) == 0; }

// Where a model or an instance was with an update.
struct ModelPlace {
    unsigned int mUpdate = 0;
    const void* mChunk = 0;  // another model can get the same address
    int mLodNo = 0;
    float mStep = 0.0f;
    Matrix3x4 mMtx;
    HostVector<Matrix3x4> mNodeMtx;
};

// A set of matrices on their way. Nodes go with their parents, so that a turning arm keeps its length.
struct Moving {
    ModelBase* mModel;        // one of the two
    ModelInstance* mInstance;
    MatrixPath mMtx;
    unsigned int mNodeNum;
    unsigned int mFirstNode;  // in State::mNodes, mCurrent and, for an instance, mMixed
    Matrix3x4 mCurrentMtx;
    const Matrix3x4* mInstanceNodeMtx;
    ModelInstance::Flag mFlag;
};

struct NodePath {
    int mParentNo;  // -1: in the world
    MatrixPath mPath;
};

struct ParticlePlace {
    unsigned int mUpdate = 0;
    const EffectEntry* mEntry = 0;
    unsigned int mEmitterId = 0;
    float mTime = 0.0f;
    float mStep = 0.0f;
    Vector3 mPosition, mRotation, mScale;
    Vector3 mTrailPosition;
    Color mColor;
    Matrix3x4 mMatrix;
};

struct MovingParticle {
    eff::NB_PTCL* mParticle;
    const ParticlePlace* mLast;
    ParticlePlace mCurrent;
    unsigned int mFirstPoint;  // of the trail in State::mTrailPoints
    unsigned int mPointNum;    // 0 if the trail has no new point
};

// One point of a shape of the DrawHelper.
struct ShapePoint {
    Vector3 mPosition;
    unsigned int mColor;
};
struct ShapeTarget {
    float* mX;
    float* mY;
    float* mZ;  // null if there is none
    unsigned int* mColor;
};

// What the DrawHelper draws has no identity. So shapes are told apart by what they look like, and equal ones by their
// order, as long as there are as many of them.
struct Shape {
    unsigned long long mKey;
    const void* mCommand;  // only for the order
    unsigned int mFirst;   // in the points
    unsigned int mCount;
    int mIs2D;
};

struct ShapeList {
    HostVector<Shape> mShapes;
    HostVector<ShapePoint> mPoints;

    void Clear() {
        mShapes.clear();
        mPoints.clear();
    }
};

struct MovingShape {
    unsigned int mLast;     // points of the last update
    unsigned int mCurrent;  // and of this one
    unsigned int mCount;
};

struct SavedLists {
    HostVector<char> mCommands;
    HostVector<char> mShapeCommands;
    RenderCommand* mLists[RenderManager::LAYER_NUM];
    int mListSizes[RenderManager::LAYER_NUM];
    int mReflectionEnabled;
    int mHelperLayer;
    int mEffectDrawGroup;
};

struct State {
    bool mHasLast = false;
    unsigned int mUpdate = 1;
    Camera mLastCamera;
    Camera mLastDrawCamera;
    float mCameraStep = 0.0f;
    std::unordered_map<const void*, ModelPlace, std::hash<const void*>, std::equal_to<const void*>,
                       tns::HostAllocator<std::pair<const void* const, ModelPlace>>>
        mPlaces;
    const eff::NB_PTCL* mParticles = 0;  // the array that mParticlePlaces belongs to
    HostVector<ParticlePlace> mParticlePlaces;
    ShapeList mLastShapes;

    // Of the update that is being drawn
    SavedLists mSaved;
    Camera mCamera;
    Camera mDrawCamera;
    HostVector<Moving> mMoving;
    HostVector<NodePath> mNodes;
    HostVector<Matrix3x4> mCurrent;
    HostVector<Matrix3x4> mMixed;
    HostVector<MovingParticle> mMovingParticles;
    HostVector<eff::EffTraceInfo> mTrailPoints;
    ShapeList mShapes;
    HostVector<ShapeTarget> mTargets;
    HostVector<MovingShape> mMovingShapes;
};

State& GetState() {
    static tns::NeverDestroyed<State> state;
    return state.get();
}

// ---------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------

// Whether the camera is still the same one, and did not just cut to another place.
bool IsSameShot(const Camera& last, const Camera& current, float lastStep) {
    if (last.mType != current.mType || last.mProjection != current.mProjection) {
        return false;
    }
    // The view matrix counts, whatever kind of camera made it
    const Matrix3x4& a = last.GetInverseViewMtx();
    const Matrix3x4& b = current.GetInverseViewMtx();
    if (isJump(a.GetTranslation().GetDistance(b.GetTranslation()), lastStep, MAX_CAMERA_STEP)) {
        return false;
    }
    float direction = 0.0f;
    float up = 0.0f;
    for (int i = 0; i < 3; i++) {
        direction += a.m[i][2] * b.m[i][2];
        up += a.m[i][1] * b.m[i][1];
    }
    return direction > MIN_CAMERA_COS && up > MIN_CAMERA_COS;
}

Camera MixCamera(const Camera& a, const Camera& b, float rate) {
    Camera result(b);
    result.mPosition = Mix(a.mPosition, b.mPosition, rate);
    if (b.mType == Camera::CAM_TYPE_ROTATION) {
        result.mRotation = MixAngles(a.mRotation, b.mRotation, rate);
    } else {
        // Turns around itself instead of moving the target straight, which can be close
        const Vector3 from = a.mTarget - a.mPosition;
        const Vector3 to = b.mTarget - b.mPosition;
        const float fromLength = from.GetLength();
        const float toLength = to.GetLength();
        if (fromLength > 0.001f && toLength > 0.001f) {
            Vector3 direction = Mix(from * (1.0f / fromLength), to * (1.0f / toLength), rate);
            direction.Normalize();
            result.mTarget = result.mPosition + direction * lerp(fromLength, toLength, rate);
        }
        Vector3 up = Mix(a.mUpVector, b.mUpVector, rate);
        if (up.GetSquareLength() > 0.001f) {
            result.mUpVector = up;
        }
        result.mRoll = lerpAngle(a.mRoll, b.mRoll, rate);
    }
    result.mAngleOfView = lerp(a.mAngleOfView, b.mAngleOfView, rate);
    result.mTop = lerp(a.mTop, b.mTop, rate);
    result.mBottom = lerp(a.mBottom, b.mBottom, rate);
    result.mLeft = lerp(a.mLeft, b.mLeft, rate);
    result.mRight = lerp(a.mRight, b.mRight, rate);
    result.CalcMatrix();
    return result;
}

// ---------------------------------------------------------------------------
// Models
// ---------------------------------------------------------------------------

// The models and the instances that are drawn. Each is in the list of LAYER_PRERENDER once.
template <class Function>
void ForEachModel(RenderManager* render, Function function) {
    for (RenderCommand* command = render->mLists[RenderManager::LAYER_PRERENDER]; command != 0;
         command = command->mNext) {
        if (command->mRender == 0) {
            continue;
        }
        // Tasks that draw a model give the type of that model too, so the type is not enough
        switch (command->mRender->GetRenderType()) {
        case 0:
            if (ModelBase* model = dynamic_cast<ModelBase*>(command->mRender)) {
                if (model->mLoadStep == 8 && model->mPose.mNodeMtx.size() != 0) {
                    function(model, static_cast<ModelInstance*>(0));
                }
            }
            break;
        case 1:
            if (ModelInstance* instance = dynamic_cast<ModelInstance*>(command->mRender)) {
                if (instance->mEntry->mModel.mLoadStep == 8) {
                    function(static_cast<ModelBase*>(0), instance);
                }
            }
            break;
        }
    }
}

struct Place {
    const void* mKey;
    const ModelChunk* mChunk;
    int mLodNo;
    const Matrix3x4* mMtx;
    const Matrix3x4* mNodeMtx;
    unsigned int mNodeNum;
};

Place GetPlace(ModelBase* model, ModelInstance* instance) {
    Place place;
    if (model != 0) {
        place.mKey = model;
        place.mChunk = model->mLod[0].mChunk;
        place.mLodNo = model->mPose.mLodNo;
        place.mMtx = &model->mPose.mMtx;
        place.mNodeMtx = model->mPose.mNodeMtx.GetData();
        place.mNodeNum = model->mPose.mNodeMtx.size();
    } else {
        ModelBase& shared = instance->mEntry->mModel;
        place.mKey = instance;
        place.mChunk = shared.mLod[0].mChunk;
        place.mLodNo = 0;  // its nodes are those of the first model at all distances
        place.mMtx = &instance->mMtx;
        place.mNodeMtx = instance->mNodeMtx;
        place.mNodeNum = instance->mNodeMtx != 0 ? shared.mPose.mNodeMtx.size() : 0;
    }
    return place;
}

const Matrix3x4& GetMainMatrix(const Place& place) { return place.mNodeNum != 0 ? place.mNodeMtx[0] : *place.mMtx; }
const Matrix3x4& GetMainMatrix(const ModelPlace& place) {
    return !place.mNodeMtx.empty() ? place.mNodeMtx[0] : place.mMtx;
}

void CollectModel(State& state, ModelBase* model, ModelInstance* instance) {
    const Place place = GetPlace(model, instance);
    const auto found = state.mPlaces.find(place.mKey);
    // An instance that has not moved still needs its flags back
    Moving moving;
    moving.mModel = model;
    moving.mInstance = instance;
    moving.mNodeNum = 0;
    moving.mFirstNode = static_cast<unsigned int>(state.mCurrent.size());
    moving.mCurrentMtx = *place.mMtx;
    moving.mInstanceNodeMtx = place.mNodeMtx;
    if (instance != 0) {
        moving.mFlag = instance->mFlag;
    }
    moving.mMtx.set(place.mMtx->m, place.mMtx->m);

    bool isMoving = false;
    if (found != state.mPlaces.end() && found->second.mUpdate + 1 == state.mUpdate) {
        const ModelPlace& last = found->second;
        if (last.mChunk == place.mChunk && last.mLodNo == place.mLodNo && last.mNodeMtx.size() == place.mNodeNum &&
            !isJump(tns::motion::getDistance(GetMainMatrix(last).m, GetMainMatrix(place).m), last.mStep,
                    MAX_MODEL_STEP)) {
            const bool hasSameNodes =
                place.mNodeNum == 0 ||
                memcmp(last.mNodeMtx.data(), place.mNodeMtx, place.mNodeNum * sizeof(Matrix3x4)) == 0;
            isMoving = !hasSameNodes || !IsEqual(last.mMtx, *place.mMtx);
            if (isMoving) {
                moving.mMtx.set(last.mMtx.m, place.mMtx->m);
            }
            if (!hasSameNodes) {
                moving.mNodeNum = place.mNodeNum;
                const bool hasParents = place.mChunk != 0 && place.mChunk->mNodeCount == (int)place.mNodeNum;
                for (unsigned int i = 0; i < place.mNodeNum; i++) {
                    const Matrix3x4& from = last.mNodeMtx[i];
                    const Matrix3x4& to = place.mNodeMtx[i];
                    state.mCurrent.push_back(to);
                    NodePath path;
                    path.mParentNo = hasParents ? (int)place.mChunk->mNodes[i]->mParentNo : -1;
                    Matrix3x4 fromParent, toParent;
                    if (path.mParentNo >= 0 && path.mParentNo < (int)i &&
                        tns::motion::invert(last.mNodeMtx[path.mParentNo].m, fromParent.m) &&
                        tns::motion::invert(place.mNodeMtx[path.mParentNo].m, toParent.m)) {
                        tns::motion::concat(fromParent.m, from.m, fromParent.m);
                        tns::motion::concat(toParent.m, to.m, toParent.m);
                    } else {
                        path.mParentNo = -1;
                        fromParent = from;
                        toParent = to;
                    }
                    // A node that jumps alone, like a weapon that goes from the back into the hand
                    if (tns::motion::getDistance(fromParent.m, toParent.m) > MAX_MODEL_STEP + 3.0f * last.mStep) {
                        fromParent = toParent;
                    }
                    path.mPath.set(fromParent.m, toParent.m);
                    state.mNodes.push_back(path);
                }
            }
        }
    }
    if (isMoving || instance != 0) {
        state.mMoving.push_back(moving);
    }
}

void ApplyModel(State& state, const Moving& moving, float rate) {
    Matrix3x4* nodeMtx = moving.mModel != 0 ? moving.mModel->mPose.mNodeMtx.GetData()
                                            : state.mMixed.data() + moving.mFirstNode;
    for (unsigned int i = 0; i < moving.mNodeNum; i++) {
        const NodePath& path = state.mNodes[moving.mFirstNode + i];
        Matrix3x4 matrix;
        path.mPath.get(rate, matrix.m);
        if (path.mParentNo >= 0) {
            tns::motion::concat(nodeMtx[path.mParentNo].m, matrix.m, matrix.m);
        }
        nodeMtx[i] = matrix;
    }
    if (moving.mModel != 0) {
        moving.mMtx.get(rate, moving.mModel->mPose.mMtx.m);
    } else {
        moving.mMtx.get(rate, moving.mInstance->mMtx.m);
        if (moving.mNodeNum != 0) {
            moving.mInstance->mNodeMtx = nodeMtx;
        }
    }
}

void RestoreModel(State& state, const Moving& moving) {
    if (moving.mModel != 0) {
        for (unsigned int i = 0; i < moving.mNodeNum; i++) {
            moving.mModel->mPose.mNodeMtx[i] = state.mCurrent[moving.mFirstNode + i];
        }
        moving.mModel->mPose.mMtx = moving.mCurrentMtx;
    } else {
        moving.mInstance->mMtx = moving.mCurrentMtx;
        moving.mInstance->mNodeMtx = moving.mInstanceNodeMtx;
        moving.mInstance->mFlag = moving.mFlag;  // Prerender clears what is hidden
    }
}

void RecordModel(State& state, ModelBase* model, ModelInstance* instance) {
    const Place place = GetPlace(model, instance);
    ModelPlace& last = state.mPlaces[place.mKey];
    if (last.mUpdate == state.mUpdate) {
        return;
    }
    const bool isKnown = last.mUpdate + 1 == state.mUpdate && last.mChunk == place.mChunk &&
                         last.mNodeMtx.size() == place.mNodeNum;
    last.mStep = isKnown ? getLastStep(tns::motion::getDistance(GetMainMatrix(last).m, GetMainMatrix(place).m),
                                       last.mStep, MAX_MODEL_STEP)
                         : 0.0f;
    last.mUpdate = state.mUpdate;
    last.mChunk = place.mChunk;
    last.mLodNo = place.mLodNo;
    last.mMtx = *place.mMtx;
    if (place.mNodeNum != 0) {
        last.mNodeMtx.assign(place.mNodeMtx, place.mNodeMtx + place.mNodeNum);
    } else {
        last.mNodeMtx.clear();
    }
}

// ---------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------

template <class Function>
void ForEachParticle(Function function) {
    EffectManager* effects = EffectManager::instance_;
    if (effects == 0) {
        return;
    }
    const eff::NB_EFF_DIRECTOR& director = effects->mDirector;
    for (eff::NB_EMIT* emitter = director.GetFirstEmitter(); emitter != 0;
         emitter = static_cast<eff::NB_EMIT*>(emitter->mNext)) {
        for (eff::NB_PTCL* particle = static_cast<eff::NB_PTCL*>(emitter->mParticles); particle != 0;
             particle = static_cast<eff::NB_PTCL*>(particle->mNext)) {
            const int index = static_cast<int>(particle - director.mParticles);
            if (index >= 0 && index < director.mParticleNum &&
                (particle->mFlags & eff::NB_PTCL::FLAG_READY) == eff::NB_PTCL::FLAG_READY) {
                function(index, *emitter, *particle);
            }
        }
    }
}

Vector3 GetTrailPosition(const eff::NB_PTCL& particle) {
    const eff::Trail& trail = particle.mTrail;
    return trail.mPoints != 0 && trail.mCount != 0 ? trail[trail.mCount - 1].mPosition : Vector3(0.0f, 0.0f, 0.0f);
}

ParticlePlace GetPlace(const State& state, const eff::NB_EMIT& emitter, const eff::NB_PTCL& particle) {
    ParticlePlace place;
    place.mUpdate = state.mUpdate;
    place.mEntry = particle.mEntry;
    place.mEmitterId = emitter.mId;
    place.mTime = particle.mTime;
    place.mPosition = particle.mPosition;
    place.mRotation = particle.mRotation;
    place.mScale = particle.mScale;
    place.mColor = particle.mColor;
    place.mMatrix = particle.mMatrix;
    place.mTrailPosition = GetTrailPosition(particle);
    return place;
}

// The memory of a particle is used again for the next one.
bool IsSameParticle(const State& state, const ParticlePlace& last, const ParticlePlace& current) {
    return last.mUpdate + 1 == state.mUpdate && last.mEntry == current.mEntry &&
           last.mEmitterId == current.mEmitterId && current.mTime >= last.mTime;
}

void CollectParticles(State& state) {
    if (EffectManager::instance_ == 0 || state.mParticles != EffectManager::instance_->mDirector.mParticles ||
        (int)state.mParticlePlaces.size() != EffectManager::instance_->mDirector.mParticleNum) {
        return;
    }
    ForEachParticle([&](int index, const eff::NB_EMIT& emitter, eff::NB_PTCL& particle) {
        const ParticlePlace& last = state.mParticlePlaces[index];
        MovingParticle moving;
        moving.mParticle = &particle;
        moving.mLast = &last;
        moving.mCurrent = GetPlace(state, emitter, particle);
        if (!IsSameParticle(state, last, moving.mCurrent) ||
            isJump(last.mPosition.GetDistance(particle.mPosition), last.mStep, MAX_PARTICLE_STEP)) {
            return;
        }
        moving.mFirstPoint = static_cast<unsigned int>(state.mTrailPoints.size());
        moving.mPointNum = 0;
        const eff::Trail& trail = particle.mTrail;
        if (trail.mPoints != 0 && trail.mCount > 1 &&
            last.mTrailPosition.GetDistance(moving.mCurrent.mTrailPosition) > 0.0f) {
            moving.mPointNum = trail.mCount;
            for (unsigned int i = 0; i < trail.mCount; i++) {
                state.mTrailPoints.push_back(trail[i]);
            }
        }
        state.mMovingParticles.push_back(moving);
    });
}

eff::EffTraceInfo& GetTrailPoint(eff::Trail& trail, unsigned int index) {
    return trail.mPoints[(index + trail.mStart) % trail.mCapacity];
}

void ApplyParticle(State& state, const MovingParticle& moving, float rate) {
    eff::NB_PTCL& particle = *moving.mParticle;
    const ParticlePlace& a = *moving.mLast;
    const ParticlePlace& b = moving.mCurrent;
    particle.mPosition = Mix(a.mPosition, b.mPosition, rate);
    particle.mRotation = MixAngles(a.mRotation, b.mRotation, rate);
    particle.mScale = Mix(a.mScale, b.mScale, rate);
    particle.mColor = Mix(a.mColor, b.mColor, rate);
    particle.mMatrix = Mix(a.mMatrix, b.mMatrix, rate);
    // Each point is on its way from the one before it, so that the trail ends at the particle
    const eff::EffTraceInfo* points = state.mTrailPoints.data() + moving.mFirstPoint;
    for (unsigned int i = 1; i < moving.mPointNum; i++) {
        eff::EffTraceInfo& point = GetTrailPoint(particle.mTrail, i);
        point.mPosition = Mix(points[i - 1].mPosition, points[i].mPosition, rate);
        point.mAngle = lerpAngle(points[i - 1].mAngle, points[i].mAngle, rate);
        point.mSize = lerp(points[i - 1].mSize, points[i].mSize, rate);
    }
}

void RestoreParticle(State& state, const MovingParticle& moving) {
    eff::NB_PTCL& particle = *moving.mParticle;
    const ParticlePlace& place = moving.mCurrent;
    particle.mPosition = place.mPosition;
    particle.mRotation = place.mRotation;
    particle.mScale = place.mScale;
    particle.mColor = place.mColor;
    particle.mMatrix = place.mMatrix;
    for (unsigned int i = 0; i < moving.mPointNum; i++) {
        GetTrailPoint(particle.mTrail, i) = state.mTrailPoints[moving.mFirstPoint + i];
    }
}

void RecordParticles(State& state) {
    if (EffectManager::instance_ == 0) {
        state.mParticles = 0;
        state.mParticlePlaces.clear();
        return;
    }
    const eff::NB_EFF_DIRECTOR& director = EffectManager::instance_->mDirector;
    if (state.mParticles != director.mParticles || (int)state.mParticlePlaces.size() != director.mParticleNum) {
        state.mParticles = director.mParticles;
        state.mParticlePlaces.assign(director.mParticleNum, ParticlePlace());
    }
    ForEachParticle([&](int index, const eff::NB_EMIT& emitter, const eff::NB_PTCL& particle) {
        ParticlePlace& last = state.mParticlePlaces[index];
        ParticlePlace place = GetPlace(state, emitter, particle);
        place.mStep =
            IsSameParticle(state, last, place)
                ? getLastStep(last.mPosition.GetDistance(place.mPosition), last.mStep, MAX_PARTICLE_STEP)
                : 0.0f;
        last = place;
    });
}

// ---------------------------------------------------------------------------
// Shapes and texts of the DrawHelper
// ---------------------------------------------------------------------------

class KeyMaker {
public:
    void Add(const void* data, size_t size) {
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        for (size_t i = 0; i < size; i++) {
            mKey = (mKey ^ bytes[i]) * 0x100000001B3ull;
        }
    }
    template <class T>
    void AddValue(const T& value) {
        Add(&value, sizeof(value));
    }
    unsigned long long Get() const { return mKey; }

private:
    unsigned long long mKey = 0xCBF29CE484222325ull;
};

class ShapeCollector {
public:
    // The targets can be null.
    ShapeCollector(ShapeList& list, HostVector<ShapeTarget>* targets) : mList(list), mTargets(targets) {}

    void Collect(RenderManager* render) {
        const char* begin = DrawHelper::instance_->mCommands.GetData();
        const char* end = begin + DrawHelper::instance_->mCommands.GetUsed();
        for (int layer = 0; layer < RenderManager::LAYER_NUM; layer++) {
            for (RenderCommand* command = render->mLists[layer]; command != 0; command = command->mNext) {
                const char* address = reinterpret_cast<const char*>(command->mRender);
                if (std::less<const char*>()(address, begin) || !std::less<const char*>()(address, end)) {
                    continue;
                }
                // Everything in this memory is a command
                AddCommand(layer, static_cast<DrawHelper::DrawCommand*>(command->mRender));
            }
        }
        std::sort(mList.mShapes.begin(), mList.mShapes.end(), [](const Shape& a, const Shape& b) {
            return a.mKey != b.mKey ? a.mKey < b.mKey : std::less<const void*>()(a.mCommand, b.mCommand);
        });
    }

private:
    void AddPoint(float* x, float* y, float* z, unsigned int* color) {
        ShapePoint point;
        point.mPosition = Vector3(*x, *y, z != 0 ? *z : 0.0f);
        point.mColor = color != 0 ? *color : 0;
        mList.mPoints.push_back(point);
        if (mTargets != 0) {
            ShapeTarget target = {x, y, z, color};
            mTargets->push_back(target);
        }
    }

    void AddVertices(KeyMaker&, DrawHelper::LineVertex* vertices, int num) {
        for (int i = 0; i < num; i++) {
            Vector3& position = vertices[i].mPosition;
            AddPoint(&position.x, &position.y, &position.z, &vertices[i].mColor);
        }
    }
    void AddVertices(KeyMaker& key, DrawHelper::Vertex* vertices, int num) {
        for (int i = 0; i < num; i++) {
            Vector3& position = vertices[i].mPosition;
            AddPoint(&position.x, &position.y, &position.z, &vertices[i].mColor);
            key.AddValue(vertices[i].mUV.x);
            key.AddValue(vertices[i].mUV.y);
        }
    }
    void AddVertices(KeyMaker& key, Font::VertexPosColorUV2* vertices, int num) {
        for (int i = 0; i < num; i++) {
            Vector3& position = vertices[i].mPosition;
            AddPoint(&position.x, &position.y, &position.z, &vertices[i].mColor);
            key.AddValue(vertices[i].mUv.x);
            key.AddValue(vertices[i].mUv.y);
            key.AddValue(vertices[i].mUv.z);
            key.AddValue(vertices[i].mUv.w);
        }
    }

    void AddCommand(int layer, DrawHelper::DrawCommand* command) {
        KeyMaker key;
        key.AddValue(layer);
        const unsigned int first = static_cast<unsigned int>(mList.mPoints.size());
        if (DrawHelper::ComDrawTexture* texture = dynamic_cast<DrawHelper::ComDrawTexture*>(command)) {
            key.AddValue(1);
            key.AddValue(texture->mTexture);
            AddVertices(key, texture->mVertices, 4);
        } else if (DrawHelper::ComDrawTextureAdd* add = dynamic_cast<DrawHelper::ComDrawTextureAdd*>(command)) {
            key.AddValue(2);
            key.AddValue(add->mTexture);
            key.AddValue(add->mBlendMode);
            AddVertices(key, add->mVertices, 4);
        } else if (DrawHelper::ComDrawTextureMask* mask = dynamic_cast<DrawHelper::ComDrawTextureMask*>(command)) {
            key.AddValue(3);
            key.AddValue(mask->mTexture);
            key.AddValue(mask->mMask);
            AddVertices(key, mask->mVertices, 4);
        } else if (DrawHelper::ComDrawFont* font = dynamic_cast<DrawHelper::ComDrawFont*>(command)) {
            key.AddValue(4);
            key.AddValue(font->mFlags);
            key.Add(font->mText, wcslen(font->mText) * sizeof(wchar_t));
            AddPoint(&font->mX, &font->mY, 0, &font->mColor);
            AddPoint(&font->mWidth, &font->mHeight, 0, &font->mShadowColor);
            AddPoint(&font->mMatrix.m[0][3], &font->mMatrix.m[1][3], &font->mMatrix.m[2][3], 0);
            if (DrawHelper::ComDrawFontSideFade* fade = dynamic_cast<DrawHelper::ComDrawFontSideFade*>(command)) {
                AddPoint(&fade->mLeft, &fade->mAreaWidth, 0, 0);
            }
        } else if (DrawHelper::ComDrawWindow* window = dynamic_cast<DrawHelper::ComDrawWindow*>(command)) {
            key.AddValue(5);
            key.AddValue(window->mCornerTexture);
            key.AddValue(window->mSideTexture);
            for (int i = 0; i < 8; i++) {
                AddVertices(key, window->mVertices[i], 4);
            }
        } else if (DrawHelper::ComDrawLine* line = dynamic_cast<DrawHelper::ComDrawLine*>(command)) {
            key.AddValue(6);
            key.AddValue(line->mPrimitive);
            key.AddValue(line->mNumVertices);
            AddVertices(key, line->mVertices, line->mNumVertices);
        } else if (DrawHelper::ComDrawD3TextureMask* d3 = dynamic_cast<DrawHelper::ComDrawD3TextureMask*>(command)) {
            key.AddValue(7);
            key.AddValue(d3->mPrimitive);
            key.AddValue(d3->mNumVertices);
            key.AddValue(d3->mTexture);
            key.AddValue(d3->mMask);
            AddVertices(key, d3->mVertices, d3->mNumVertices);
        } else {
            return;
        }
        Shape shape;
        shape.mKey = key.Get();
        shape.mCommand = command;
        shape.mFirst = first;
        shape.mCount = static_cast<unsigned int>(mList.mPoints.size()) - first;
        shape.mIs2D = command->mIs2D;
        mList.mShapes.push_back(shape);
    }

    ShapeList& mList;
    HostVector<ShapeTarget>* mTargets;
};

// How many shapes from `index` on look the same.
size_t CountEqual(const HostVector<Shape>& shapes, size_t index) {
    size_t end = index + 1;
    while (end < shapes.size() && shapes[end].mKey == shapes[index].mKey) {
        end++;
    }
    return end - index;
}

void MatchShape(State& state, const Shape& last, const Shape& current, bool isSingle) {
    if (last.mCount != current.mCount || last.mIs2D != current.mIs2D) {
        return;
    }
    const float allowed = current.mIs2D == 0 ? MAX_SHAPE_STEP_3D
                          : isSingle         ? MAX_SINGLE_SHAPE_STEP_2D
                                             : MAX_SHAPE_STEP_2D;
    bool isMoving = false;
    for (unsigned int i = 0; i < current.mCount; i++) {
        const ShapePoint& a = state.mLastShapes.mPoints[last.mFirst + i];
        const ShapePoint& b = state.mShapes.mPoints[current.mFirst + i];
        const float distance = a.mPosition.GetDistance(b.mPosition);
        if (!(distance <= allowed)) {
            return;
        }
        isMoving = isMoving || distance > 0.0f || a.mColor != b.mColor;
    }
    if (isMoving) {
        MovingShape moving = {last.mFirst, current.mFirst, current.mCount};
        state.mMovingShapes.push_back(moving);
    }
}

void CollectShapes(State& state, RenderManager* render) {
    ShapeCollector(state.mShapes, &state.mTargets).Collect(render);
    const HostVector<Shape>& last = state.mLastShapes.mShapes;
    const HostVector<Shape>& current = state.mShapes.mShapes;
    for (size_t i = 0, j = 0; i < last.size() && j < current.size();) {
        if (last[i].mKey != current[j].mKey) {
            if (last[i].mKey < current[j].mKey) {
                i++;
            } else {
                j++;
            }
            continue;
        }
        const size_t lastNum = CountEqual(last, i);
        const size_t currentNum = CountEqual(current, j);
        for (size_t k = 0; lastNum == currentNum && k < currentNum; k++) {
            MatchShape(state, last[i + k], current[j + k], currentNum == 1);
        }
        i += lastNum;
        j += currentNum;
    }
}

void ApplyShape(State& state, const MovingShape& moving, float rate) {
    for (unsigned int i = 0; i < moving.mCount; i++) {
        const ShapePoint& a = state.mLastShapes.mPoints[moving.mLast + i];
        const ShapePoint& b = state.mShapes.mPoints[moving.mCurrent + i];
        const ShapeTarget& target = state.mTargets[moving.mCurrent + i];
        *target.mX = lerp(a.mPosition.x, b.mPosition.x, rate);
        *target.mY = lerp(a.mPosition.y, b.mPosition.y, rate);
        if (target.mZ != 0) {
            *target.mZ = lerp(a.mPosition.z, b.mPosition.z, rate);
        }
        if (target.mColor != 0) {
            *target.mColor = lerpColor(a.mColor, b.mColor, rate);
        }
    }
}

// ---------------------------------------------------------------------------
// The lists
// ---------------------------------------------------------------------------

// Movies and the home button menu go on while they are drawn, so they are drawn once. A movie has 30 pictures a second
// anyway.
bool HasMovie(const RenderManager* render) {
    for (int i = 0; i < RenderManager::LAYER_NUM; i++) {
        for (const RenderCommand* command = render->mLists[i]; command != 0; command = command->mNext) {
            const char* address = reinterpret_cast<const char*>(command->mRender);
            const CommandBuffer& shapes = DrawHelper::instance_->mCommands;
            const bool isShape = !std::less<const char*>()(address, shapes.GetData()) &&
                                 std::less<const char*>()(address, shapes.GetData() + shapes.GetUsed());
            if (command->mRender != 0 && !isShape && command->mRender->GetRenderType() == 2 &&
                dynamic_cast<const Video*>(command->mRender) != 0) {
                return true;
            }
        }
    }
    return false;
}

// The buffer has no memory before its first use.
void SaveBuffer(HostVector<char>& saved, const CommandBuffer& buffer) {
    if (buffer.GetUsed() != 0) {
        saved.assign(buffer.GetData(), buffer.GetData() + buffer.GetUsed());
    } else {
        saved.clear();
    }
}

void SaveLists(State& state, const RenderManager* render) {
    SavedLists& saved = state.mSaved;
    SaveBuffer(saved.mCommands, render->mCommands);
    SaveBuffer(saved.mShapeCommands, DrawHelper::instance_->mCommands);
    memcpy(saved.mLists, render->mLists, sizeof(saved.mLists));
    memcpy(saved.mListSizes, render->mListSizes, sizeof(saved.mListSizes));
    saved.mReflectionEnabled = render->mReflectionEnabled;
    saved.mHelperLayer = DrawHelper::instance_->mLayer;
    saved.mEffectDrawGroup = EffectManager::instance_ != 0 ? EffectManager::instance_->mDrawGroup : 0;
}

void RestoreLists(State& state, RenderManager* render) {
    SavedLists& saved = state.mSaved;
    // The textures that are put together for the update are ready now
    saved.mLists[RenderManager::LAYER_COMPOSITE] = 0;
    saved.mListSizes[RenderManager::LAYER_COMPOSITE] = 0;
    render->mCommands.Restore(saved.mCommands.data(), static_cast<int>(saved.mCommands.size()));
    DrawHelper::instance_->mCommands.Restore(saved.mShapeCommands.data(),
                                             static_cast<int>(saved.mShapeCommands.size()));
    memcpy(render->mLists, saved.mLists, sizeof(saved.mLists));
    memcpy(render->mListSizes, saved.mListSizes, sizeof(saved.mListSizes));
    render->mReflectionEnabled = saved.mReflectionEnabled;
    DrawHelper::instance_->mLayer = saved.mHelperLayer;
    if (EffectManager::instance_ != 0) {
        EffectManager::instance_->mDrawGroup = saved.mEffectDrawGroup;
    }
}

}  // namespace

bool PictureMotion::Begin(RenderManager* render) {
    State& state = GetState();
    state.mMoving.clear();
    state.mNodes.clear();
    state.mCurrent.clear();
    state.mMovingParticles.clear();
    state.mTrailPoints.clear();
    state.mShapes.Clear();
    state.mTargets.clear();
    state.mMovingShapes.clear();
    // A copy of the picture that the game asks for is one of the update itself
    if (!state.mHasLast || !render->mResolveCommands.empty() ||
        (HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->IsOpen()) ||
        !IsSameShot(state.mLastCamera, render->mCamera, state.mCameraStep) || HasMovie(render)) {
        return false;
    }
    state.mCamera = render->mCamera;
    state.mDrawCamera = render->mDrawCamera;
    SaveLists(state, render);
    ForEachModel(render, [&](ModelBase* model, ModelInstance* instance) { CollectModel(state, model, instance); });
    state.mMixed.resize(state.mCurrent.size());
    CollectParticles(state);
    CollectShapes(state, render);
    return true;
}

void PictureMotion::Apply(RenderManager* render, float rate) {
    State& state = GetState();
    render->SetCamera(MixCamera(state.mLastCamera, state.mCamera, rate));
    for (const Moving& moving : state.mMoving) {
        ApplyModel(state, moving, rate);
    }
    for (const MovingParticle& moving : state.mMovingParticles) {
        ApplyParticle(state, moving, rate);
    }
    for (const MovingShape& moving : state.mMovingShapes) {
        ApplyShape(state, moving, rate);
    }
}

void PictureMotion::Restore(RenderManager* render) {
    State& state = GetState();
    render->mCamera = state.mCamera;
    render->mDrawCamera = state.mDrawCamera;
    for (const Moving& moving : state.mMoving) {
        RestoreModel(state, moving);
    }
    for (const MovingParticle& moving : state.mMovingParticles) {
        RestoreParticle(state, moving);
    }
    RestoreLists(state, render);  // with the shapes
}

void PictureMotion::Record(RenderManager* render) {
    State& state = GetState();
    ForEachModel(render, [&](ModelBase* model, ModelInstance* instance) { RecordModel(state, model, instance); });
    // What is not drawn anymore may not exist anymore either
    if (state.mUpdate % 64 == 0) {
        for (auto it = state.mPlaces.begin(); it != state.mPlaces.end();) {
            it = it->second.mUpdate != state.mUpdate ? state.mPlaces.erase(it) : std::next(it);
        }
    }
    RecordParticles(state);
    state.mLastShapes.Clear();
    ShapeCollector(state.mLastShapes, 0).Collect(render);
    state.mCameraStep =
        state.mHasLast ? getLastStep(state.mLastCamera.GetInverseViewMtx().GetTranslation().GetDistance(
                                         render->mCamera.GetInverseViewMtx().GetTranslation()),
                                     state.mCameraStep, MAX_CAMERA_STEP)
                       : 0.0f;
    state.mLastCamera = render->mCamera;
    state.mLastDrawCamera = render->mDrawCamera;
    state.mHasLast = true;
    state.mUpdate++;
}

void PictureMotion::Clear() {
    State& state = GetState();
    if (state.mHasLast) {
        state.~State();
        ::new (static_cast<void*>(&state)) State();
    }
}

bool PictureMotion::WasInView(const Sphere& sphere) {
    const State& state = GetState();
    return state.mHasLast && state.mLastDrawCamera.GetFrustum().IsInside(sphere);
}

bool PictureMotion::WasInView(const AABB& box) {
    const State& state = GetState();
    return state.mHasLast && state.mLastDrawCamera.GetFrustum().IsVisible(box);
}

}  // namespace atn
