#pragma once
#ifndef ATN_EFFSYSTEM_H
#define ATN_EFFSYSTEM_H

#include "MemoryTag.h"
#include "atn/Color.h"
#include "atn/DynamicBitArray.h"
#include "atn/LoadEffect.h"
#include "atn/Matrix3x4.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"

#include <std/vector.h>

namespace atn {

class EffFile;
class ModelBase;
class Scene;
class Texture;

// The namespace and these names are in LastWorld_tools.rso: NB_EFF_DIRECTOR, NB_LINK, NB_PTCL, EffTraceInfo (kept in a
// SimpleArray) and EffTraceInfoAllocator. The layouts below leave one candidate for each. NB_EMIT and EffLightData are
// there as the first and the last pointer of NB_EFF_DIRECTOR. All other names of types are descriptive.
namespace eff {

// Group that stands for all groups of a key. The name is descriptive.
enum { GROUP_ANY = -2 };

// Link at the start of everything that is kept in the lists of the system (0x8023793C, 0x80237C88).
struct NB_LINK {
    NB_LINK() : mPrev(0), mNext(0) {}

    NB_LINK* mPrev;  // +0x00
    NB_LINK* mNext;  // +0x04
};

// Source of a locator of type 3; the name of the class is descriptive.
struct LocatorNode {
    unsigned char mUnk00[8];  // +0x00: never used
    Matrix3x4 mMatrix;        // +0x08, 0x8022CCE4
};

// What an effect is attached to. sizeof 0x10, copied as a whole at 0x802383D8.
struct Locator {
    // Bits of mFlags. Names descriptive.
    enum {
        FLAG_POSITION_ONLY = 1,
        FLAG_GROUND = 2          // EffectParam::mGroundHeight begins at the height of the locator
    };
    enum Type {
        TYPE_NONE = 0,
        TYPE_CAMERA = 1,
        TYPE_NODE = 3,  // a LocatorNode
        TYPE_KEEP = 4,           // leaves the matrix as it is
        TYPE_MATRIX = 5,
        TYPE_POSITION = 6
    };

    Locator() : mType(TYPE_NONE), mSource(0), mFlags(0), mLife(-1) {}
    Locator(unsigned int type, const void* source, unsigned int flags, int life)
        : mType(type), mSource(source), mFlags(flags), mLife(life) {}

    unsigned int mType;   // +0x00
    const void* mSource;  // +0x04: a matrix, a position or an object, see mType
    unsigned int mFlags;  // +0x08: FLAG_POSITION_ONLY and FLAG_GROUND
    int mLife;            // +0x0C: frames until the locator is dropped, negative for no limit
};

// One point of the trail behind a particle, sizeof 0x14, constructor 0x8022BE8C.
struct EffTraceInfo {
    EffTraceInfo() : mPosition(0.0f, 0.0f, 0.0f), mAngle(0.0f), mSize(1.0f) {}

    void Set(const Vector3& position, float angle, float size) {
        mPosition = position;
        mAngle = angle;
        mSize = size;
    }

    Vector3 mPosition;  // +0x00
    float mAngle;       // +0x0C
    float mSize;        // +0x10
};

// Ring buffer over a piece of the EffTraceInfoAllocator, sizeof 0x10.
struct Trail {
    Trail() : mPoints(0), mCount(0), mStart(0), mCapacity(0) {}

    void Init(EffTraceInfo* points, unsigned int capacity) {
        mPoints = points;
        mCapacity = capacity;
        mStart = 0;
        mCount = 0;
    }
    unsigned int GetCount() const { return mCount; }
    void PopFront() {
        mStart = (mStart + 1) % mCapacity;
        mCount = mCount - 1 > 0 ? mCount - 1 : 0;
    }
    void PushBack(const EffTraceInfo& point) {
        if (mCount == mCapacity) {
            PopFront();
        }
        mPoints[(mStart + mCount) % mCapacity] = point;
        mCount++;
    }
    const EffTraceInfo& operator[](unsigned int index) const { return mPoints[(index + mStart) % mCapacity]; }

