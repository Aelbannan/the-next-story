#include "atn/EffSystem.h"

#include "Random.h"
#include "atn/EffDraw.h"
#include "atn/EffectManager.h"
#include "atn/Frustum.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelInstance.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/Sphere.h"

#include <macros.h>
#include <math.h>
#include <stdlib.h>

// Largest absolute value of the three parts. A macro: ExtendRadius reads the parts again for every use.
#define EFF_MAX_ABS(v) MAX(fabsf((v).x), MAX(fabsf((v).y), fabsf((v).z)))

namespace atn {
namespace eff {

// Values for the effects that are started next.
static const EffFile* sFile;      // 0x8087F360
static const void* sKey;          // 0x8087F364
static int sSkipSteps;            // 0x8087F368, steps that a new emitter does at once
static int sSkipStepsBase;        // 0x8087F36C
static unsigned int sCurrentInfoId;       // 0x8087F370, name descriptive, for NB_EMIT::mInfoId

static float sStep = 1.0f;        // 0x8087DBE0, frames of the current step
static int sFullStep = 1;         // 0x8087DBE4, 0 while the step does not complete a frame
static int sGroup = -1;           // 0x8087DBE8
static unsigned int sLastId = 1;  // 0x8087DBEC, number of the last effect

static Matrix3x4 sMatrix;                                         // 0x807C8290
static Locator sLocator(Locator::TYPE_MATRIX, &sMatrix, 0, 0);  // 0x807C82C0

enum CurveKind {
    CURVE_SIZE = 0,
    CURVE_COLOR = 3,
    CURVE_ALPHA = 6,
    CURVE_VELOCITY = 7,
    CURVE_TEXTURE_TRANS = 10,
    CURVE_POSITION = 12,
    CURVE_ROTATION = 15,
    CURVE_ORBIT_RADIUS = 18,
    CURVE_ORBIT_ROTATION = 19
};

// Random value with the given largest absolute value.
inline float Random(const float& range) {
    if (0.0f != range) {
        return GetRandom(-range, range);
    }
    return 0.0f;
}

inline void SetMatrix(Matrix3x4& matrix, const Vector3& position, const Vector3& rotation) {
    matrix = EulerMatrixYXZ(rotation).GetPreMultiplied(TransMatrix(position));
}

// Limits all parts of a color to 0 to 1.
inline void ClampColor(Color& color) {
    if (color.r < 0.0f) {
        color.r = 0.0f;
    } else if (color.r > 1.0f) {
        color.r = 1.0f;
    }
    if (color.g < 0.0f) {
        color.g = 0.0f;
    } else if (color.g > 1.0f) {
        color.g = 1.0f;
    }
    if (color.b < 0.0f) {
        color.b = 0.0f;
    } else if (color.b > 1.0f) {
        color.b = 1.0f;
    }
    if (color.a < 0.0f) {
        color.a = 0.0f;
    } else if (color.a > 1.0f) {
        color.a = 1.0f;
    }
}

inline int GetIndex(const NB_EFF* sub, const EffectParam* param) {
    return param - sub->mParams;
}

inline bool HasCurve(const NB_EFF* sub, int index, unsigned int flag) {
    return (sub->mCurveFlags[index] & flag) == flag;
}
// Which parts of the color have curves: 0 none, 1 one half, 2 the color and the alpha.
inline int GetColorCurves(const NB_EFF* sub, int index) {
    bool hasColor = HasCurve(sub, index, 0x10);
    bool hasAlpha = HasCurve(sub, index, 0x20);
    return hasColor + hasAlpha;
}

inline bool IsGroup(const EffLightData* light, const void* key, int group) {
    return light->mKey == key && (light->mGroup == group || group == GROUP_ANY);
}

int IsDrawn(const NB_EMIT* emitter, int drawGroup);  // 0x8022D328, name descriptive
// 0x8022D790, name descriptive
int CalcTextureAnimation(Vector4* rect, const EffectEntry* entry, int time, int life, int* randomFrame, int frame);
void DrawParticle(NB_EMIT* emitter, NB_PTCL* particle, const Matrix3x4* view, const Matrix3x4* inverseView,
                  Scene* scene, const Matrix3x4* move);  // 0x8022DD1C, name descriptive
// 0x80230780, name descriptive
int InitParticle(const NB_EFF* sub, NB_EMIT* emitter, const EffectParam* param, NB_PTCL* particle, float share);
void ExtendRadius(NB_EMIT* emitter, const NB_PTCL* particle);  // 0x80230F3C, name descriptive
void ApplyOrbit(NB_PTCL* particle);  // 0x80231508, name descriptive
void UpdateParticles(NB_EMIT* emitter, NB_PTCL* particle, const Matrix3x4* matrix);  // 0x80231754, name descriptive
int UpdateParticle(const NB_EMIT* emitter, const EffectParam* param, NB_PTCL* particle, const Vector3* oldPosition,
                   const Matrix3x4* matrix, int isNew);  // 0x8023193C, name descriptive
// 0x8023329C, name descriptive
float CalcCurve(int kind, int index, const NB_EFF* sub, float time, float value, int multiply);
// 0x80233348, name descriptive
void CalcStartPosition(Vector3* position, NB_PTCL* particle, int index, const NB_EMIT* emitter);
// 0x802334E0, name descriptive
void CalcStartRotation(Vector3* rotation, NB_PTCL* particle, int index, const NB_EMIT* emitter);
// 0x80233678, name descriptive
void CalcStartSize(Vector3* size, NB_PTCL* particle, int index, const NB_EMIT* emitter);
// 0x80233810, name descriptive
void CalcStartOrbitRotation(Vector3* value, NB_PTCL* particle, int index, const NB_EMIT* emitter);
// 0x802339A8, name descriptive
void CalcStartVelocity(Vector3* velocity, NB_PTCL* particle, int index, const NB_EMIT* emitter);
// 0x80233B40, name descriptive
void CalcStartColor(Color* color, NB_PTCL* particle, int index, const NB_EMIT* emitter);
void InitRandom(NB_PTCL* particle, const EffectParam* param);  // 0x80233D74, name descriptive

// Inlined in eff::NB_EFF_DIRECTOR::Create; the name is descriptive.
inline void NB_EFF_DIRECTOR::InitParticles() {
    for (int i = 0; i < mParticleNum; i++) {
        FreeTrail(&mParticles[i]);
        mParticles[i].mTexture = 0;
    }
    InitLists(&mUsedParticles, &mFreeParticles, mParticles, sizeof(NB_PTCL), mParticleNum);
}

// 0x8022B850
void NB_EFF_DIRECTOR::Create(int emitterNum, int particleNum, int lightNum) {
    mEmitterNum = emitterNum;
    mEmitters = new (MEMORY_TAG_7, "", "", 0) NB_EMIT[emitterNum];
    mParticleNum = particleNum;
    mParticles = new (MEMORY_TAG_7, "", "", 0) NB_PTCL[particleNum];
    mLightNum = lightNum;
    mLights = new (MEMORY_TAG_7, "", "", 0) EffLightData[lightNum];
    CreateTrails(288);
    InitLists(&mUsedEmitters, &mFreeEmitters, mEmitters, sizeof(NB_EMIT), mEmitterNum);
    InitParticles();
}

// 0x8022BEAC
void NB_EFF_DIRECTOR::CreateTrails(unsigned int num) {
    mTrails.Create(64, num);
}

// 0x8022C2A0
void NB_EFF_DIRECTOR::Destroy() {
    if (mEmitters != 0) {
        delete[] mEmitters;
        mEmitters = 0;
        mEmitterNum = 0;
    }
    mFreeEmitters = 0;
    mUsedEmitters = 0;
    if (mParticles != 0) {
        for (int i = 0; i < mParticleNum; i++) {
            FreeTrail(&mParticles[i]);
            mParticles[i].mTexture = 0;
        }
        delete[] mParticles;
        mParticles = 0;
        mParticleNum = 0;
    }
    mFreeParticles = 0;
    mUsedParticles = 0;
    if (mLights != 0) {
        delete[] mLights;
        mLights = 0;
        mLightNum = 0;
    }
}

// 0x8022C3F0: removes what has ended and counts what is left for drawing.
void RemoveEndedAndCount(NB_EFF_DIRECTOR* director) {
    director->mUsedEmitterNum = 0;
    director->mUsedParticleNum = 0;
    director->mTrailNum = 0;
    director->mVertexNum = 0;
    director->mModelNum = 0;
    director->mUsedLayers = 0;
    NB_EMIT* emitter = director->GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mDelete != 0) {
            NB_PTCL* particle = static_cast<NB_PTCL*>(emitter->mParticles);
            while (particle != 0) {
                NB_PTCL* nextParticle = static_cast<NB_PTCL*>(particle->mNext);
                director->FreeTrail(particle);
                particle->mTexture = 0;
                particle->mFlags = 0;
                MoveToList(&emitter->mParticles, &director->mFreeParticles, particle);
                director->mUsedParticleNum++;
                particle = nextParticle;
            }
            emitter->mFlags &= ~(NB_EMIT::FLAG_READY | 1);
            MoveToList(&director->mUsedEmitters, &director->mFreeEmitters, emitter);
            director->mUsedEmitterNum++;
        } else {
            NB_PTCL* particle = static_cast<NB_PTCL*>(emitter->mParticles);
            while (particle != 0) {
                NB_PTCL* nextParticle = static_cast<NB_PTCL*>(particle->mNext);
                if ((particle->mFlags & NB_PTCL::FLAG_DEAD) == NB_PTCL::FLAG_DEAD) {
                    director->FreeTrail(particle);
                    particle->mTexture = 0;
                    particle->mFlags = 0;
                    MoveToList(&emitter->mParticles, &director->mFreeParticles, particle);
                    director->mUsedParticleNum++;
                } else {
                    if ((particle->mFlags & NB_PTCL::FLAG_MOVED) == NB_PTCL::FLAG_MOVED &&
                        (emitter->mParam->mFlags & EffectParam::FLAG_TRAIL) != 0 && sFullStep != 0) {
                        if (particle->mTrail.mPoints != 0) {
                            particle->mTrail.PushBack(particle->mPoint);
                        }
                        while (particle->mTrail.GetCount() > (particle->mScale.y > 0.0f ? particle->mScale.y : 0.0f)) {
                            particle->mTrail.PopFront();
                        }
                    }
                    particle->mFlags = (particle->mFlags | NB_PTCL::FLAG_READY) & ~NB_PTCL::FLAG_MOVED;
                    director->mUsedParticleNum++;
                    if ((emitter->mParam->mFlags & EffectParam::FLAG_TRAIL) != 0) {
                        director->mTrailNum++;
                        int division = MAX((int)emitter->mParam->mSize.z, 1);
                        director->mVertexNum += division * particle->mTrail.mCount * 2;
                    } else if (emitter->mSub->mEntries[emitter->mParam->mEntry].mKind == EffectEntry::KIND_MODEL) {
                        director->mModelNum++;
                    } else {
                        director->mVertexNum += 4;
                    }
                }
                particle = nextParticle;
            }
            emitter->mRadius = emitter->mNextRadius;
            emitter->mFlags |= NB_EMIT::FLAG_READY;
            emitter->mFlags &= ~NB_EMIT::FLAG_SEEN;
            switch (emitter->mParam->mFlags & EffectParam::FLAG_LAYER_MASK) {
                case EffectParam::FLAG_LAYER_1:
                    director->mUsedLayers |= NB_EFF_DIRECTOR::USED_LAYER_3D_OBJECT;
                    break;
                case EffectParam::FLAG_LAYER_2:
                    director->mUsedLayers |= NB_EFF_DIRECTOR::USED_LAYER_2D_OBJECT;
                    break;
                case EffectParam::FLAG_LAYER_MASK:
                    director->mUsedLayers |= NB_EFF_DIRECTOR::USED_LAYER_DEBUG;
                    break;
            }
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT) == NB_EMIT::FLAG_REFLECT) {
                director->mUsedLayers |= NB_EFF_DIRECTOR::USED_LAYER_REFLECT;
            }
            director->mUsedEmitterNum++;
        }
        emitter = next;
    }
    // Keeps 128 particles free: every third one of the effects that may lose some is taken away.
    if (director->mUsedParticleNum >= director->mParticleNum - 128) {
        int freed = 0;
        NB_EMIT* emitter = director->GetFirstEmitter();
        while (emitter != 0) {
            if ((emitter->mFlags & NB_EMIT::FLAG_THIN_OUT) == NB_EMIT::FLAG_THIN_OUT) {
                NB_PTCL* particle = static_cast<NB_PTCL*>(emitter->mParticles);
                int i = 0;
                while (particle != 0) {
                    NB_PTCL* nextParticle = static_cast<NB_PTCL*>(particle->mNext);
                    if (0.0f != particle->mLife && i % 3 == 0) {
                        director->FreeTrail(particle);
                        particle->mTexture = 0;
                        particle->mFlags = 0;
                        MoveToList(&emitter->mParticles, &director->mFreeParticles, particle);
                        freed++;
                    }
                    particle = nextParticle;
                    i++;
                    if (director->mUsedParticleNum - freed < director->mParticleNum - 128) {
                        break;
                    }
                }
            }
            emitter = static_cast<NB_EMIT*>(emitter->mNext);
            if (director->mUsedParticleNum - freed < director->mParticleNum - 128) {
                break;
            }
        }
    }
}

