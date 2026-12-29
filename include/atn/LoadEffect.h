#ifndef ATN_LOADEFFECT_H
#define ATN_LOADEFFECT_H

#include "atn/Color.h"
#include "atn/LoadCore.h"
#include "atn/Texture.h"
#include "atn/Vector3.h"

#include <string.h>

namespace atn {

class ModelBase;

// Element of the effect file, sizeof 0x138.
// Member names without a source in their comment are descriptive.
struct EffectEntry {
    // Values of mKind. Names descriptive, from the classes of the results.
    enum { KIND_TEXTURE = 0, KIND_MODEL = 1, KIND_TEXTURE_PAIR = 2 };
    char mName[0x80];            // +0x00: model or texture file
    char mSubName[0x84];         // +0x80: second file: material of the model or second texture
    unsigned int mKind;          // +0x104: KIND_
    int mFrameNum;               // +0x108: frames of the texture animation (eff::CalcTextureAnimation)
    float mTotalTexWidth;        // +0x10C: mFrameNum * mTexRect[2] (eff::InitTextureAnimation)
    float mCenter[2];            // +0x110: center of the rectangle, 0 to 1 (0x8022DF04)
    float mTexRect[4];           // +0x118: position and size of the first frame
    unsigned int mRandomFrame;   // +0x128: 1 to begin with a random frame (0x80230808)
    unsigned int mAnimeType;     // +0x12C: 0 to 6, see eff::CalcTextureAnimation
    float mLoopNum;              // +0x130: number of loops, 0 for no end
    float mRadius;               // +0x134: size without the scale (0x80230FF4)
};

// Resource of an effect of type 2, sizeof 0x60 (allocated at 0x80473634).
struct EffectTexturePair {
    // Inlined in LoadEffect::Setup, the name is that of Texture.
    int IsLoading() { return mTexture0.IsLoading() || mTexture1.IsLoading(); }