    EffTraceInfo* mPoints;     // +0x00
    unsigned int mCount;     // +0x04
    unsigned int mStart;     // +0x08
    unsigned int mCapacity;  // +0x0C
};

// The points of all trails, cut into pieces of equal length. sizeof 0x1C.
class EffTraceInfoAllocator {
public:
    EffTraceInfoAllocator() : mLength(0), mNum(0) {}  // inlined in EffectManager::EffectManager

    void Create(unsigned int length, unsigned int num) {
        if (mLength == length && num == mNum) {
            return;
        }
        mLength = length;
        mNum = num;
        mPoints.Create(length * num, MEMORY_TAG_7, "");
        mUsed.Resize(num);
    }
    bool IsUsed(unsigned int i) const { return mUsed.Test(i); }
    void SetUsed(unsigned int i) { mUsed.Set(i); }
    EffTraceInfo* Alloc() {
        for (unsigned int i = 0; i < mNum; i++) {
            if (!IsUsed(i)) {
                SetUsed(i);
                return mPoints.GetData() + i * mLength;
            }
        }
        return 0;
    }
    void Free(EffTraceInfo* points) {
        unsigned int index = (points - mPoints.GetData()) / mLength;
        mUsed.Reset(index);
    }

    unsigned int mLength;              // +0x00: points in a piece
    unsigned int mNum;                 // +0x04: pieces
    SimpleArray<EffTraceInfo> mPoints;   // +0x08
    DynamicBitArray<unsigned long> mUsed;  // +0x10: one bit for each piece
};

// sizeof 0x1B8, constructor 0x8022BE1C. The address behind a member names one access.
// Member names without a source in their comment are descriptive.
struct NB_PTCL : NB_LINK {
    enum Flag {
        FLAG_READY = 2,  // can be drawn, set by RemoveEndedAndCount
        FLAG_DEAD = 4,
        FLAG_MOVED = 8   // has a new position, which goes into the trail
    };

    NB_PTCL()
        : mTexture(0), mTexture2(0), mDrawFlags(0), mLife(0.0f), mTime(0.0f), mEntry(0), mStartTexFrame(0),
          mTexFrame(0), mTexRect(0.0f, 0.0f, 0.0f, 0.0f), mFlags(0) {}