// 0x8022C9C8: places a matrix with a locator; flag 0x40 takes over the largest scale of a matrix.
void CalcLocatorMatrix(const Locator* locator, const Matrix3x4* local, Matrix3x4* matrix, Vector3* position,
                       unsigned int flags) {
    Matrix3x4 unused;
    Matrix3x4 identity;
    if (local == 0) {
        identity.SetIdentity();
        local = &identity;
    }
    if (matrix == 0) {
        matrix = &unused;
    }
    switch (locator->mType) {
        case Locator::TYPE_CAMERA: {
            Matrix3x4 base;
            const Camera& camera = RenderManager::Order()->GetCamera();
            if ((locator->mFlags & Locator::FLAG_POSITION_ONLY) != 0) {
                base = TransMatrix(camera.GetPosition());
            } else {
                SetMatrix(base, camera.GetPosition(), camera.GetRotation());
            }
            *matrix = base * *local;
            break;
        }
        case Locator::TYPE_MODEL: {
            if ((locator->mFlags & Locator::FLAG_POSITION_ONLY) != 0) {
                Matrix3x4 base =
                    TransMatrix(GetTranslation(static_cast<const ModelBase*>(locator->mSource)->GetPose().mMtx));
                *matrix = base * *local;
            } else {
                *matrix = static_cast<const ModelBase*>(locator->mSource)->GetPose().mMtx * *local;
            }
            break;
        }
        case Locator::TYPE_KEEP:
            break;
        case Locator::TYPE_MATRIX: {
            if ((locator->mFlags & Locator::FLAG_POSITION_ONLY) != 0) {
                Matrix3x4 base = TransMatrix(GetTranslation(*static_cast<const Matrix3x4*>(locator->mSource)));
                if ((flags & EffectParam::FLAG_LOCATOR_SCALE) != 0) {
                    Vector3 scale = GetScale(*static_cast<const Matrix3x4*>(locator->mSource));
                    float maxScale = MAX(scale.x, MAX(scale.y, scale.z));
                    base.Scale(maxScale, maxScale, maxScale);
                }
                *matrix = base * *local;
            } else {
                *matrix = *static_cast<const Matrix3x4*>(locator->mSource) * *local;
            }
            break;
        }
        case Locator::TYPE_POSITION: {
            Matrix3x4 base = TransMatrix(*static_cast<const Vector3*>(locator->mSource));
            *matrix = base * *local;
            break;
        }
        default:
            *matrix = *local;
            break;
    }
    if (position != 0) {
        *position = GetTranslation(*matrix);
    }
}

// 0x8022D078
void NB_EFF_DIRECTOR::Update(float step) {
    step *= RenderConfig::instance_->GetFrameStep();
    sStep = 1.0f;
    sFullStep = 1;
    while (step > 0.0f) {
        mStepCount++;
        if (step < 1.0f) {
            sStep = step;
            mTime += step;
            if (mTime < 1.0f) {
                sFullStep = 0;
            }
            mTime = fmod(mTime, 1.0);
            step = 0.0f;
        } else {
            step -= 1.0f;
        }
        NB_EMIT* emitter = GetFirstEmitter();
        float currentStep = sStep;
        while (emitter != 0) {
            sStep = currentStep * emitter->mStepScale;
            if ((emitter->mFlags & NB_EMIT::FLAG_STOPPED) == NB_EMIT::FLAG_STOPPED || emitter->mDelete != 0 ||
                ((emitter->mFlags & NB_EMIT::FLAG_STOP_UNSEEN) == NB_EMIT::FLAG_STOP_UNSEEN &&
                 (emitter->mFlags & NB_EMIT::FLAG_SEEN) != NB_EMIT::FLAG_SEEN)) {
                emitter = static_cast<NB_EMIT*>(emitter->mNext);
                continue;
            }
            Vector3 position = emitter->mPosition;
            CalcLocatorMatrix(&emitter->mLocator, &emitter->mMatrix, &sMatrix, &emitter->mPosition,
                              emitter->mParam->mFlags);
            position = position - emitter->mPosition;  // not used
            Emit(emitter, emitter->mParam, &sMatrix);
            UpdateParticles(emitter, static_cast<NB_PTCL*>(emitter->mParticles), &sMatrix);
            NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
            if ((emitter->mEmitState & 0x7F) == 0 && emitter->mParticles == 0) {
                NB_EMIT::Kill(emitter);
            } else {
                emitter->mTime += sStep;
                if (emitter->mTime >= emitter->mLocator.mLife && emitter->mLocator.mLife >= 0) {
                    emitter->mLocator.mType = Locator::TYPE_NONE;
                    emitter->mMatrix = sMatrix;
                    emitter->mLocator.mLife = -1;
                }
            }
            emitter = next;
        }
    }
}

// 0x8022D328: is it drawn in the current layer.
int IsDrawn(const NB_EMIT* emitter, int drawGroup) {
    if ((emitter->mFlags & NB_EMIT::FLAG_HIDDEN) == NB_EMIT::FLAG_HIDDEN ||
        (emitter->mFlags & NB_EMIT::FLAG_READY) != NB_EMIT::FLAG_READY) {
        return 0;
    }
    if (emitter->mDrawGroup != drawGroup) {
        return 0;
    }
    unsigned int flags = emitter->mParam->mFlags;
    unsigned int layer = flags & EffectParam::FLAG_LAYER_MASK;
    switch (RenderManager::instance_->GetLayerNo()) {
        case RenderManager::LAYER_REFLECT:
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT) != NB_EMIT::FLAG_REFLECT) {
                return 0;
            }
            if ((flags & EffectParam::FLAG_SCREEN_MASK) == EffectParam::FLAG_WARP ||
                (flags & EffectParam::FLAG_SCREEN_MASK) == EffectParam::FLAG_BLUR) {
                return 0;
            }
            break;
        case RenderManager::LAYER_3D_OBJECT:
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT_ONLY) == NB_EMIT::FLAG_REFLECT_ONLY) {
                return 0;
            }
            if (layer != EffectParam::FLAG_LAYER_1) {
                return 0;
            }
            break;
        case RenderManager::LAYER_2D_OBJECT:
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT_ONLY) == NB_EMIT::FLAG_REFLECT_ONLY) {
                return 0;
            }
            if (layer != EffectParam::FLAG_LAYER_2) {
                return 0;
            }
            break;
        case RenderManager::LAYER_DEBUG:
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT_ONLY) == NB_EMIT::FLAG_REFLECT_ONLY) {
                return 0;
            }
            if (layer != EffectParam::FLAG_LAYER_MASK) {
                return 0;
            }
            break;
        default:
            if ((emitter->mFlags & NB_EMIT::FLAG_REFLECT_ONLY) == NB_EMIT::FLAG_REFLECT_ONLY) {
                return 0;
            }
            if (layer != 0) {
                return 0;
            }
            break;
    }
    return 1;
}

// Effects at a camera, like the sky of the Last Cocoon, are at that of the first player. The picture of the second one
// shows them where they are for the first one, but seen from the other camera. Sets the matrix from the camera of the
// first player to that of the second one. false if the emitter stays in its place.
static bool GetCameraMove(const NB_EMIT* emitter, Matrix3x4* move) {
    const RenderManager* render = RenderManager::instance_;
    if (!render->mIsSecondPicture || emitter->mLocator.mType != Locator::TYPE_CAMERA) {
        return false;
    }
    const Camera& camera = render->GetCamera();
    const Camera& first = render->GetOtherCamera();
    if ((emitter->mLocator.mFlags & Locator::FLAG_POSITION_ONLY) == 0) {
        *move = camera.mInverseViewMtx * first.mViewMtx;
    } else {
        *move = TransMatrix(camera.GetPosition() - first.GetPosition());
    }
    return true;
}

static void MoveVertices(const Matrix3x4& move, Vertex* vertices, int num) {
    for (int i = 0; i < num; i++) {
        vertices[i].mPosition.Transform(move);
    }
}

// 0x8022D478
void NB_EFF_DIRECTOR::DrawParticles(int drawGroup) {
    const Camera& camera = RenderManager::instance_->GetCamera();
    NB_EMIT* emitter = GetFirstEmitter();
    while (mBusy != 0) {
    }
    mBusy = 1;
    Matrix3x4 view = camera.mViewMtx;
    Matrix3x4 inverseView = camera.mInverseViewMtx;
    for (; emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mParticles == 0 || !IsDrawn(emitter, drawGroup)) {
            continue;
        }
        Sphere sphere;
        sphere.mCenter = emitter->mPosition;
        sphere.mRadius = emitter->mRadius;
        Matrix3x4 move;
        const bool isMoved = GetCameraMove(emitter, &move);
        if (isMoved) {
            sphere.mCenter.Transform(move);
        }
        Scene* scene = RenderManager::instance_->GetScene();
        Sphere sceneSphere;
        if (RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
            // BUG: sceneSphere is set only below.
            scene = RenderManager::instance_->FindScene(sceneSphere);
            if (scene == 0) {
                scene = RenderManager::instance_->GetScene();
            }
            sceneSphere = sphere;
            sphere.mCenter.Transform(scene->mReflectMatrix);
        }
        if (!camera.GetFrustum().IsInside(sphere)) {
            continue;
        }
        if (RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
            view = camera.mViewMtx * scene->mReflectMatrix;
            inverseView = GetInverse(view);
        } else if ((emitter->mParam->mFlags & EffectParam::FLAG_FOG) == EffectParam::FLAG_FOG) {
            // BUG: sceneSphere is never set in this case.
            scene = RenderManager::instance_->FindScene(sceneSphere);
            if (scene == 0) {
                scene = RenderManager::instance_->GetScene();
            }
        }
        emitter->mFlags |= NB_EMIT::FLAG_SEEN;
        const Matrix3x4 viewerMatrix = isMoved ? GetInverse(move) * inverseView : inverseView;
        for (NB_PTCL* particle = static_cast<NB_PTCL*>(emitter->mParticles); particle != 0;
             particle = static_cast<NB_PTCL*>(particle->mNext)) {
            if ((particle->mFlags & NB_PTCL::FLAG_READY) == NB_PTCL::FLAG_READY) {
                DrawParticle(emitter, particle, &view, &viewerMatrix, scene, isMoved ? &move : 0);
            }
        }
    }
    mBusy = 0;
}

// 0x8022D754
void InitTextureAnimation(EffectEntry* entry) {
    entry->mTotalTexWidth = entry->mFrameNum * entry->mTexRect[2];
}