    Texture mTexture0;  // +0x00
    Texture mTexture1;  // +0x30
};

// What 0x804732DC creates for each element; the type is in the element.
union EffectResource {
    ModelBase* mModel;
    EffectTexturePair* mTextures;
    Texture* mTexture;
};

// Values of one element, sizeof 0x26C (0x8022FBBC). The name is descriptive. The members ending in Random are the
// largest difference in both directions (0x80233D74); the Add and Scale members are applied every frame (0x8023193C).
struct EffectParam {
    // Bits of mDistanceFlags. Names descriptive.
    enum {
        DISTANCE_FLAG_FEWER = 1,  // fewer particles far from the camera
        DISTANCE_FLAG_HIDE = 2    // not drawn behind the range
    };
    // Bits of mFlags. Names descriptive, from EffSystem.cpp.
    enum {
        FLAG_FREE_ROTATION = 1,          // turned in space, not to the camera
        FLAG_NO_CLAMP = 2,               // the color may leave the range from 0 to 1
        FLAG_FOG = 4,
        FLAG_LIGHT = 8,
        FLAG_KEEP_U = 0x10,              // without it the texture is mirrored
        FLAG_KEEP_V = 0x20,              // the same
        FLAG_LOCATOR_SCALE = 0x40,       // the scale of the locator counts
        FLAG_NO_DEPTH_TEST = 0x100,
        FLAG_UPRIGHT = 0x200,            // turns to the camera only around the y axis
        FLAG_UPRIGHT_LOCAL = 0x400,      // the same in the space of the locator
        FLAG_DIRECTION = 0x800,          // turned to its way
        FLAG_TRAIL = 0x20000,
        FLAG_ROTATION_ZXY = 0x80000,     // order of the rotations, as in RotMatrixZXY
        FLAG_ROTATION_EULER = 0x100000,  // as in EulerMatrix, else as in EulerMatrixYXZ
        FLAG_DEPTH_WRITE = 0x2000000,
        FLAG_FIRST = 0x4000000,          // DRAW_FIRST
        FLAG_LAST = 0x8000000,           // DRAW_LAST
        FLAG_LAYER_1 = 0x10000000,       // layer in which it is drawn
        FLAG_LAYER_2 = 0x20000000,
        FLAG_LAYER_MASK = 0x30000000,    // also the third layer
        FLAG_WARP = 0x40000000,          // DRAW_WARP
        FLAG_BLUR = 0x80000000,          // DRAW_BLUR
        FLAG_SCREEN_MASK = 0xC0000000
    };
    // Values of mBlendType. Names descriptive, from the bits DRAW_BLEND_ that they give.
    enum {
        BLEND_TYPE_ADD = 1, BLEND_TYPE_SUBTRACT = 2, BLEND_TYPE_MULTIPLY = 3, BLEND_TYPE_SCREEN = 4,
        BLEND_TYPE_SUBTRACT2 = 5
    };
    unsigned char mUnk00[0x40];   // +0x000, never used
    int mEntry;                   // +0x040: index into eff::NB_EFF::mEntries
    unsigned char mUnk44[4];      // +0x044, never used
    unsigned int mDelay;          // +0x048: frames before the first particle
    unsigned int mFlags;          // +0x04C
    unsigned int mLife;           // +0x050: of a particle in frames, 0 for the length of the texture animation
    int mDuration;                // +0x054: frames in which particles are made, 0 for no end
    int mInterval;                // +0x058
    int mNum;                     // +0x05C: particles at a time
    float mCameraOffset;          // +0x060: moved towards the camera when it is drawn (0x8022DF6C)
    float mScale;                 // +0x064
    float mUnk68;                 // +0x068: goes to DrawStrip::mUnk38, which is never read
    unsigned int mPositionMul;    // +0x06C: bit 0: the random value is a factor
    unsigned int mPositionLock;   // +0x070: y and z keep their ratio to x
    unsigned int mRotationMul;    // +0x074
    unsigned int mRotationLock;   // +0x078
    unsigned int mSizeMul;        // +0x07C
    unsigned int mSizeLock;       // +0x080
    unsigned int mVelocityMul;    // +0x084
    unsigned int mVelocityLock;   // +0x088
    unsigned int mColorMul;       // +0x08C
    unsigned int mColorLock;      // +0x090
    unsigned char mUnk94[8];      // +0x094, never used
    unsigned int mOrbitMul;       // +0x09C
    unsigned int mOrbitLock;      // +0x0A0
    Vector3 mPosition;            // +0x0A4
    unsigned char mUnkB0[0xC];    // +0x0B0, never used
    Vector3 mPositionAdd;         // +0x0BC: moves the emitter, not the particles
    Vector3 mPositionScale;       // +0x0C8: factor for the position of the emitter
    Vector3 mPositionRandom;      // +0x0D4
    Vector3 mRotation;            // +0x0E0
    unsigned char mUnkEC[0xC];    // +0x0EC, never used
    Vector3 mRotationAdd;         // +0x0F8
    Vector3 mRotationScale;       // +0x104
    Vector3 mRotationRandom;      // +0x110
    Vector3 mSize;                // +0x11C
    unsigned char mUnk128[0xC];   // +0x128, never used
    Vector3 mSizeAdd;             // +0x134
    Vector3 mSizeScale;           // +0x140
    Vector3 mSizeRandom;          // +0x14C
    Vector3 mVelocity;            // +0x158
    unsigned char mUnk164[0xC];   // +0x164, never used
    Vector3 mVelocityAdd;         // +0x170
    Vector3 mVelocityScale;       // +0x17C
    Vector3 mVelocityRandom;      // +0x188
    Color mColor;                 // +0x194
    unsigned char mUnk1A4[0x10];  // +0x1A4, never used
    Color mColorAdd;              // +0x1B4
    Color mColorScale;            // +0x1C4
    Color mColorRandom;           // +0x1D4
    float mOrbitRadius;           // +0x1E4: for eff::NB_PTCL::mOrbitRadius
    unsigned char mUnk1E8[4];     // +0x1E8, never used
    float mOrbitRadiusAdd;        // +0x1EC
    float mOrbitRadiusScale;      // +0x1F0
    float mOrbitRadiusRandom;     // +0x1F4
    Vector3 mOrbitRotation;       // +0x1F8: for eff::NB_PTCL::mOrbitRotation
    unsigned char mUnk204[0xC];   // +0x204, never used
    Vector3 mOrbitRotationAdd;    // +0x210
    Vector3 mOrbitRotationScale;  // +0x21C
    Vector3 mOrbitRotationRandom;  // +0x228
    unsigned int mBlendType;      // +0x234: BLEND_TYPE_
    int mFollowTime;              // +0x238: frames in which the particle follows the locator, negative for no end
    float mAnimeSpeed;            // +0x23C: of the texture animation
    int mGround;                  // +0x240: the particle falls to a ground
    float mGravity;               // +0x244
    float mGroundRadius;          // +0x248: of the particle
    float mBounce;                // +0x24C
    float mFriction;              // +0x250
    float mRollSpeed;             // +0x254
    float mGroundHeight;          // +0x258
    unsigned int mDistanceFlags;  // +0x25C: 1: fewer particles in the distance (eff::NB_EFF_DIRECTOR::ReduceByDistance)
    float mDistanceStart;         // +0x260
    float mDistanceRange;         // +0x264
    float mDistanceIntervalScale;  // +0x268
};

// Curve of one value over the life of a particle (0x8023329C). The names are descriptive.
struct EffectCurveKey {
    float mTime;   // +0x00
    float mValue;  // +0x04
};
struct EffectCurve {
    unsigned int mNum;      // +0x00
    EffectCurveKey* mKeys;  // +0x04
};
struct EffectCurves {
    EffectCurve mCurves[22];
};

// Light of an effect (0x80237DA8), sizeof 0x110. The names are descriptive, the kind follows from eff::EffLightData.
struct EffectLightParam {
    // Bit of mFlags. The name is descriptive.
    enum { FLAG_NEGATIVE_COLOR = 0x80000 };
    // sizeof 0x38; only the first and the third are used.
    struct Key {
        int mFrame;         // +0x00
        Vector3 mPosition;  // +0x04
        float mScale;       // +0x10
        float mUnk14;       // +0x14, never used
        Color mColor;       // +0x18
        float mUnk28[4];    // +0x28, never used
    };