    union {                     // +0x008: see EffectEntry::mKind
        ModelBase* mModel;
        Texture* mTexture;
    };
    Texture* mTexture2;         // +0x00C: second texture
    unsigned int mDrawFlags;    // +0x010: flags for drawing (0x80230D20)
    float mLife;                // +0x014: frames
    float mTime;                // +0x018: frames since it was made
    const EffectEntry* mEntry;  // +0x01C
    int mStartTexFrame;         // +0x020: random first frame of the texture animation (0x80230848)
    int mTexFrame;              // +0x024: frame of the texture animation
    Vector4 mTexRect;           // +0x028
    Matrix3x4 mMatrix;          // +0x038: the locator without its translation
    Vector3 mStartOffset;       // +0x068: start position relative to the locator
    Vector3 mBasePosition;      // +0x074: position without mMoved
    Vector3 mPosition;          // +0x080
    Vector3 mMoved;             // +0x08C: way covered so far
    Vector3 mVelocity;          // +0x098
    Vector3 mRotation;          // +0x0A4
    Vector3 mScale;             // +0x0B0
    Color mColor;               // +0x0BC
    float mOrbitRadius;         // +0x0CC: distance from the center of the rotation mOrbitRotation
    Vector3 mOrbitRotation;     // +0x0D0
    float mTextureTransU;       // +0x0DC: curve 10, given to AddModel together with the next one
    float mTextureTransV;       // +0x0E0: curve 11
    Vector3 mRandomScale;       // +0x0E4
    Color mRandomColor;         // +0x0F0
    Vector3 mRandomVelocity;    // +0x100
    unsigned char mUnk10C[8];   // +0x10C: never used
    Vector3 mRandomPosition;    // +0x114
    Vector3 mRandomRotation;    // +0x120
    float mRandomOrbitRadius;   // +0x12C
    Vector3 mRandomOrbitRotation;  // +0x130
    float mPositionRatio[2];    // +0x13C: y / x and z / x of the first value
    float mRotationRatio[2];    // +0x144
    float mScaleRatio[2];       // +0x14C
    float mVelocityRatio[2];    // +0x154
    float mColorRatio[2];       // +0x15C
    unsigned char mUnk164[8];   // +0x164: never used
    float mOrbitRotationRatio[2];  // +0x16C
    Vector3 mDirection;         // +0x174: normalized way of the last frame
    float mRollAngle;           // +0x180: turned while it rolls over the ground
    Vector3 mRollAxis;          // +0x184
    unsigned int mFlags;        // +0x190
    EffTraceInfo mPoint;          // +0x194: newest point of the trail
    Trail mTrail;               // +0x1A8
};

class NB_EFF_DIRECTOR;

// One running element of an effect file, sizeof 0xE0, constructor 0x8022BDB4.
// Member names without a source in their comment are descriptive.
struct NB_EMIT : NB_LINK {
    // Values of mKind, what started the effect, also of NB_EFF_DIRECTOR::mKind, EffLightData::mKind and
    // EffectManager::SetKind. Names descriptive, from the classes that set them.
    enum {
        KIND_NONE = 0,
        KIND_GIMMICK = 1,
        KIND_CHARA = 2,
        KIND_BULLET = 3,
        KIND_EVENT = 4,
        KIND_SKILL = 5,    // also the lines of the hate
        KIND_CAMP = 6
    };
    enum Flag {
        FLAG_STOPPED = 2,
        FLAG_HIDDEN = 4,
        FLAG_REFLECT = 8,          // also drawn for the reflections
        FLAG_REFLECT_ONLY = 0x10,  // not drawn for the other layers
        FLAG_FADE_NEAR = 0x20,     // sets DRAW_FADE_NEAR
        FLAG_THIN_OUT = 0x40,      // may lose every third particle
        FLAG_STOP_UNSEEN = 0x80,   // stopped while FLAG_SEEN is not set
        FLAG_FADE_FAR = 0x100,     // sets DRAW_FADE_FAR
        FLAG_SEEN = 0x4000,        // set by drawing
        FLAG_READY = 0x8000        // can be drawn, set by RemoveEndedAndCount
    };

    NB_EMIT()
        : mFlags(0), mEmitState(0), mDelete(0), mTime(0.0f), mFile(0), mKey(0), mGroup(0), mId(0), mKind(KIND_NONE),
          mSub(0), mParam(0), mParticles(0), mNextRadius(0.0f), mRadius(0.0f), mStepScale(1.0f) {}

    // Removes it with the next 0x8022C3F0.
    static void Kill(NB_EMIT* emitter) {
        if (emitter != 0) {
            emitter->mDelete = 1;
        }
    }