// 0x8022D790: the part of the texture that is shown at a time, returns the number of the frame.
int CalcTextureAnimation(Vector4* rect, const EffectEntry* entry, int time, int life, int* randomFrame, int frame) {
    int frameNum = entry->mFrameNum;
    rect->x = entry->mTexRect[0];
    rect->y = entry->mTexRect[1];
    rect->z = entry->mTexRect[2];
    rect->w = entry->mTexRect[3];
    if (frameNum <= 1) {
        return 0;
    }
    int loop = time / frameNum;
    int step = time - loop * frameNum;
    if (entry->mLoopNum > 0.0f && loop >= entry->mLoopNum) {
        step = frameNum - 1;
    }
    float rate = (float)step / (float)frameNum;
    int type = entry->mAnimeType == 5 ? 0 : entry->mAnimeType;
    switch (type) {
        case 2:
            rate *= 2.0f;
            rate = 1.0f - rate;
            rate = 1.0f - ABS(rate);
            break;
        case 3:
            rate *= 2.0f;
            rate = 0.5f * (1.0f + cosf((float)M_PI * (1.0f + rate)));
            break;
        case 1:
            rate = 0.5f * (1.0f + cosf((float)M_PI * (1.0f + rate)));
            break;
        default:
            rate = 1.0f - rate;
            rate = 1.0f - ABS(rate);
            break;
    }
    int current = (int)(entry->mFrameNum * rate);
    if (type == 6) {
        current = entry->mFrameNum - current;
    }
    if (entry->mFrameNum == current) {
        current = entry->mFrameNum - 1;
    }
    if (type == 4) {
        if (*randomFrame != step) {
            *randomFrame = current;
            step = rand() % entry->mFrameNum;
        }
    } else {
        step = (*randomFrame + current) % entry->mFrameNum;
    }
    rect->x += step * (entry->mTotalTexWidth / entry->mFrameNum);
    if (rect->x >= 1.0f) {
        int row = (int)rect->x;
        rect->x -= row;
        rect->y += rect->w * row;
    }
    return step;
}

// 0x8022DA70: makes a new particle; share is its place among the particles made together, 0 to 1. Nothing uses it.
NB_PTCL* NB_EFF_DIRECTOR::CreateParticle(const NB_EFF* sub, NB_EMIT* emitter, const EffectParam* param,
                                         float share) {
    NB_PTCL* particle = static_cast<NB_PTCL*>(TakeFree(&emitter->mParticles, &mFreeParticles, 0));
    if (particle == 0) {
        return 0;
    }
    particle->mTime = 0.0f;
    particle->mFlags = 0;
    CalcLocatorMatrix(&sLocator, 0, &particle->mMatrix, &particle->mBasePosition, param->mFlags);
    particle->mMatrix.ClearTranslation();
    particle->mMoved.Set(0.0f, 0.0f, 0.0f);
    particle->mStartOffset.Set(0.0f, 0.0f, 0.0f);
    if (!InitParticle(sub, emitter, param, particle, share)) {
        particle->mFlags |= NB_PTCL::FLAG_DEAD;
        return 0;
    }
    particle->mBasePosition += particle->mStartOffset * particle->mMatrix;
    particle->mPosition = particle->mBasePosition + particle->mMoved;
    ApplyOrbit(particle);
    if ((param->mFlags & EffectParam::FLAG_TRAIL) != 0) {
        particle->mTrail.Init(mTrails.Alloc(), 64);
        particle->mPoint.Set(particle->mPosition, particle->mRotation.x, particle->mScale.x);
    } else {
        FreeTrail(particle);
    }
    particle->mFlags |= NB_PTCL::FLAG_MOVED;
    return particle;
}

// 0x8022DD1C: puts a particle into the drawing lists.
void DrawParticle(NB_EMIT* emitter, NB_PTCL* particle, const Matrix3x4* view, const Matrix3x4* inverseView,
                  Scene* scene, const Matrix3x4* move) {
    const EffectParam* param = emitter->mParam;
    bool applyMove = move != 0;
    if ((param->mDistanceFlags & EffectParam::DISTANCE_FLAG_HIDE) != 0) {
        Vector3 distance = GetTranslation(*inverseView) - particle->mPosition;
        if (distance.GetLength() > param->mDistanceStart + param->mDistanceRange) {
            return;
        }
    }
    if ((emitter->mFlags & NB_EMIT::FLAG_FADE_NEAR) == NB_EMIT::FLAG_FADE_NEAR) {
        particle->mDrawFlags |= DRAW_FADE_NEAR;
    } else {
        particle->mDrawFlags &= ~DRAW_FADE_NEAR;
    }
    if ((emitter->mFlags & NB_EMIT::FLAG_FADE_FAR) == NB_EMIT::FLAG_FADE_FAR) {
        particle->mDrawFlags |= DRAW_FADE_FAR;
    } else {
        particle->mDrawFlags &= ~DRAW_FADE_FAR;
    }
    const EffectEntry* entry = particle->mEntry;
    float centerX = entry->mCenter[0];
    float centerY = entry->mCenter[1];
    Vector4 rect;
    rect.x = particle->mTexRect.x;
    rect.y = particle->mTexRect.y;
    rect.z = particle->mTexRect.z;
    rect.w = particle->mTexRect.w;
    Color color = emitter->mColor * particle->mColor;
    Vector3 position;
    if (0.0f != param->mCameraOffset) {
        Vector3 direction = GetTranslation(*inverseView) - particle->mPosition;
        direction.Normalize();
        position = direction * param->mCameraOffset;
        position += particle->mPosition;
    } else {
        position = particle->mPosition;
    }
    int billboard = 0;
    if ((param->mFlags & EffectParam::FLAG_KEEP_U) == 0) {
        rect.x += rect.z;
        rect.z = -rect.z;
    }
    if ((param->mFlags & EffectParam::FLAG_KEEP_V) == 0) {
        rect.y += rect.w;
        rect.w = -rect.w;
    }
    Matrix3x4 matrix;
    if ((param->mFlags & EffectParam::FLAG_FREE_ROTATION) != 0) {
        Matrix3x4 rotation;
        if ((param->mFlags & EffectParam::FLAG_ROTATION_ZXY) != 0) {
            rotation = RotMatrixZXY(particle->mRotation);
        } else if ((param->mFlags & EffectParam::FLAG_ROTATION_EULER) != 0) {
            rotation = EulerMatrix(particle->mRotation);
        } else {
            rotation = EulerMatrixYXZ(particle->mRotation);
        }
        if ((param->mFlags & EffectParam::FLAG_DIRECTION) != 0) {
            Vector3 direction = GetRotationFromDirection(particle->mDirection);
            Matrix3x4 directionMatrix = EulerMatrixYXZ(direction);
            rotation.PreMultiply(directionMatrix);
        }
        if (param->mGround != 0) {
            Matrix3x4 roll = RotMatrix(particle->mRollAxis, particle->mRollAngle);
            rotation.PreMultiply(roll);
        }
        matrix = particle->mMatrix * rotation;
        matrix.SetTranslation(position.x, position.y, position.z);
        centerX = 1.0f - centerX;
    } else if ((param->mFlags & EffectParam::FLAG_UPRIGHT) != 0) {
        matrix = EulerMatrixYXZ(0.0f, RenderManager::instance_->GetCamera().GetRotation().y, -particle->mRotation.z);
        if (applyMove) {
            // Only the place moves: the rotation of the move would tilt it by the pitch of the cameras.
            position.Transform(*move);
            applyMove = false;
        }
        rect.x += rect.z;
        rect.z = -rect.z;
        matrix.SetTranslation(position.x, position.y, position.z);
        if ((param->mFlags & EffectParam::FLAG_LOCATOR_SCALE) != 0) {
            Vector3 scale = GetScale(particle->mMatrix);
            float maxScale = MAX(scale.x, MAX(scale.y, scale.z));
            matrix.Scale(maxScale, maxScale, maxScale);
        }
    } else if ((param->mFlags & EffectParam::FLAG_UPRIGHT_LOCAL) != 0) {
        Matrix3x4 rotation =
            EulerMatrixYXZ(0.0f, RenderManager::instance_->GetCamera().GetRotation().y, -particle->mRotation.z);
        rect.x += rect.z;
        rect.z = -rect.z;
        matrix = particle->mMatrix * rotation;
        matrix.SetTranslation(position.x, position.y, position.z);
    } else if ((param->mFlags & EffectParam::FLAG_TRAIL) == 0) {
        matrix = *inverseView;
        if ((param->mFlags & EffectParam::FLAG_LOCATOR_SCALE) != 0) {
            Vector3 scale = GetScale(particle->mMatrix);
            float maxScale = MAX(scale.x, MAX(scale.y, scale.z));
            matrix.Scale(maxScale, maxScale, maxScale);
        }
        matrix.SetTranslation(position.x, position.y, position.z);
        if (0.0f != particle->mRotation.z) {
            Matrix3x4 rotation = RotMatrix('z', particle->mRotation.z);
            matrix = matrix * rotation;
        }
        centerX = 1.0f - centerX;
        billboard = 1;
    }
    if (entry->mKind == EffectEntry::KIND_MODEL) {
        matrix.ClearTranslation();
        matrix.Scale(particle->mScale * entry->mRadius);
        matrix.SetTranslation(position.x, position.y, position.z);
        if (applyMove) {
            matrix = *move * matrix;
        }
        AddModel(&matrix, particle->mModel, &color, particle->mDrawFlags, &particle->mTextureTransU, view, scene);
    } else if ((param->mFlags & EffectParam::FLAG_TRAIL) == EffectParam::FLAG_TRAIL) {
        if (particle->mTrail.mCount > 1) {
            int division = MAX((int)param->mSize.z, 1);
            Vertex* vertices = AllocVertices(division * particle->mTrail.mCount * 2);
            if (vertices != 0) {
                int num = 0;
                float u = rect.x;
                float v = rect.y;
                float uStep = rect.z / (particle->mTrail.mCount - 1);
                float width = 1.0f;
                Vector3 side;
                Vector3 axis;
                if ((param->mFlags & EffectParam::FLAG_LOCATOR_SCALE) != 0) {
                    Vector3 scale = GetScale(particle->mMatrix);
                    width = MAX(scale.x, MAX(scale.y, scale.z));
                }
                for (unsigned int i = 0; i < particle->mTrail.mCount; i++) {
                    const EffTraceInfo* points[4];
                    points[0] = &particle->mTrail[MAX((int)i - 2, 0)];
                    points[1] = &particle->mTrail[MAX((int)i - 1, 0)];
                    points[2] = &particle->mTrail[i];
                    points[3] = &particle->mTrail[MIN(i + 1, particle->mTrail.mCount - 1)];
                    Vector3 oldPosition = points[1]->mPosition;
                    float oldSize = particle->mTrail[MAX((int)i - 1, 0)].mSize;
                    float newSize = particle->mTrail[i].mSize;
                    float oldAngle = particle->mTrail[MAX((int)i - 1, 0)].mAngle;
                    float newAngle = particle->mTrail[i].mAngle;
                    for (int j = 0; j < division; j++) {
                        float rate = (float)(j + 1) / (float)division;
                        if (i == 0) {
                            rate = 1.0f;
                        }
                        Vector3 center;
                        float size;
                        float angle;
                        if (1.0f == rate) {
                            center = points[2]->mPosition;
                            size = newSize;
                            angle = newAngle;
                        } else {
                            center = CatmullRom(points[0]->mPosition, points[1]->mPosition, points[2]->mPosition,
                                                points[3]->mPosition, rate);
                            size = (newSize - oldSize) * rate + oldSize;
                            angle = (newAngle - oldAngle) * rate + oldAngle;
                        }
                        size *= width;
                        if (i == 0) {
                            side = points[3]->mPosition - center;
                        } else {
                            side = center - oldPosition;
                        }
                        oldPosition = center;
                        if ((param->mFlags & EffectParam::FLAG_FREE_ROTATION) != 0) {
                            axis = side;
                            side = side.Cross(Vector3(0.0f, 1.0f, 0.0f));
                            if (!axis.IsZero()) {
                                side.Transform(RotMatrix(axis, angle));
                            }
                        } else {
                            axis = GetTranslation(*inverseView) - center;
                            side = axis.Cross(side);
                        }
                        if (side.GetSquareLength() > 0.0f) {
                            side.Normalize();
                        }
                        vertices[num].mPosition.Set(size * side.x + center.x, size * side.y + center.y,
                                                    size * side.z + center.z);
                        vertices[num + 1].mPosition.Set(-size * side.x + center.x, -size * side.y + center.y,
                                                        -size * side.z + center.z);
                        vertices[num].mU = u - uStep * (1.0f - rate);
                        vertices[num].mV = v + rect.w;
                        vertices[num + 1].mU = u - uStep * (1.0f - rate);
                        vertices[num + 1].mV = v;
                        num += 2;
                        if (i == 0) {
                            break;
                        }
                    }
                    u += uStep;
                }
                if (move != 0) {
                    MoveVertices(*move, vertices, num);
                }
                AddStrip(num, vertices, particle->mTexture, particle->mTexture2, &color, particle->mDrawFlags,
                         param->mUnk68, 1, view, scene);
            }
        }
    } else {
        Vertex* vertices = AllocVertices(4);
        if (vertices != 0) {
            centerX *= entry->mRadius;
            centerY *= entry->mRadius;
            vertices[0].mPosition.Set(-particle->mScale.x * (entry->mRadius - centerX), particle->mScale.y * centerY,
                                      0.0f);
            vertices[1].mPosition.Set(-particle->mScale.x * (entry->mRadius - centerX),
                                      -particle->mScale.y * (entry->mRadius - centerY), 0.0f);
            vertices[2].mPosition.Set(particle->mScale.x * centerX, particle->mScale.y * centerY, 0.0f);
            vertices[3].mPosition.Set(particle->mScale.x * centerX,
                                      -particle->mScale.y * (entry->mRadius - centerY), 0.0f);
            vertices[0].mU = rect.x + rect.z;
            vertices[0].mV = rect.y + rect.w;
            vertices[1].mU = rect.x + rect.z;
            vertices[1].mV = rect.y;
            vertices[2].mU = rect.x;
            vertices[2].mV = rect.y + rect.w;
            vertices[3].mU = rect.x;
            vertices[3].mV = rect.y;
            vertices[0].mPosition.Transform(matrix);
            vertices[1].mPosition.Transform(matrix);
            vertices[2].mPosition.Transform(matrix);
            vertices[3].mPosition.Transform(matrix);
            if (applyMove) {
                MoveVertices(*move, vertices, 4);
            }
            AddStrip(4, vertices, particle->mTexture, particle->mTexture2, &color, particle->mDrawFlags, param->mUnk68,
                     billboard, view, scene);
        }
    }
}