    unsigned int mUnk00;       // +0x000, never used
    char mName[0x20];          // +0x004
    unsigned int mFlags;       // +0x024: 0x80000 the color is negative
    unsigned int mUnk28;       // +0x028, never used
    Key mKeys[4];              // +0x02C
    unsigned char mUnk10C[4];  // +0x10C, never used
};

// The curves of such an element (0x80237CF0).
struct EffectLightCurves {
    EffectCurve mCurves[13];
};

// Bits of eff::NB_EFF::mCurveFlags.
enum CurveFlag {
    CURVE_FLAG_POSITION = 1,
    CURVE_FLAG_ROTATION = 2,
    CURVE_FLAG_SIZE = 4,
    CURVE_FLAG_VELOCITY = 8,
    CURVE_FLAG_COLOR = 0x10,
    CURVE_FLAG_ALPHA = 0x20,
    CURVE_FLAG_ORBIT_RADIUS = 0x40,
    CURVE_FLAG_ORBIT_ROTATION = 0x80,
    CURVE_FLAG_TEXTURE_TRANS = 0x100
};

namespace eff {

// Contents of the file, sizeof 0x44: cleared with memset by the constructor of LoadEffect. The name is in
// LastWorld_tools.rso, whose debug symbols have it as the type of the first member of EffFile.
struct NB_EFF {
    // Bits of mFixedFlags, the values that do not change. Names descriptive, from FindFixedValues.
    enum {
        FIXED_POSITION = 1, FIXED_ROTATION = 2, FIXED_SIZE = 4, FIXED_VELOCITY = 8, FIXED_COLOR = 0x10,
        FIXED_ORBIT_RADIUS = 0x20, FIXED_ORBIT_ROTATION = 0x40
    };
    unsigned int mParamNum;      // +0x00
    EffectParam* mParams;        // +0x04
    unsigned int mEntryNum;      // +0x08
    EffectEntry* mEntries;       // +0x0C
    unsigned int mLightNum;      // +0x10
    EffectLightParam* mLights;   // +0x14
    unsigned int* mCurveFlags;   // +0x18: for each element, which values have a curve
    EffectCurves* mCurves;       // +0x1C
    unsigned int* mLightCurveFlags;  // +0x20: the same as mCurveFlags
    EffectLightCurves* mLightCurves;  // +0x24
    int* mParamEnabled;          // +0x28
    int* mLightEnabled;          // +0x2C
    unsigned int* mFixedFlags;   // +0x30: for each element the FIXED_ bits; 0 if there are none
    EffectResource* mResources;  // +0x34
    int mEndFrame;               // +0x38: length of the effect, 0 if it does not end
    unsigned int mVersion;       // +0x3C: of the file
    const char* mFileName;       // +0x40: name of the LoadEffect (0x80473420)
};

}  // namespace eff

struct EffectFile;

class LoadEffect : public LoadCore {
public:
    explicit LoadEffect(const char* name) : LoadCore(name), mResourcesRequested(0) { memset(&mSub, 0, sizeof(mSub)); }
    virtual ~LoadEffect();
    virtual void Setup();

    eff::NB_EFF mSub;        // +0x5C
    int mResourcesRequested;  // +0xA0: the file is read and its textures and models are requested
};

namespace eff {
// Prepares the texture animation of an element.
void InitTextureAnimation(EffectEntry* entry);  // 0x8022D754, name descriptive
} // namespace eff

} // namespace atn

// Last frame of an effect, 0 if it does not end. The particles are made for frame frames if that is not 0.
int CalcEndFrame(const atn::eff::NB_EFF* sub, int frame);  // 0x802386FC, name descriptive
// Turns the byte order of a file and fills sub with it; 0 if the version is too old.
int ReadEffectFile(atn::EffectFile* file, atn::eff::NB_EFF* sub);  // 0x80239030, name descriptive
// Frees what 0x80239030 has allocated.
void FreeEffectFile(atn::eff::NB_EFF* sub);  // 0x802396A0, name descriptive

#endif // ATN_LOADEFFECT_H