    Locator mLocator;           // +0x08
    unsigned short mFlags;      // +0x18
    unsigned char mEmitState;   // +0x1A: bits 0 to 6 while it still makes particles
    unsigned char mDelete;      // +0x1B
    float mTime;                // +0x1C: frames
    const EffFile* mFile;       // +0x20: PlayEx and the destructor of EffFile pass it on (0x80232AC4, 0x80232ACC)
    const void* mKey;           // +0x24: who started the effect, set by eff::nbEffGroup
    int mGroup;                 // +0x28
    unsigned int mInfoId;       // +0x2C: set by eff::SetEffectId
    unsigned int mId;           // +0x30: number of the effect
    int mKind;                  // +0x34: what started the effect, KIND_
    int mDrawGroup;             // +0x38: drawn only with this group, see NB_EFF_DIRECTOR::mDrawGroup
    Matrix3x4 mMatrix;          // +0x3C
    Matrix3x4 mStartMatrix;     // +0x6C
    Vector3 mPosition;          // +0x9C: in the world
    float mScale;               // +0xA8
    Color mColor;               // +0xAC
    const NB_EFF* mSub;         // +0xBC
    const EffectParam* mParam;  // +0xC0
    NB_LINK* mParticles;       // +0xC4
    float mNextRadius;          // +0xC8: radius around mPosition that is being computed
    float mRadius;              // +0xCC: radius of the last frame
    Vector3 mSpeed;             // +0xD0: added to the position every frame
    float mStepScale;           // +0xDC
};

// Running light of an effect, sizeof 0x94, constructor 0x80238148. Start never starts one. The name is in
// LastWorld_tools.rso, whose debug symbols have it in NB_EFF_DIRECTOR between NB_PTCL and EffTraceInfoAllocator: the
// type of mLights. It fits what a file has for one of them: a place, a size and a color, which can be negative.
// Member names without a source in their comment are descriptive.
struct EffLightData {
    EffLightData();  // 0x80238148
    ~EffLightData();  // 0x802381D8, empty

    int Start(NB_EFF_DIRECTOR* director, const NB_EMIT* emitter, int index);  // 0x802383D8, name descriptive
    void Clear();                                                      // 0x80238560, name descriptive: removes it
    void Update(float step);                                           // 0x80238218, name descriptive: advances it
    // 0x80238588, name descriptive: brings the values into the world
    void CalcWorldValues(Vector3* position, float* scale, Color* color);

    // The name is descriptive.
    void SetKey(const void* key, int group) {
        mKey = key;
        mGroup = group;
    }

    // Fades it out. The name is descriptive.
    void Stop() {
        mIsStopping = 1;
        mFadeType = 0;
        mFadeSpeed = 0.1f;
        mFade = 0.0f;
    }

    const NB_EFF* mSub;       // +0x00: 0 while it is not used
    const NB_EFF* mEmitterSub;     // +0x04, mSub of the emitter
    unsigned int mId;         // +0x08: number of the effect
    int mIndex;               // +0x0C
    float mTime;              // +0x10
    unsigned char mIsStopping;  // +0x14
    int mFadeType;            // +0x18
    float mFadeSpeed;         // +0x1C
    float mFade;              // +0x20
    const EffFile* mFile;     // +0x24
    const void* mKey;         // +0x28
    int mGroup;               // +0x2C
    unsigned int mInfoId;     // +0x30: like NB_EMIT::mInfoId
    unsigned int mFlags;      // +0x34
    Locator mLocator;         // +0x38
    Matrix3x4 mMatrix;        // +0x48
    Vector3 mSpeed;           // +0x78
    float mScale;             // +0x84
    NB_EFF_DIRECTOR* mDirector;  // +0x88
    unsigned char mIsPaused;  // +0x8C: Update stops before the time goes on; only cleared
    int mKind;                // +0x90: like NB_EMIT::mKind
};

// All running effects. It is the part of EffectManager at +0x4C and is set up by its constructor (0x80239828).
// Member names without a source in their comment are descriptive.
class NB_EFF_DIRECTOR {
public:
    NB_EFF_DIRECTOR()  // inlined in EffectManager::EffectManager
        : mEmitterNum(0), mEmitters(0), mFreeEmitters(0), mUsedEmitters(0), mParticleNum(0), mParticles(0),
          mFreeParticles(0), mUsedParticles(0), mLightNum(0), mLights(0), mUnk28(0), mTime(0.0f), mUsedEmitterNum(0),
          mUsedParticleNum(0), mUnk54(0), mTrailNum(0), mVertexNum(0), mModelNum(0), mUsedLayers(0), mStepCount(0),
          mKind(eff::NB_EMIT::KIND_NONE), mDrawGroup(0), mBusy(0), mFadeNear(0), mFadeFar(0) {}