// 0x8022FAC4
int NB_EFF_DIRECTOR::Play(const NB_EFF* sub, int index, unsigned int type, const void* source,
                        const Vector3* position, const Vector3* rotation, float scale, const Color* color,
                        unsigned int flags, int life) {
    if (sub == 0) {
        return 0;
    }
    Vector3 zero(0.0f, 0.0f, 0.0f);
    Color white(1.0f, 1.0f, 1.0f, 1.0f);
    if (position == 0) {
        position = &zero;
    }
    if (rotation == 0) {
        rotation = &zero;
    }
    if (color == 0) {
        color = &white;
    }
    int first;
    int last;
    if (index < 0) {
        first = 0;
        last = sub->mParamNum;
    } else {
        first = index;
        last = index + 1;
    }
    if (sub->mParamNum < last) {
        return 0;
    }
    sLastId++;
    if (sLastId > 100000) {
        sLastId = 1;
    }
    NB_EMIT* firstEmitter = 0;
    for (int i = first; i < last; i++) {
        if (sub->mParamEnabled[i] == 0) {
            continue;
        }
        NB_EMIT* emitter = static_cast<NB_EMIT*>(TakeFree(&mUsedEmitters, &mFreeEmitters, 0));
        if (emitter == 0) {
            continue;
        }
        if (firstEmitter == 0) {
            firstEmitter = emitter;
        }
        emitter->mFlags = 1;
        if (mFadeNear != 0) {
            emitter->mFlags |= NB_EMIT::FLAG_FADE_NEAR;
        }
        if (mFadeFar != 0) {
            emitter->mFlags |= NB_EMIT::FLAG_FADE_FAR;
        }
        emitter->mTime = 0.0f;
        emitter->mSub = sub;
        emitter->mParam = &sub->mParams[i];
        emitter->mParticles = 0;
        emitter->mEmitState = 1;
        emitter->mFile = sFile;
        emitter->mKey = sKey;
        emitter->mGroup = sGroup;
        emitter->mInfoId = sCurrentInfoId;
        emitter->mId = sLastId;
        emitter->mKind = mKind;
        emitter->mDrawGroup = mDrawGroup;
        emitter->mScale = scale * emitter->mParam->mScale;
        emitter->mColor = *color;
        emitter->mLocator.mType = type;
        emitter->mLocator.mSource = source;
        emitter->mLocator.mFlags = flags;
        emitter->mLocator.mLife = life;
        SetMatrix(emitter->mMatrix, *position, *rotation);
        emitter->mStartMatrix = emitter->mMatrix;
        CalcLocatorMatrix(&emitter->mLocator, &emitter->mMatrix, 0, &emitter->mPosition, emitter->mParam->mFlags);
        emitter->mDelete = 0;
        emitter->mNextRadius = 0.0f;
        emitter->mRadius = 0.0f;
        emitter->mSpeed = Vector3(0.0f, 0.0f, 0.0f);
        emitter->mStepScale = 1.0f;
        if (sSkipSteps > 0) {
            SkipSteps(emitter, sSkipSteps);
        }
    }
    if (firstEmitter != 0) {
        for (unsigned int i = 0; i < sub->mLightNum; i++) {
            if (sub->mLightEnabled[i] == 0) {
                continue;
            }
            for (int j = 0; j < mLightNum; j++) {
                if (mLights[j].mSub == 0) {
                    mLights[j].Start(this, firstEmitter, i);
                    mLights[j].mFile = sFile;
                    mLights[j].SetKey(sKey, sGroup);
                    mLights[j].mInfoId = sCurrentInfoId;
                    break;
                }
            }
        }
    }
    return firstEmitter != 0 ? sLastId : 0;
}

// 0x80230034
void NB_EFF_DIRECTOR::ReduceByDistance(const NB_EMIT* emitter, const EffectParam* param, const Matrix3x4* matrix,
                                       int* time,
                         int* interval, int* num) {
    int newTime = *time;
    int newInterval = *interval;
    int newNum = *num;
    if ((param->mDistanceFlags & EffectParam::DISTANCE_FLAG_FEWER) != 0 && param->mDistanceStart > 0.0f) {
        float rate = 1.0f;
        float distance = (RenderManager::instance_->GetCamera().GetPosition() - GetTranslation(*matrix)).GetLength();
        if (distance > param->mDistanceStart) {
            float value = (distance - param->mDistanceStart) / param->mDistanceRange;
            if (value > 1.0f) {
                value = 1.0f;
            }
            if (value < rate) {
                rate = value;
            }
        } else {
            rate = 0.0f;
        }
        if (rate > 0.0f) {
            float value = rate * (param->mDistanceIntervalScale - 1.0f) + 1.0f;
            value *= newInterval;
            if (value > newNum) {
                value = value / newNum;
                newNum = 1;
            }
            newInterval = (int)value;
            newTime += emitter - mEmitters;
        }
    }
    *time = newTime;
    *interval = newInterval;
    *num = newNum;
}

// 0x802301EC: moves an effect and makes its new particles.
void NB_EFF_DIRECTOR::Emit(NB_EMIT* emitter, const EffectParam* param, const Matrix3x4* matrix) {
    if ((emitter->mEmitState & 0x7F) == 0) {
        return;
    }
    if (sFullStep == 0) {
        return;
    }
    if (!(emitter->mTime >= param->mDelay)) {
        return;
    }
    int time = (int)emitter->mTime - param->mDelay;
    if (param->mDuration > 0 && param->mDuration <= time) {
        emitter->mEmitState &= 0x80;
    }
    if ((emitter->mEmitState & 0x7F) == 0) {
        return;
    }
    int interval = param->mInterval >= 1 ? param->mInterval : 1;
    int num = param->mNum >= 1 ? param->mNum : 1;
    ReduceByDistance(emitter, param, matrix, &time, &interval, &num);
    int index = GetIndex(emitter->mSub, param);
    if (HasCurve(emitter->mSub, index, CURVE_FLAG_POSITION) && param->mDuration > 0) {
        Matrix3x4 rotation = GetRotationMatrix(emitter->mStartMatrix);
        emitter->mMatrix = emitter->mStartMatrix;
        float rate = (emitter->mTime - param->mDelay) / param->mDuration;
        Vector3 move;
        move.x = CalcCurve(CURVE_POSITION, index, emitter->mSub, rate, 0.0f, 0) -
                 CalcCurve(CURVE_POSITION, index, emitter->mSub, 0.0f, 0.0f, 0);
        move.y = CalcCurve(CURVE_POSITION + 1, index, emitter->mSub, rate, 0.0f, 0) -
                 CalcCurve(CURVE_POSITION + 1, index, emitter->mSub, 0.0f, 0.0f, 0);
        move.z = CalcCurve(CURVE_POSITION + 2, index, emitter->mSub, rate, 0.0f, 0) -
                 CalcCurve(CURVE_POSITION + 2, index, emitter->mSub, 0.0f, 0.0f, 0);
        move *= emitter->mScale;
        move.Transform(rotation);
        move += GetTranslation(emitter->mMatrix);
        emitter->mMatrix.SetTranslation(move.x, move.y, move.z);
    } else {
        Matrix3x4 rotation = emitter->mStartMatrix;
        Vector3 move = param->mPositionAdd;
        move *= emitter->mScale;
        rotation.ClearTranslation();
        move.Transform(rotation);
        move = move * sStep;
        move += GetTranslation(emitter->mMatrix);
        emitter->mMatrix.SetTranslation(move.x, move.y, move.z);
        if (sFullStep != 0) {
            move = GetTranslation(emitter->mMatrix) * param->mPositionScale;
            emitter->mMatrix.SetTranslation(move.x, move.y, move.z);
        }
    }
    Vector3 position = emitter->mSpeed * sStep;
    position += GetTranslation(emitter->mMatrix);
    emitter->mMatrix.SetTranslation(position.x, position.y, position.z);
    emitter->mNextRadius = 0.0f;
    if (time % interval == 0) {
        for (int i = 0; i < num; i++) {
            CreateParticle(emitter->mSub, emitter, param, (float)i / (float)num);
        }
    }
}

// 0x80230780: gives a new particle its first values.
int InitParticle(const NB_EFF* sub, NB_EMIT* emitter, const EffectParam* param, NB_PTCL* particle, float share) {
    if (sub->mEntries[param->mEntry].mKind == EffectEntry::KIND_MODEL) {
        particle->mModel = sub->mResources[param->mEntry].mModel;
        particle->mLife = param->mLife;
        particle->mEntry = &sub->mEntries[param->mEntry];
    } else {
        const EffectEntry* entry = &sub->mEntries[param->mEntry];
        particle->mEntry = entry;
        if (entry->mRandomFrame == 1) {
            particle->mStartTexFrame = entry->mFrameNum != 0 ? rand() % entry->mFrameNum : 0;
        } else {
            particle->mStartTexFrame = 0;
        }
        particle->mTexFrame = particle->mStartTexFrame;
        if (sub->mEntries[param->mEntry].mKind == EffectEntry::KIND_TEXTURE_PAIR) {
            particle->mTexture = &sub->mResources[param->mEntry].mTextures->mTexture0;
            particle->mTexture2 = &sub->mResources[param->mEntry].mTextures->mTexture1;
            if ((param->mFlags & EffectParam::FLAG_SCREEN_MASK) == EffectParam::FLAG_BLUR) {
                particle->mTexture = particle->mTexture2;
            }
        } else {
            particle->mTexture = sub->mResources[param->mEntry].mTexture;
            particle->mTexture2 = 0;
        }
        if (param->mLife == 0) {
            particle->mLife = particle->mEntry->mFrameNum * param->mAnimeSpeed;
        } else {
            particle->mLife = param->mLife;
        }
    }
    if (particle->mTexture == 0) {
        return 0;
    }
    InitRandom(particle, param);
    int index = GetIndex(emitter->mSub, param);
    Vector3 position;
    CalcStartPosition(&position, particle, index, emitter);
    position.x *= emitter->mScale;
    position.y *= emitter->mScale;
    position.z *= emitter->mScale;
    if (param->mPositionLock != 0) {
        position.y = particle->mPositionRatio[0] * position.x;
        position.z = particle->mPositionRatio[1] * position.x;
    }
    CalcStartRotation(&particle->mRotation, particle, index, emitter);
    if ((param->mFlags & EffectParam::FLAG_FREE_ROTATION) != 0) {
        if (param->mRotationLock != 0) {
            particle->mRotation.y = particle->mRotationRatio[0] * particle->mRotation.x;
            particle->mRotation.z = particle->mRotationRatio[1] * particle->mRotation.x;
        }
    } else if ((emitter->mSub->mCurveFlags[index] & CURVE_FLAG_ROTATION) != CURVE_FLAG_ROTATION) {
        particle->mRotation.x = 0.0f;
        particle->mRotation.y = 0.0f;
        particle->mRotation.z = param->mRotation.z + particle->mRandomRotation.z;
    }
    CalcStartSize(&particle->mScale, particle, index, emitter);
    particle->mScale.x *= emitter->mScale;
    particle->mScale.y *= emitter->mScale;
    particle->mScale.z *= emitter->mScale;
    if (param->mSizeLock != 0) {
        particle->mScale.y = particle->mScaleRatio[0] * particle->mScale.x;
        particle->mScale.z = particle->mScaleRatio[1] * particle->mScale.x;
    }
    if (HasCurve(emitter->mSub, index, CURVE_FLAG_ORBIT_RADIUS)) {
        particle->mOrbitRadius = CalcCurve(CURVE_ORBIT_RADIUS, index, emitter->mSub, 0.0f,
                                           particle->mRandomOrbitRadius, 0);
        particle->mOrbitRadius *= emitter->mScale;
    } else {
        particle->mOrbitRadius = param->mOrbitRadius + particle->mRandomOrbitRadius;
        particle->mOrbitRadius *= emitter->mScale;
    }
    CalcStartOrbitRotation(&particle->mOrbitRotation, particle, index, emitter);
    if (param->mOrbitLock != 0) {
        particle->mOrbitRotation.y = particle->mOrbitRotationRatio[0] * particle->mOrbitRotation.x;
        particle->mOrbitRotation.z = particle->mOrbitRotationRatio[1] * particle->mOrbitRotation.x;
    }
    CalcStartVelocity(&particle->mVelocity, particle, index, emitter);
    particle->mVelocity.x *= emitter->mScale;
    particle->mVelocity.y *= emitter->mScale;
    particle->mVelocity.z *= emitter->mScale;
    if (param->mVelocityLock != 0) {
        particle->mVelocity.y = particle->mVelocityRatio[0] * particle->mVelocity.x;
        particle->mVelocity.z = particle->mVelocityRatio[1] * particle->mVelocity.x;
    }
    CalcStartColor(&particle->mColor, particle, index, emitter);
    if (param->mColorLock != 0) {
        particle->mColor.g = particle->mColorRatio[0] * particle->mColor.r;
        particle->mColor.b = particle->mColorRatio[1] * particle->mColor.r;
    }
    if ((param->mFlags & EffectParam::FLAG_NO_CLAMP) == 0) {
        ClampColor(particle->mColor);
    }
    const NB_EFF* curves = emitter->mSub;
    if (HasCurve(curves, index, CURVE_FLAG_TEXTURE_TRANS)) {
        particle->mTextureTransU = CalcCurve(CURVE_TEXTURE_TRANS, index, curves, 0.0f, 0.0f, 0);
        particle->mTextureTransV = CalcCurve(CURVE_TEXTURE_TRANS + 1, index, curves, 0.0f, 0.0f, 0);
    } else {
        particle->mTextureTransU = 0.0f;
        particle->mTextureTransV = 0.0f;
    }
    if ((param->mFlags & EffectParam::FLAG_LIGHT) != 0) {
        particle->mDrawFlags = 2;
    } else {
        particle->mDrawFlags = DRAW_NO_LIGHT | 2;
    }
    if ((param->mFlags & EffectParam::FLAG_FOG) != 0) {
        particle->mDrawFlags |= DRAW_FOG;
    }
    if ((param->mFlags & EffectParam::FLAG_DEPTH_WRITE) == 0) {
        particle->mDrawFlags |= DRAW_NO_DEPTH_WRITE;
    }
    if ((param->mFlags & EffectParam::FLAG_FIRST) != 0) {
        particle->mDrawFlags |= DRAW_FIRST;
    } else if ((param->mFlags & EffectParam::FLAG_LAST) != 0) {
        particle->mDrawFlags |= DRAW_LAST;
    }
    if ((param->mFlags & EffectParam::FLAG_NO_DEPTH_TEST) != 0) {
        particle->mDrawFlags |= DRAW_NO_DEPTH_TEST;
    }
    particle->mDrawFlags |= 1;
    switch (param->mFlags & EffectParam::FLAG_SCREEN_MASK) {
        case EffectParam::FLAG_WARP:
            particle->mDrawFlags |= DRAW_WARP;
            break;
        case EffectParam::FLAG_BLUR:
            particle->mDrawFlags |= DRAW_BLUR;
            break;
    }
    switch (param->mBlendType) {
        case EffectParam::BLEND_TYPE_ADD:
            particle->mDrawFlags |= DRAW_BLEND_ADD;
            break;
        case EffectParam::BLEND_TYPE_SUBTRACT:
            particle->mDrawFlags |= DRAW_BLEND_SUBTRACT;
            break;
        case EffectParam::BLEND_TYPE_MULTIPLY:
            particle->mDrawFlags |= DRAW_BLEND_MULTIPLY;
            break;
        case EffectParam::BLEND_TYPE_SCREEN:
            particle->mDrawFlags |= DRAW_BLEND_SCREEN;
            break;
        case EffectParam::BLEND_TYPE_SUBTRACT2:
            particle->mDrawFlags |= DRAW_BLEND_SUBTRACT2;
            break;
    }
    if (sub->mEntries[param->mEntry].mKind == EffectEntry::KIND_TEXTURE_PAIR) {
        particle->mDrawFlags |= DRAW_TEXTURE2;
    }
    particle->mStartOffset += position;
    particle->mTrail.mStart = 0;
    particle->mTrail.mCount = 0;
    particle->mDirection = Vector3(0.0f, 0.0f, 0.0f);
    particle->mRollAngle = 0.0f;
    particle->mRollAxis = Vector3(1.0f, 0.0f, 0.0f);
    return 1;
}

// 0x80230F3C: makes the radius of the effect large enough for a particle.
void ExtendRadius(NB_EMIT* emitter, const NB_PTCL* particle) {
    const EffectEntry* entry = particle->mEntry;
    const EffectParam* param = emitter->mParam;
    float radius;
    if (entry->mKind == EffectEntry::KIND_MODEL) {
        const ModelBase* model = particle->mModel;
        float scale = EFF_MAX_ABS(particle->mScale);
        scale *= entry->mRadius;
        float size = scale * model->mBoundRadius;
        size += scale * model->mBoundCenter.GetLength();
        switch (emitter->mLocator.mType) {
            case Locator::TYPE_MODEL:
                if ((emitter->mLocator.mFlags & Locator::FLAG_POSITION_ONLY) != Locator::FLAG_POSITION_ONLY) {
                    const ModelBase* source = static_cast<const ModelBase*>(emitter->mLocator.mSource);
                    Vector3 sourceScale = GetScale(source->GetPose().mMtx);
                    size *= MAX(1.0f, EFF_MAX_ABS(sourceScale));
                }
                break;
            case Locator::TYPE_MATRIX:
                if ((emitter->mLocator.mFlags & Locator::FLAG_POSITION_ONLY) != Locator::FLAG_POSITION_ONLY) {
                    const Matrix3x4* matrix = static_cast<const Matrix3x4*>(emitter->mLocator.mSource);
                    Vector3 matrixScale = GetScale(*matrix);
                    size *= MAX(1.0f, EFF_MAX_ABS(matrixScale));
                }
                break;
        }
        radius = (particle->mPosition - emitter->mPosition).GetLength() + Abs(size);
    } else if ((param->mFlags & EffectParam::FLAG_TRAIL) != 0) {
        radius = 0.0f;
        for (unsigned int i = 0; i < particle->mTrail.mCount; i++) {
            const EffTraceInfo& point = particle->mTrail[i];
            float size = point.mSize;
            size *= particle->mEntry->mRadius;
            float distance = (point.mPosition - emitter->mPosition).GetLength() + Abs(size);
            if (distance > radius) {
                radius = distance;
            }
        }
    } else {
        float scale = EFF_MAX_ABS(particle->mScale);
        float size = scale * entry->mRadius;
        radius = (particle->mPosition - emitter->mPosition).GetLength() + Abs(size);
    }
    radius = MAX(0.01f, radius);
    if (radius > emitter->mNextRadius) {
        emitter->mNextRadius = radius;
    }
}

// 0x80231508: moves a particle away from the center of its rotation.
void ApplyOrbit(NB_PTCL* particle) {
    if (0.0f != particle->mOrbitRadius) {
        Matrix3x4 matrix;
        if (0.0f != particle->mOrbitRotation.x || 0.0f != particle->mOrbitRotation.y ||
            0.0f != particle->mOrbitRotation.z) {
            if (0.0f != particle->mOrbitRotation.x || 0.0f != particle->mOrbitRotation.y) {
                if (0.0f != particle->mOrbitRotation.x) {
                    matrix = RotMatrix('x', particle->mOrbitRotation.x)
                                 .GetPreMultiplied(RotMatrix('y', particle->mOrbitRotation.y));
                } else {
                    matrix = RotMatrix('y', particle->mOrbitRotation.y);
                }
            } else {
                matrix.SetIdentity();
            }
            if (0.0f != particle->mOrbitRotation.z) {
                matrix.PreMultiply(RotMatrix('z', particle->mOrbitRotation.z));
            }
            matrix.PreMultiply(particle->mMatrix);
        } else {
            matrix = particle->mMatrix;
        }
        particle->mPosition += Vector3(0.0f, 0.0f, particle->mOrbitRadius) * matrix;
    }
}

// 0x80231754: moves the particles of an effect.
void UpdateParticles(NB_EMIT* emitter, NB_PTCL* particle, const Matrix3x4* matrix) {
    const EffectParam* param = emitter->mParam;
    for (; particle != 0; particle = static_cast<NB_PTCL*>(particle->mNext)) {
        Vector3 oldPosition = particle->mPosition;
        if (param->mFollowTime < 0 || particle->mTime < param->mFollowTime) {
            CalcLocatorMatrix(&sLocator, 0, &particle->mMatrix, &particle->mBasePosition, param->mFlags);
            particle->mMatrix.ClearTranslation();
            particle->mBasePosition += particle->mStartOffset * particle->mMatrix;
            particle->mPosition = particle->mBasePosition + particle->mMoved;
            ApplyOrbit(particle);
        }
        if ((particle->mFlags & NB_PTCL::FLAG_DEAD) != NB_PTCL::FLAG_DEAD) {
            particle->mFlags |= NB_PTCL::FLAG_MOVED;
            if (UpdateParticle(emitter, param, particle, &oldPosition, matrix, 0.0f == particle->mTime)) {
                particle->mFlags |= NB_PTCL::FLAG_DEAD;
            } else {
                particle->mTime += sStep;
                ExtendRadius(emitter, particle);
            }
        }
    }
}