    // Bits of mUsedLayers. Names from the layers of RenderManager in which the elements are drawn (see
    // eff::NB_EFF_DIRECTOR::DrawParticles).
    enum { USED_LAYER_3D_OBJECT = 1, USED_LAYER_2D_OBJECT = 2, USED_LAYER_DEBUG = 4, USED_LAYER_REFLECT = 8 };

    void Create(int emitterNum, int particleNum, int lightNum);     // 0x8022B850, name descriptive: creates the lists
    void CreateTrails(unsigned int num);                            // 0x8022BEAC, name descriptive: number of trails
    void Destroy();                                                 // 0x8022C2A0, name descriptive: frees everything
    void Update(float step);                                        // 0x8022D078, name descriptive: advances everything
    void DrawParticles(int drawGroup);                              // 0x8022D478, name descriptive
    // 0x8022DA70, name descriptive
    NB_PTCL* CreateParticle(const NB_EFF* sub, NB_EMIT* emitter, const EffectParam* param, float share);
    // 0x8022FAC4, name descriptive: starts element index of an effect, all of them if it is negative.
    int Play(const NB_EFF* sub, int index, unsigned int type, const void* source, const Vector3* position,
             const Vector3* rotation, float scale, const Color* color, unsigned int flags, int life);
    // 0x80230034, name descriptive: fewer particles far away from the camera.
    void ReduceByDistance(const NB_EMIT* emitter, const EffectParam* param, const Matrix3x4* matrix, int* time,
                          int* interval, int* num);
    void Emit(NB_EMIT* emitter, const EffectParam* param, const Matrix3x4* matrix);  // 0x802301EC, name descriptive
    void SkipSteps(NB_EMIT* emitter, int num);                                       // 0x802328EC, name descriptive
    void StopFile(const EffFile* file);                                              // 0x80232ACC, name descriptive
    int GroupCheck(const void* key, int group) const;                                // 0x80232B98, name descriptive
    int SkipGroup(const void* key, int group, int num);                              // 0x80232BEC, name descriptive
    int GroupClear(const void* key, int group, int stop);                            // 0x80232D04, name descriptive
    void KillAll();                                                                  // 0x80232E48, name descriptive
    void KillKind(int kind);                                                         // 0x80232ED4, name descriptive
    void StepKind(int kind);                                                         // 0x80232F84, name descriptive
    int GroupSetFlag(const void* key, int group, unsigned int flags);                // 0x80232FF4, name descriptive
    int GroupClrFlag(const void* key, int group, unsigned int flags);                // 0x802330A4, name descriptive
    void GroupSetColor(const void* key, int group, const Color& color);              // 0x80233158, name descriptive
    void GroupSetSpeed(const void* key, int group, const Vector3& speed);            // 0x802331B0, name descriptive
    void GroupSetStepScale(const void* key, int group, float scale);                 // 0x80233260, name descriptive
    int HasEffect(unsigned int id) const;                                            // 0x802346BC, name descriptive
    void SetFlagsById(unsigned int id, unsigned int flags);                          // 0x802346F0, name descriptive
    void SetSpeedById(unsigned int id, const Vector3& speed);                        // 0x80234764, name descriptive
    void StopById(unsigned int id, int stop);                                        // 0x802347DC, name descriptive
    void SetFlagsByNumber(unsigned int id, unsigned int flags);                      // 0x802348E4, name descriptive
    void StopByNumber(unsigned int id, int stop);                                    // 0x80234958, name descriptive
    // 0x802380D4, name descriptive: advances the lights
    void UpdateLights(float step);

    // Puts all particles into the free list. Inlined in eff::NB_EFF_DIRECTOR::Create, the name is descriptive.
    void InitParticles();
    // Gives the points of the trail back. The name is descriptive.
    void FreeTrail(NB_PTCL* particle) {
        if (particle->mTrail.mPoints != 0) {
            mTrails.Free(particle->mTrail.mPoints);
        }
        particle->mTrail.mPoints = 0;
        particle->mTrail.mCapacity = 0;
        particle->mTrail.mStart = 0;
        particle->mTrail.mCount = 0;
    }