// 0x8023193C: one step of a particle. Returns 1 when it has ended.
int UpdateParticle(const NB_EMIT* emitter, const EffectParam* param, NB_PTCL* particle, const Vector3* oldPosition,
                   const Matrix3x4* matrix, int isNew) {
    if (particle->mLife > 0.0f && particle->mLife <= particle->mTime && param->mLife != 0) {
        return 1;
    }
    if (particle->mColor.a < 1.0f / 255.0f ||
        (particle->mColor.r < 1.0f / 255.0f && particle->mColor.g < 1.0f / 255.0f &&
         particle->mColor.b < 1.0f / 255.0f)) {
        return 1;
    }
    if (particle->mEntry->mKind != EffectEntry::KIND_MODEL) {
        int time = (int)(particle->mTime * param->mAnimeSpeed);
        particle->mTexFrame = CalcTextureAnimation(&particle->mTexRect, particle->mEntry, time, (int)particle->mLife,
                                       &particle->mStartTexFrame, particle->mTexFrame);
    }
    if (isNew) {
        return 0;
    }
    int index = GetIndex(emitter->mSub, param);
    const NB_EFF* sub = emitter->mSub;
    float bounce;
    float rate = particle->mTime / particle->mLife;

    if (sub->mFixedFlags == 0 || (sub->mFixedFlags[index] & NB_EFF::FIXED_ROTATION) != NB_EFF::FIXED_ROTATION) {
        if (HasCurve(sub, index, CURVE_FLAG_ROTATION)) {
            int multiply = param->mRotationMul & 1;
            particle->mRotation.x =
                CalcCurve(CURVE_ROTATION, index, sub, rate, particle->mRandomRotation.x, multiply);
            particle->mRotation.y =
                CalcCurve(CURVE_ROTATION + 1, index, sub, rate, particle->mRandomRotation.y, multiply);
            particle->mRotation.z =
                CalcCurve(CURVE_ROTATION + 2, index, sub, rate, particle->mRandomRotation.z, multiply);
        } else if ((param->mFlags & EffectParam::FLAG_FREE_ROTATION) == 0) {
            particle->mRotation.z += sStep * param->mRotationAdd.z;
        } else {
            particle->mRotation.x += sStep * param->mRotationAdd.x;
            particle->mRotation.y += sStep * param->mRotationAdd.y;
            particle->mRotation.z += sStep * param->mRotationAdd.z;
        }
        if ((param->mFlags & EffectParam::FLAG_FREE_ROTATION) != 0 && param->mRotationLock != 0) {
            particle->mRotation.y = particle->mRotationRatio[0] * particle->mRotation.x;
            particle->mRotation.z = particle->mRotationRatio[1] * particle->mRotation.x;
        }
    }

    Vector3 move;
    if (0.0f != particle->mVelocity.x || 0.0f != particle->mVelocity.y || 0.0f != particle->mVelocity.z) {
        move = particle->mVelocity * particle->mMatrix;
    } else {
        move.x = move.y = move.z = 0.0f;
    }
    move += emitter->mSpeed;
    particle->mMoved += sStep * move;
    particle->mPosition = particle->mBasePosition;
    particle->mPosition += particle->mMoved;
    ApplyOrbit(particle);

    if (sub->mFixedFlags == 0 ||
        (sub->mFixedFlags[index] & NB_EFF::FIXED_ORBIT_RADIUS) != NB_EFF::FIXED_ORBIT_RADIUS) {
        if (HasCurve(sub, index, CURVE_FLAG_ORBIT_RADIUS)) {
            particle->mOrbitRadius = CalcCurve(CURVE_ORBIT_RADIUS, index, sub, rate, particle->mRandomOrbitRadius, 0);
            particle->mOrbitRadius *= emitter->mScale;
        } else {
            particle->mOrbitRadius += sStep * (param->mOrbitRadiusAdd * emitter->mScale);
            if (sFullStep != 0) {
                particle->mOrbitRadius *= param->mOrbitRadiusScale;
            }
        }
    }

    if (sub->mFixedFlags == 0 ||
        (sub->mFixedFlags[index] & NB_EFF::FIXED_ORBIT_ROTATION) != NB_EFF::FIXED_ORBIT_ROTATION) {
        if (HasCurve(sub, index, CURVE_FLAG_ORBIT_ROTATION)) {
            int multiply = param->mOrbitMul & 1;
            particle->mOrbitRotation.x =
                CalcCurve(CURVE_ORBIT_ROTATION, index, sub, rate, particle->mRandomOrbitRotation.x, multiply);
            particle->mOrbitRotation.y = CalcCurve(CURVE_ORBIT_ROTATION + 1, index, sub, rate,
                                                   particle->mRandomOrbitRotation.y,
            multiply);
            particle->mOrbitRotation.z = CalcCurve(CURVE_ORBIT_ROTATION + 2, index, sub, rate,
                                                   particle->mRandomOrbitRotation.z,
            multiply);
        } else {
            particle->mOrbitRotation.x += sStep * param->mOrbitRotationAdd.x;
            particle->mOrbitRotation.y += sStep * param->mOrbitRotationAdd.y;
            particle->mOrbitRotation.z += sStep * param->mOrbitRotationAdd.z;
            if (sFullStep != 0) {
                particle->mOrbitRotation.x *= param->mOrbitRotationScale.x;
                particle->mOrbitRotation.y *= param->mOrbitRotationScale.y;
                particle->mOrbitRotation.z *= param->mOrbitRotationScale.z;
            }
        }
        if (param->mOrbitLock != 0) {
            particle->mOrbitRotation.y = particle->mOrbitRotationRatio[0] * particle->mOrbitRotation.x;
            particle->mOrbitRotation.z = particle->mOrbitRotationRatio[1] * particle->mOrbitRotation.x;
        }
    }

    if (sub->mFixedFlags == 0 || (sub->mFixedFlags[index] & NB_EFF::FIXED_VELOCITY) != NB_EFF::FIXED_VELOCITY) {
        if (HasCurve(sub, index, CURVE_FLAG_VELOCITY)) {
            int multiply = param->mVelocityMul & 1;
            particle->mVelocity.x =
                CalcCurve(CURVE_VELOCITY, index, sub, rate, particle->mRandomVelocity.x, multiply);
            particle->mVelocity.y =
                CalcCurve(CURVE_VELOCITY + 1, index, sub, rate, particle->mRandomVelocity.y, multiply);
            particle->mVelocity.z =
                CalcCurve(CURVE_VELOCITY + 2, index, sub, rate, particle->mRandomVelocity.z, multiply);
            particle->mVelocity *= emitter->mScale;
        } else {
            particle->mVelocity.x += sStep * (param->mVelocityAdd.x * emitter->mScale);
            particle->mVelocity.y += sStep * (param->mVelocityAdd.y * emitter->mScale);
            particle->mVelocity.z += sStep * (param->mVelocityAdd.z * emitter->mScale);
            if (sFullStep != 0) {
                particle->mVelocity.x *= param->mVelocityScale.x;
                particle->mVelocity.y *= param->mVelocityScale.y;
                particle->mVelocity.z *= param->mVelocityScale.z;
            }
        }
        if (param->mVelocityLock != 0) {
            particle->mVelocity.y = particle->mVelocityRatio[0] * particle->mVelocity.x;
            particle->mVelocity.z = particle->mVelocityRatio[1] * particle->mVelocity.x;
        }
        if (param->mGround != 0 && !HasCurve(sub, index, CURVE_FLAG_VELOCITY)) {
            // Bounces off the ground, slides and rolls over it.
            float radius = param->mGroundRadius * emitter->mScale;
            float gravity = param->mGravity * emitter->mScale;
            float bottom = sStep * particle->mVelocity.y + particle->mPosition.y - radius;
            float ground = param->mGroundHeight;
            if ((emitter->mLocator.mFlags & Locator::FLAG_GROUND) == Locator::FLAG_GROUND) {
                ground += GetTranslation(*matrix).y;
            }
            if (bottom <= ground) {
                particle->mVelocity.y *= -param->mBounce;
                if (particle->mVelocity.y < sStep * gravity) {
                    bounce = particle->mVelocity.y = 0.0f;
                    Vector3 offset = particle->mPosition - (particle->mBasePosition + particle->mMoved);
                    particle->mMoved.y = ground + (radius + bounce) - (particle->mBasePosition.y + offset.y);
                } else {
                    particle->mVelocity.y -= sStep * gravity;
                    bounce = -param->mBounce * (bottom - ground);
                }
                particle->mPosition.y = ground + (radius + bounce);
                Vector3 direction(particle->mVelocity.x, 0.0f, particle->mVelocity.z);
                // BUG: direction.y is always 0, the vector is never normalized.
                if (0.0f != direction.x && 0.0f != direction.y && 0.0f != direction.z) {
                    direction.Normalize();
                }
                if (0.0f == bounce) {
                    particle->mVelocity.x -= sStep * (direction.x * param->mFriction);
                    particle->mVelocity.z -= sStep * (direction.z * param->mFriction);
                } else {
                    particle->mVelocity.x -= direction.x * param->mFriction;
                    particle->mVelocity.z -= direction.z * param->mFriction;
                }
                if ((particle->mVelocity.x > 0.0f && direction.x < 0.0f) ||
                    (particle->mVelocity.x < 0.0f && direction.x > 0.0f)) {
                    particle->mVelocity.x = 0.0f;
                }
                if ((particle->mVelocity.z > 0.0f && direction.z < 0.0f) ||
                    (particle->mVelocity.z < 0.0f && direction.z > 0.0f)) {
                    particle->mVelocity.z = 0.0f;
                }
            } else {
                particle->mVelocity.y -= sStep * gravity;
            }
            if (0.0f != particle->mVelocity.x || 0.0f != particle->mVelocity.z) {
                Vector3 roll(sStep * particle->mVelocity.x, 0.0f, sStep * particle->mVelocity.z);
                if (0.0f != roll.x || 0.0f != roll.z) {
                    float circumference = 2.0f * radius * (float)M_PI;
                    particle->mRollAngle +=
                        param->mRollSpeed * (2.0f * (float)M_PI * (roll.GetLength() / circumference));
                    particle->mRollAxis = roll.Cross(Vector3(0.0f, -1.0f, 0.0f));
                    particle->mRollAxis.Normalize();
                }
            }
        }
    }

    if (sub->mFixedFlags == 0 || (sub->mFixedFlags[index] & NB_EFF::FIXED_SIZE) != NB_EFF::FIXED_SIZE) {
        if (HasCurve(sub, index, CURVE_FLAG_SIZE)) {
            int multiply = param->mSizeMul & 1;
            particle->mScale.x = CalcCurve(CURVE_SIZE, index, sub, rate, particle->mRandomScale.x, multiply);
            particle->mScale.y = CalcCurve(CURVE_SIZE + 1, index, sub, rate, particle->mRandomScale.y, multiply);
            particle->mScale.z = CalcCurve(CURVE_SIZE + 2, index, sub, rate, particle->mRandomScale.z, multiply);
            particle->mScale *= emitter->mScale;
        } else {
            particle->mScale.x += sStep * (param->mSizeAdd.x * emitter->mScale);
            particle->mScale.y += sStep * (param->mSizeAdd.y * emitter->mScale);
            particle->mScale.z += sStep * (param->mSizeAdd.z * emitter->mScale);
            if (sFullStep != 0) {
                particle->mScale.x *= param->mSizeScale.x;
                particle->mScale.y *= param->mSizeScale.y;
                particle->mScale.z *= param->mSizeScale.z;
            }
        }
        if (param->mSizeLock != 0) {
            particle->mScale.y = particle->mScaleRatio[0] * particle->mScale.x;
            particle->mScale.z = particle->mScaleRatio[1] * particle->mScale.x;
        }
    }

    if (sub->mFixedFlags == 0 || (sub->mFixedFlags[index] & NB_EFF::FIXED_COLOR) != NB_EFF::FIXED_COLOR) {
        int multiply = param->mColorMul & 1;
        switch (GetColorCurves(sub, index)) {
            case 0:
                particle->mColor.r += sStep * param->mColorAdd.r;
                particle->mColor.g += sStep * param->mColorAdd.g;
                particle->mColor.b += sStep * param->mColorAdd.b;
                particle->mColor.a += sStep * param->mColorAdd.a;
                if (sFullStep != 0) {
                    particle->mColor.r *= param->mColorScale.r;
                    particle->mColor.g *= param->mColorScale.g;
                    particle->mColor.b *= param->mColorScale.b;
                    particle->mColor.a *= param->mColorScale.a;
                }
                break;
            case 1:
                particle->mColor.r += sStep * param->mColorAdd.r;
                particle->mColor.g += sStep * param->mColorAdd.g;
                particle->mColor.b += sStep * param->mColorAdd.b;
                if (sFullStep != 0) {
                    particle->mColor.r *= param->mColorScale.r;
                    particle->mColor.g *= param->mColorScale.g;
                    particle->mColor.b *= param->mColorScale.b;
                }
                particle->mColor.a = CalcCurve(CURVE_ALPHA, index, sub, rate, particle->mRandomColor.a, multiply);
                break;
            case 2:
                particle->mColor.a = CalcCurve(CURVE_ALPHA, index, sub, rate, particle->mRandomColor.a, multiply);
                particle->mColor.r = CalcCurve(CURVE_COLOR, index, sub, rate, particle->mRandomColor.r, multiply);
                particle->mColor.g = CalcCurve(CURVE_COLOR + 1, index, sub, rate, particle->mRandomColor.g, multiply);
                particle->mColor.b = CalcCurve(CURVE_COLOR + 2, index, sub, rate, particle->mRandomColor.b, multiply);
                break;
        }
        if (param->mColorLock != 0) {
            particle->mColor.g = particle->mColorRatio[0] * particle->mColor.r;
            particle->mColor.b = particle->mColorRatio[1] * particle->mColor.r;
        }
        if ((param->mFlags & EffectParam::FLAG_NO_CLAMP) == 0) {
            ClampColor(particle->mColor);
        }
    }

    if (HasCurve(sub, index, CURVE_FLAG_TEXTURE_TRANS)) {
        particle->mTextureTransU = CalcCurve(CURVE_TEXTURE_TRANS, index, sub, rate, 0.0f, 0);
        particle->mTextureTransV = CalcCurve(CURVE_TEXTURE_TRANS + 1, index, sub, rate, 0.0f, 0);
    }
    if ((param->mFlags & EffectParam::FLAG_TRAIL) != 0) {
        particle->mPoint.Set(particle->mPosition, particle->mRotation.x, particle->mScale.x);
    }
    if ((param->mFlags & EffectParam::FLAG_DIRECTION) != 0 && particle->mPosition != *oldPosition) {
        particle->mDirection = particle->mPosition - *oldPosition;
        particle->mDirection.Normalize();
    }
    return 0;
}

// 0x802328DC
void SetSkipSteps(int steps) {
    sSkipSteps = sSkipStepsBase + steps;
}

// 0x802328EC: lets an effect run ahead.
void NB_EFF_DIRECTOR::SkipSteps(NB_EMIT* emitter, int num) {
    if (emitter == 0 || (emitter->mFlags & NB_EMIT::FLAG_STOPPED) == NB_EMIT::FLAG_STOPPED || emitter->mDelete != 0) {
        return;
    }
    for (int i = 0; i < num; i++) {
        Vector3 position = emitter->mPosition;
        CalcLocatorMatrix(&emitter->mLocator, &emitter->mMatrix, &sMatrix, &emitter->mPosition,
                          emitter->mParam->mFlags);
        position = position - emitter->mPosition;  // not used
        Emit(emitter, emitter->mParam, &sMatrix);
        UpdateParticles(emitter, static_cast<NB_PTCL*>(emitter->mParticles), &sMatrix);
        if ((emitter->mEmitState & 0x7F) == 0 && emitter->mParticles == 0) {
            NB_EMIT::Kill(emitter);
            return;
        }
        emitter->mTime += sStep;
        if (emitter->mTime >= emitter->mLocator.mLife && emitter->mLocator.mLife >= 0) {
            emitter->mLocator.mType = Locator::TYPE_NONE;
            emitter->mMatrix = sMatrix;
            emitter->mLocator.mLife = -1;
        }
    }
}

// 0x80232AC4
void SetFile(const EffFile* file) {
    sFile = file;
}

// 0x80232ACC
void NB_EFF_DIRECTOR::StopFile(const EffFile* file) {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mFile == file) {
            NB_EMIT::Kill(emitter);
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        if (mLights[i].mFile == file) {
            mLights[i].Clear();
        }
    }
}

// 0x80232B7C
void nbEffGroup(const void* key, int group) {
    sKey = key;
    sGroup = group;
}

// 0x80232B88
const void* GetKey() {
    return sKey;
}

// 0x80232B90
int GetGroup() {
    return sGroup;
}

// 0x80232B98
int NB_EFF_DIRECTOR::GroupCheck(const void* key, int group) const {
    if (group == -1) {
        return 0;
    }
    for (const NB_EMIT* emitter = GetFirstEmitter(); emitter != 0;
         emitter = static_cast<const NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            return 1;
        }
    }
    return 0;
}

// 0x80232BEC
int NB_EFF_DIRECTOR::SkipGroup(const void* key, int group, int num) {
    if (group == -1) {
        return 0;
    }
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            SkipSteps(emitter, num);
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (IsGroup(light, key, group)) {
            light->mTime += num;
        }
    }
    return 1;
}

// 0x80232D04: ends the effects of a group, at once or after the particles that exist. Returns their number.
int NB_EFF_DIRECTOR::GroupClear(const void* key, int group, int stop) {
    int count = 0;
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            if (stop == 0) {
                NB_EMIT::Kill(emitter);
            } else {
                emitter->mEmitState &= 0x80;
            }
            count++;
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mKey == key && (group == light->mGroup || group == GROUP_ANY)) {
            if (stop == 0) {
                light->Clear();
            } else {
                light->Stop();
            }
            count++;
        }
    }
    return count;
}

// 0x80232E48: ends all effects.
void NB_EFF_DIRECTOR::KillAll() {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        NB_EMIT::Kill(emitter);
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        mLights[i].Clear();
    }
}

// 0x80232ED4
void NB_EFF_DIRECTOR::KillKind(int kind) {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mKind == kind) {
            NB_EMIT::Kill(emitter);
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        if (kind == mLights[i].mKind) {
            mLights[i].Clear();
        }
    }
}

// 0x80232F84
void NB_EFF_DIRECTOR::StepKind(int kind) {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mKind == kind) {
            SkipSteps(emitter, 1);
        }
        emitter = next;
    }
}

// 0x80232FF4: sets flags.
int NB_EFF_DIRECTOR::GroupSetFlag(const void* key, int group, unsigned int flags) {
    if (group == -1) {
        return 0;
    }
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            emitter->mFlags |= flags;
        }
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mKey == key && (group == light->mGroup || group == GROUP_ANY)) {
            light->mFlags |= flags;
        }
    }
    return 1;
}

// 0x802330A4: clears flags.
int NB_EFF_DIRECTOR::GroupClrFlag(const void* key, int group, unsigned int flags) {
    if (group == -1) {
        return 0;
    }
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            emitter->mFlags &= ~flags;
        }
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mKey == key && (group == light->mGroup || group == GROUP_ANY)) {
            light->mFlags &= ~flags;
        }
    }
    return 1;
}

// 0x80233158
void NB_EFF_DIRECTOR::GroupSetColor(const void* key, int group, const Color& color) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            emitter->mColor = color;
        }
    }
}

// 0x802331B0
void NB_EFF_DIRECTOR::GroupSetSpeed(const void* key, int group, const Vector3& speed) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            emitter->mSpeed = speed;
        }
    }
    EffLightData* light;
    for (int i = 0; i < mLightNum; i++) {
        light = &mLights[i];
        if (IsGroup(light, key, group)) {
            light->mSpeed = speed;
        }
    }
}

// 0x80233260
void NB_EFF_DIRECTOR::GroupSetStepScale(const void* key, int group, float scale) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mKey == key && (emitter->mGroup == group || group == GROUP_ANY)) {
            emitter->mStepScale = scale;
        }
    }
}

// 0x8023329C: value of a curve at a time, with a constant added to it or multiplied by it.
float CalcCurve(int kind, int index, const NB_EFF* sub, float time, float value, int multiply) {
    float result = 0.0f;
    const EffectCurveKey* keys = sub->mCurves[index].mCurves[kind].mKeys;
    unsigned int num = sub->mCurves[index].mCurves[kind].mNum;
    for (unsigned int i = 0; i < num - 1; i++) {
        const EffectCurveKey& from = keys[i];
        const EffectCurveKey& to = keys[i + 1];
        if (time >= from.mTime && time <= to.mTime) {
            float ratio = (time - from.mTime) / (to.mTime - from.mTime);
            result = ratio * (to.mValue - from.mValue) + from.mValue;
            break;
        }
    }
    if (multiply) {
        result *= value;
    } else {
        result += value;
    }
    return result;
}

// 0x80233348: first position of a particle
void CalcStartPosition(Vector3* position, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    if (HasCurve(sub, index, CURVE_FLAG_POSITION)) {
        position->x = CalcCurve(CURVE_POSITION, index, sub, 0.0f, 0.0f, 0);
        position->y = CalcCurve(CURVE_POSITION + 1, index, sub, 0.0f, 0.0f, 0);
        position->z = CalcCurve(CURVE_POSITION + 2, index, sub, 0.0f, 0.0f, 0);
    } else {
        position->x = param->mPosition.x;
        position->y = param->mPosition.y;
        position->z = param->mPosition.z;
    }
    if (param->mPositionLock == 2) {
        if (position->x) {
            particle->mPositionRatio[0] = position->y / position->x;
            particle->mPositionRatio[1] = position->z / position->x;
        } else {
            particle->mPositionRatio[0] = 0.0f;
            particle->mPositionRatio[1] = 0.0f;
        }
    } else {
        particle->mPositionRatio[0] = 1.0f;
        particle->mPositionRatio[1] = 1.0f;
    }
    if ((param->mPositionMul & 1) != 0) {
        position->x *= particle->mRandomPosition.x;
        position->y *= particle->mRandomPosition.y;
        position->z *= particle->mRandomPosition.z;
    } else {
        position->x += particle->mRandomPosition.x;
        position->y += particle->mRandomPosition.y;
        position->z += particle->mRandomPosition.z;
    }
}

// 0x802334E0: first rotation
void CalcStartRotation(Vector3* rotation, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    if (HasCurve(sub, index, CURVE_FLAG_ROTATION)) {
        rotation->x = CalcCurve(CURVE_ROTATION, index, sub, 0.0f, 0.0f, 0);
        rotation->y = CalcCurve(CURVE_ROTATION + 1, index, sub, 0.0f, 0.0f, 0);
        rotation->z = CalcCurve(CURVE_ROTATION + 2, index, sub, 0.0f, 0.0f, 0);
    } else {
        rotation->x = param->mRotation.x;
        rotation->y = param->mRotation.y;
        rotation->z = param->mRotation.z;
    }
    if (param->mRotationLock == 2) {
        if (rotation->x) {
            particle->mRotationRatio[0] = rotation->y / rotation->x;
            particle->mRotationRatio[1] = rotation->z / rotation->x;
        } else {
            particle->mRotationRatio[0] = 0.0f;
            particle->mRotationRatio[1] = 0.0f;
        }
    } else {
        particle->mRotationRatio[0] = 1.0f;
        particle->mRotationRatio[1] = 1.0f;
    }
    if ((param->mRotationMul & 1) != 0) {
        rotation->x *= particle->mRandomRotation.x;
        rotation->y *= particle->mRandomRotation.y;
        rotation->z *= particle->mRandomRotation.z;
    } else {
        rotation->x += particle->mRandomRotation.x;
        rotation->y += particle->mRandomRotation.y;
        rotation->z += particle->mRandomRotation.z;
    }
}