    NB_EMIT* GetFirstEmitter() const { return static_cast<NB_EMIT*>(mUsedEmitters); }

    int mEmitterNum;           // +0x00
    NB_EMIT* mEmitters;        // +0x04
    NB_LINK* mFreeEmitters;   // +0x08
    NB_LINK* mUsedEmitters;   // +0x0C
    int mParticleNum;          // +0x10
    NB_PTCL* mParticles;      // +0x14
    NB_LINK* mFreeParticles;  // +0x18
    NB_LINK* mUsedParticles;  // +0x1C: the used particles are in the lists of the emitters
    int mLightNum;             // +0x20
    EffLightData* mLights;     // +0x24
    int mUnk28;                // +0x28, only set by the constructor
    EffTraceInfoAllocator mTrails;         // +0x2C
    float mTime;               // +0x48: 0 to 1, the part of the next frame
    int mUsedEmitterNum;       // +0x4C
    int mUsedParticleNum;      // +0x50
    int mUnk54;                // +0x54, only set by the constructor
    int mTrailNum;             // +0x58
    int mVertexNum;            // +0x5C
    int mModelNum;             // +0x60
    unsigned int mUsedLayers;  // +0x64: layers that have something to draw
    int mStepCount;            // +0x68: steps so far
    int mKind;                 // +0x6C: for NB_EMIT::mKind, set by EffectManager::SetKind
    int mDrawGroup;            // +0x70: for NB_EMIT::mDrawGroup, 1 for the effects of the menus
    volatile int mBusy;        // +0x74: 1 while a function works on the lists of the effects
    int mFadeNear;             // +0x78: new emitters get NB_EMIT::FLAG_FADE_NEAR
    int mFadeFar;              // +0x7C: new emitters get NB_EMIT::FLAG_FADE_FAR
};

// 0x8022C3F0, name descriptive: removes what has ended and counts what is left
void RemoveEndedAndCount(NB_EFF_DIRECTOR* director);
void SetSkipSteps(int steps);                 // 0x802328DC, name descriptive: steps that a new emitter does at once
// The next five set and return what the effects that are started next belong to.
void SetFile(const EffFile* file);  // 0x80232AC4, name descriptive
const void* GetKey();  // 0x80232B88, name descriptive
int GetGroup();  // 0x80232B90, name descriptive
void SetEffectId(unsigned int id);  // 0x802346AC, name descriptive
unsigned int GetEffectId();  // 0x802346B4, name descriptive

// Places a matrix with a locator (0x8022C9C8, name descriptive). Flag 0x40 takes over the largest scale of a matrix.
void CalcLocatorMatrix(const Locator* locator, const Matrix3x4* local, Matrix3x4* matrix, Vector3* position,
                       unsigned int flags);

}  // namespace eff
}  // namespace atn

// Lists of the effects. A list is the pointer to its first element.
// Puts num elements of the given size into the second list and clears the first.
// 0x8023793C, name descriptive
void InitLists(atn::eff::NB_LINK** used, atn::eff::NB_LINK** free, atn::eff::NB_LINK* items, int size, int num);
// Adds an element at the front or at the end of a list.
// 0x80237B20, name descriptive
atn::eff::NB_LINK* AddToList(atn::eff::NB_LINK** list, atn::eff::NB_LINK* node, int atEnd);
// Moves the first free element to the end of the first list. With steal it takes the oldest used one if none is free.
// 0x80237B8C, name descriptive
atn::eff::NB_LINK* TakeFree(atn::eff::NB_LINK** used, atn::eff::NB_LINK** free, int steal);
// Moves an element from one list to the front of another.
// 0x80237C88, name descriptive
void MoveToList(atn::eff::NB_LINK** from, atn::eff::NB_LINK** to, atn::eff::NB_LINK* node);

#endif  // ATN_EFFSYSTEM_H