// 0x80233678: first size
void CalcStartSize(Vector3* size, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    if (HasCurve(sub, index, CURVE_FLAG_SIZE)) {
        size->x = CalcCurve(CURVE_SIZE, index, sub, 0.0f, 0.0f, 0);
        size->y = CalcCurve(CURVE_SIZE + 1, index, sub, 0.0f, 0.0f, 0);
        size->z = CalcCurve(CURVE_SIZE + 2, index, sub, 0.0f, 0.0f, 0);
    } else {
        size->x = param->mSize.x;
        size->y = param->mSize.y;
        size->z = param->mSize.z;
    }
    if (param->mSizeLock == 2) {
        if (size->x) {
            particle->mScaleRatio[0] = size->y / size->x;
            particle->mScaleRatio[1] = size->z / size->x;
        } else {
            particle->mScaleRatio[0] = 0.0f;
            particle->mScaleRatio[1] = 0.0f;
        }
    } else {
        particle->mScaleRatio[0] = 1.0f;
        particle->mScaleRatio[1] = 1.0f;
    }
    if ((param->mSizeMul & 1) != 0) {
        size->x *= particle->mRandomScale.x;
        size->y *= particle->mRandomScale.y;
        size->z *= particle->mRandomScale.z;
    } else {
        size->x += particle->mRandomScale.x;
        size->y += particle->mRandomScale.y;
        size->z += particle->mRandomScale.z;
    }
}

// 0x80233810: first value of NB_PTCL::mOrbitRotation
void CalcStartOrbitRotation(Vector3* value, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    if (HasCurve(sub, index, CURVE_FLAG_ORBIT_ROTATION)) {
        value->x = CalcCurve(CURVE_ORBIT_ROTATION, index, sub, 0.0f, 0.0f, 0);
        value->y = CalcCurve(CURVE_ORBIT_ROTATION + 1, index, sub, 0.0f, 0.0f, 0);
        value->z = CalcCurve(CURVE_ORBIT_ROTATION + 2, index, sub, 0.0f, 0.0f, 0);
    } else {
        value->x = param->mOrbitRotation.x;
        value->y = param->mOrbitRotation.y;
        value->z = param->mOrbitRotation.z;
    }
    if (param->mOrbitLock == 2) {
        if (value->x) {
            particle->mOrbitRotationRatio[0] = value->y / value->x;
            particle->mOrbitRotationRatio[1] = value->z / value->x;
        } else {
            particle->mOrbitRotationRatio[0] = 0.0f;
            particle->mOrbitRotationRatio[1] = 0.0f;
        }
    } else {
        particle->mOrbitRotationRatio[0] = 1.0f;
        particle->mOrbitRotationRatio[1] = 1.0f;
    }
    if ((param->mOrbitMul & 1) != 0) {
        value->x *= particle->mRandomOrbitRotation.x;
        value->y *= particle->mRandomOrbitRotation.y;
        value->z *= particle->mRandomOrbitRotation.z;
    } else {
        value->x += particle->mRandomOrbitRotation.x;
        value->y += particle->mRandomOrbitRotation.y;
        value->z += particle->mRandomOrbitRotation.z;
    }
}

// 0x802339A8: first velocity
void CalcStartVelocity(Vector3* velocity, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    if (HasCurve(sub, index, CURVE_FLAG_VELOCITY)) {
        velocity->x = CalcCurve(CURVE_VELOCITY, index, sub, 0.0f, 0.0f, 0);
        velocity->y = CalcCurve(CURVE_VELOCITY + 1, index, sub, 0.0f, 0.0f, 0);
        velocity->z = CalcCurve(CURVE_VELOCITY + 2, index, sub, 0.0f, 0.0f, 0);
    } else {
        velocity->x = param->mVelocity.x;
        velocity->y = param->mVelocity.y;
        velocity->z = param->mVelocity.z;
    }
    if (param->mVelocityLock == 2) {
        if (velocity->x) {
            particle->mVelocityRatio[0] = velocity->y / velocity->x;
            particle->mVelocityRatio[1] = velocity->z / velocity->x;
        } else {
            particle->mVelocityRatio[0] = 0.0f;
            particle->mVelocityRatio[1] = 0.0f;
        }
    } else {
        particle->mVelocityRatio[0] = 1.0f;
        particle->mVelocityRatio[1] = 1.0f;
    }
    if ((param->mVelocityMul & 1) != 0) {
        velocity->x *= particle->mRandomVelocity.x;
        velocity->y *= particle->mRandomVelocity.y;
        velocity->z *= particle->mRandomVelocity.z;
    } else {
        velocity->x += particle->mRandomVelocity.x;
        velocity->y += particle->mRandomVelocity.y;
        velocity->z += particle->mRandomVelocity.z;
    }
}

// 0x80233B40: first color
void CalcStartColor(Color* color, NB_PTCL* particle, int index, const NB_EMIT* emitter) {
    const NB_EFF* sub = emitter->mSub;
    const EffectParam* param = emitter->mParam;
    switch (GetColorCurves(sub, index)) {
        case 0:
            color->r = param->mColor.r;
            color->g = param->mColor.g;
            color->b = param->mColor.b;
            color->a = param->mColor.a;
            break;
        case 1:
            color->a = CalcCurve(CURVE_ALPHA, index, sub, 0.0f, 0.0f, 0);
            color->r = param->mColor.r;
            color->g = param->mColor.g;
            color->b = param->mColor.b;
            break;
        case 2:
            color->r = CalcCurve(CURVE_COLOR, index, sub, 0.0f, 0.0f, 0);
            color->g = CalcCurve(CURVE_COLOR + 1, index, sub, 0.0f, 0.0f, 0);
            color->b = CalcCurve(CURVE_COLOR + 2, index, sub, 0.0f, 0.0f, 0);
            color->a = CalcCurve(CURVE_ALPHA, index, sub, 0.0f, 0.0f, 0);
            break;
    }
    if (param->mColorLock == 2) {
        if (color->r) {
            particle->mColorRatio[0] = color->g / color->r;
            particle->mColorRatio[1] = color->b / color->r;
        } else {
            particle->mColorRatio[0] = 0.0f;
            particle->mColorRatio[1] = 0.0f;
        }
    } else {
        particle->mColorRatio[0] = 1.0f;
        particle->mColorRatio[1] = 1.0f;
    }
    if ((param->mColorMul & 1) != 0) {
        color->r *= particle->mRandomColor.r;
        color->g *= particle->mRandomColor.g;
        color->b *= particle->mRandomColor.b;
        color->a *= particle->mRandomColor.a;
    } else {
        color->r += particle->mRandomColor.r;
        color->g += particle->mRandomColor.g;
        color->b += particle->mRandomColor.b;
        color->a += particle->mRandomColor.a;
    }
}

// 0x80233D74: rolls the random part of all values. It is around 1 where it is a factor.
void InitRandom(NB_PTCL* particle, const EffectParam* param) {
    float base = (param->mVelocityMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomVelocity.x = base + Random(param->mVelocityRandom.x);
    particle->mRandomVelocity.y = base + Random(param->mVelocityRandom.y);
    particle->mRandomVelocity.z = base + Random(param->mVelocityRandom.z);
    base = (param->mSizeMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomScale.x = base + Random(param->mSizeRandom.x);
    particle->mRandomScale.y = base + Random(param->mSizeRandom.y);
    particle->mRandomScale.z = base + Random(param->mSizeRandom.z);
    base = (param->mColorMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomColor.a = base + Random(param->mColorRandom.a);
    particle->mRandomColor.r = base + Random(param->mColorRandom.r);
    particle->mRandomColor.g = base + Random(param->mColorRandom.g);
    particle->mRandomColor.b = base + Random(param->mColorRandom.b);
    base = (param->mPositionMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomPosition.x = base + Random(param->mPositionRandom.x);
    particle->mRandomPosition.y = base + Random(param->mPositionRandom.y);
    particle->mRandomPosition.z = base + Random(param->mPositionRandom.z);
    base = (param->mRotationMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomRotation.x = base + Random(param->mRotationRandom.x);
    particle->mRandomRotation.y = base + Random(param->mRotationRandom.y);
    particle->mRandomRotation.z = base + Random(param->mRotationRandom.z);
    base = 0.0f;
    particle->mRandomOrbitRadius = base + Random(param->mOrbitRadiusRandom);
    base = (param->mOrbitMul & 1) != 0 ? 1.0f : 0.0f;
    particle->mRandomOrbitRotation.x = base + Random(param->mOrbitRotationRandom.x);
    particle->mRandomOrbitRotation.y = base + Random(param->mOrbitRotationRandom.y);
    particle->mRandomOrbitRotation.z = base + Random(param->mOrbitRotationRandom.z);
}

// 0x802346AC
void SetEffectId(unsigned int id) {
    sCurrentInfoId = id;
}

// 0x802346B4
unsigned int GetEffectId() {
    return sCurrentInfoId;
}

// 0x802346BC: is there an effect with the given upper half of NB_EMIT::mInfoId.
int NB_EFF_DIRECTOR::HasEffect(unsigned int id) const {
    for (const NB_EMIT* emitter = GetFirstEmitter(); emitter != 0;
         emitter = static_cast<const NB_EMIT*>(emitter->mNext)) {
        if ((emitter->mInfoId & 0xFFFF0000) == id) {
            return 1;
        }
    }
    return 0;
}

// 0x802346F0
void NB_EFF_DIRECTOR::SetFlagsById(unsigned int id, unsigned int flags) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mInfoId == id) {
            emitter->mFlags |= flags;
        }
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mInfoId == id) {
            light->mFlags |= flags;
        }
    }
}

// 0x80234764
void NB_EFF_DIRECTOR::SetSpeedById(unsigned int id, const Vector3& speed) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mInfoId == id) {
            emitter->mSpeed = speed;
        }
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mInfoId == id) {
            light->mSpeed = speed;
        }
    }
}

// 0x802347DC
void NB_EFF_DIRECTOR::StopById(unsigned int id, int stop) {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mInfoId == id) {
            if (stop == 0) {
                NB_EMIT::Kill(emitter);
            } else {
                emitter->mEmitState &= 0x80;
            }
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mInfoId == id) {
            if (stop == 0) {
                light->Clear();
            } else {
                light->Stop();
            }
        }
    }
}

// 0x802348E4
void NB_EFF_DIRECTOR::SetFlagsByNumber(unsigned int id, unsigned int flags) {
    for (NB_EMIT* emitter = GetFirstEmitter(); emitter != 0; emitter = static_cast<NB_EMIT*>(emitter->mNext)) {
        if (emitter->mId == id) {
            emitter->mFlags |= flags;
        }
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mId == id) {
            light->mFlags |= flags;
        }
    }
}

// 0x80234958
void NB_EFF_DIRECTOR::StopByNumber(unsigned int id, int stop) {
    NB_EMIT* emitter = GetFirstEmitter();
    while (emitter != 0) {
        NB_EMIT* next = static_cast<NB_EMIT*>(emitter->mNext);
        if (emitter->mId == id) {
            if (stop == 0) {
                NB_EMIT::Kill(emitter);
            } else {
                emitter->mEmitState &= 0x80;
            }
        }
        emitter = next;
    }
    for (int i = 0; i < mLightNum; i++) {
        EffLightData* light = &mLights[i];
        if (light->mId == id) {
            if (stop == 0) {
                light->Clear();
            } else {
                light->Stop();
            }
        }
    }
}

}  // namespace eff
}  // namespace atn
