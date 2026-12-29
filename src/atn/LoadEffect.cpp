// Turns the file of an effect into its contents. The name of the file is descriptive.
#include "MemoryTag.h"
#include "atn/ErrorMessage.h"
#include "atn/LoadEffect.h"
#include "atn/MatrixUtil.h"
#include "atn/SwapEndian.h"

#include <macros.h>
#include <string.h>

using namespace atn;

namespace atn {

// An offset in the file, 0 included.
template <class T>
struct EffectFileOffset {
    T* Get(void* file) const { return (T*)((char*)file + mOffset); }

    unsigned int mOffset;  // +0x00
};

// EffectCurve as it is in the file. The name is descriptive.
struct EffectCurveRecord {
    unsigned int mNum;                       // +0x00
    EffectFileOffset<EffectCurveKey> mKeys;  // +0x04
};

// Begin of the file. All of it is little-endian, unlike the other files of the disc: the Wii turned the byte order of
// everything here, the hosts must not.
struct EffectFile {
    char mMagic[4];                // +0x00
    unsigned int mVersion;         // +0x04
    unsigned int mUnk08;           // +0x08, never used
    unsigned int mParamNum;        // +0x0C
    unsigned int mEntryNum;        // +0x10
    EffectFileOffset<EffectEntry> mEntries;         // +0x14
    EffectFileOffset<EffectParam> mParams;          // +0x18
    unsigned int mLightNum;                         // +0x1C
    EffectFileOffset<EffectLightParam> mLights;     // +0x20
    unsigned char mUnk24[4];                        // +0x24, never used
    EffectFileOffset<unsigned int> mCurveFlags;     // +0x28
    EffectFileOffset<EffectCurveRecord> mCurves;    // +0x2C: CURVE_NUM for each EffectParam
    EffectFileOffset<int> mParamEnabled;            // +0x30
    EffectFileOffset<int> mLightEnabled;            // +0x34
    EffectFileOffset<unsigned int> mLightCurveFlags;     // +0x38
    EffectFileOffset<EffectCurveRecord> mLightCurves;    // +0x3C: LIGHT_CURVE_NUM for each EffectLightParam
    EffectFileOffset<unsigned int> mFixedFlags;     // +0x40: only since version 36
    unsigned int mResources;                        // +0x44: the same. Room for addresses of the Wii, which do not fit.
};

static_assert(sizeof(EffectFile) == 0x48, "layout of the file");
static_assert(sizeof(EffectEntry) == 0x138, "layout of the file");
static_assert(sizeof(EffectParam) == 0x26C, "layout of the file");
static_assert(sizeof(EffectLightParam) == 0x110, "layout of the file");

}  // namespace atn

// The names of the types and of the tables are descriptive.
namespace {

enum { CURVE_COLOR = 3, CURVE_ROTATION = 15, CURVE_ORBIT_ROTATION = 19, CURVE_NUM = 22, LIGHT_CURVE_NUM = 13 };

// Curves with their keys one after the other, as they are in the files up to version 35.
void ReadOldCurves(const unsigned int*& position, EffectCurve* curves, int num) {
    for (int i = 0; i < num; i++) {
        curves[i].mNum = *position++;
        curves[i].mKeys = new (MEMORY_TAG_7, "", "", 0) EffectCurveKey[curves[i].mNum];
        memcpy(curves[i].mKeys, position, curves[i].mNum * sizeof(EffectCurveKey));
        position += curves[i].mNum * 2;
    }
}

// Curves whose keys stay in the file. The Wii used the records of the file for them.
void ReadCurves(const EffectCurveRecord* records, EffectFile* file, EffectCurve* curves, int num) {
    for (int i = 0; i < num; i++) {
        curves[i].mNum = records[i].mNum;
        curves[i].mKeys = records[i].mKeys.Get(file);
    }
}

}  // namespace

// 0x802386FC
int CalcEndFrame(const eff::NB_EFF* sub, int frame) {
    const EffectParam* param;
    unsigned int result = 0;
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        if (sub->mParamEnabled[i] == 0) {
            continue;
        }
        param = &sub->mParams[i];
        if (param->mDuration <= 0 || param->mLife == 0) {
            if (frame != 0 && param->mLife != 0) {
                result = MAX(result, frame + param->mLife + param->mDelay - 1);
            } else {
                result = 0;
                break;
            }
        } else {
            if (frame != 0) {
                result = MAX(result, param->mDelay + param->mLife + MIN(frame, param->mDuration) - 1);
            } else {
                result = MAX(result, param->mDuration + param->mLife + param->mDelay - 1);
            }
        }
    }
    return result;
}

// 0x80238808, name descriptive: angles to radians and colors to 0 to 1
void ConvertUnits(eff::NB_EFF* sub) {
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        EffectParam* param = &sub->mParams[i];
        DegreeToRadian(param->mRotation);
        DegreeToRadian(param->mRotationRandom);
        DegreeToRadian(param->mRotationAdd);
        for (unsigned int j = CURVE_ROTATION; j <= CURVE_ROTATION + 2; j++) {
            const EffectCurve& curve = sub->mCurves[i].mCurves[j];
            EffectCurveKey* keys = curve.mKeys;
            unsigned int num = curve.mNum;
            for (unsigned int k = 0; k < num; k++) {
                keys[k].mValue = math::DegreeToRadian(keys[k].mValue);
            }
        }
        DegreeToRadian(param->mOrbitRotation);
        DegreeToRadian(param->mOrbitRotationRandom);
        DegreeToRadian(param->mOrbitRotationAdd);
        for (unsigned int j = CURVE_ORBIT_ROTATION; j <= CURVE_ORBIT_ROTATION + 2; j++) {
            const EffectCurve& curve = sub->mCurves[i].mCurves[j];
            EffectCurveKey* keys = curve.mKeys;
            unsigned int num = curve.mNum;
            for (unsigned int k = 0; k < num; k++) {
                keys[k].mValue = math::DegreeToRadian(keys[k].mValue);
            }
        }
        param->mColor.a /= 255.0f;
        param->mColor.r /= 255.0f;
        param->mColor.g /= 255.0f;
        param->mColor.b /= 255.0f;
        param->mColorRandom.a /= 255.0f;
        param->mColorRandom.r /= 255.0f;
        param->mColorRandom.g /= 255.0f;
        param->mColorRandom.b /= 255.0f;
        param->mColorAdd.a /= 255.0f;
        param->mColorAdd.r /= 255.0f;
        param->mColorAdd.g /= 255.0f;
        param->mColorAdd.b /= 255.0f;
        for (unsigned int j = CURVE_COLOR; j <= CURVE_COLOR + 3; j++) {
            const EffectCurve& curve = sub->mCurves[i].mCurves[j];
            EffectCurveKey* keys = curve.mKeys;
            unsigned int num = curve.mNum;
            for (unsigned int k = 0; k < num; k++) {
                keys[k].mValue /= 255.0f;
            }
        }
    }
}

// 0x80238CA0, name descriptive: finds the values that never change
void FindFixedValues(EffectFile* file, eff::NB_EFF* sub) {
    if (file->mVersion <= 35) {
        sub->mFixedFlags = new (MEMORY_TAG_7, "", "", 0) unsigned int[sub->mParamNum];
        for (unsigned int i = 0; i < sub->mParamNum; i++) {
            const EffectParam* param = &sub->mParams[i];
            sub->mFixedFlags[i] = 0;
            if ((sub->mCurveFlags[i] & CURVE_FLAG_POSITION) != CURVE_FLAG_POSITION && 0.0f == param->mPositionAdd.x &&
                0.0f == param->mPositionAdd.y &&
                0.0f == param->mPositionAdd.z && 1.0f == param->mPositionScale.x &&
                1.0f == param->mPositionScale.y && 1.0f == param->mPositionScale.z) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_POSITION;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_ROTATION) != CURVE_FLAG_ROTATION && 0.0f == param->mRotationAdd.x &&
                0.0f == param->mRotationAdd.y &&
                0.0f == param->mRotationAdd.z && 1.0f == param->mRotationScale.x && 1.0f == param->mRotationScale.y &&
                1.0f == param->mRotationScale.z) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_ROTATION;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_SIZE) != CURVE_FLAG_SIZE && 0.0f == param->mSizeAdd.x &&
                0.0f == param->mSizeAdd.y &&
                0.0f == param->mSizeAdd.z && 1.0f == param->mSizeScale.x && 1.0f == param->mSizeScale.y &&
                1.0f == param->mSizeScale.z) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_SIZE;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_VELOCITY) != CURVE_FLAG_VELOCITY && param->mGround == 0 &&
                0.0f == param->mVelocityAdd.x &&
                0.0f == param->mVelocityAdd.y && 0.0f == param->mVelocityAdd.z && 1.0f == param->mVelocityScale.x &&
                1.0f == param->mVelocityScale.y && 1.0f == param->mVelocityScale.z) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_VELOCITY;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_COLOR) != CURVE_FLAG_COLOR && 0.0f == param->mColorAdd.r &&
                0.0f == param->mColorAdd.g &&
                0.0f == param->mColorAdd.b && 0.0f == param->mColorAdd.a && 1.0f == param->mColorScale.r &&
                1.0f == param->mColorScale.g && 1.0f == param->mColorScale.b && 1.0f == param->mColorScale.a) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_COLOR;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_ORBIT_RADIUS) != CURVE_FLAG_ORBIT_RADIUS &&
                0.0f == param->mOrbitRadiusAdd && 1.0f == param->mOrbitRadiusScale) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_ORBIT_RADIUS;
            }
            if ((sub->mCurveFlags[i] & CURVE_FLAG_ORBIT_ROTATION) != CURVE_FLAG_ORBIT_ROTATION &&
                0.0f == param->mOrbitRotationAdd.x && 0.0f == param->mOrbitRotationAdd.y &&
                0.0f == param->mOrbitRotationAdd.z && 1.0f == param->mOrbitRotationScale.x &&
                1.0f == param->mOrbitRotationScale.y && 1.0f == param->mOrbitRotationScale.z) {
                sub->mFixedFlags[i] |= eff::NB_EFF::FIXED_ORBIT_ROTATION;
            }
        }
    } else {
        // BUG: the Wii did not turn the byte order of these, so it saw none of the flags and calculated all values. They
        // are turned here to keep that.
        sub->mFixedFlags = file->mFixedFlags.Get(file);
        for (unsigned int i = 0; i < sub->mParamNum; i++) {
            sub->mFixedFlags[i] = SwapEndian(sub->mFixedFlags[i]);
        }
    }
}

// 0x80239030
int ReadEffectFile(EffectFile* file, eff::NB_EFF* sub) {
    if (file->mVersion < 34) {
        return 0;
    }
    if (file->mVersion < 36) {
        if (ErrorMessage::instance_ != 0) {
            ErrorMessage::instance_->AddError("old eff version!");
        }
    }
    sub->mVersion = file->mVersion;

    sub->mParams = file->mParams.Get(file);
    sub->mParamNum = file->mParamNum;

    sub->mEntries = file->mEntries.Get(file);
    for (unsigned int i = 0; i < file->mEntryNum; i++) {
        if (file->mVersion <= 34) {
            sub->mEntries[i].mSubName[0] = '\0';
        }
    }
    sub->mEntryNum = file->mEntryNum;

    sub->mLights = file->mLights.Get(file);
    sub->mLightNum = file->mLightNum;

    sub->mCurveFlags = file->mCurveFlags.Get(file);
    sub->mCurves = new (MEMORY_TAG_7, "", "", 0) EffectCurves[sub->mParamNum];
    const unsigned int* position = (const unsigned int*)file->mCurves.Get(file);
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        if (sub->mVersion <= 35) {
            ReadOldCurves(position, sub->mCurves[i].mCurves, CURVE_NUM);
        } else {
            ReadCurves(file->mCurves.Get(file) + i * CURVE_NUM, file, sub->mCurves[i].mCurves, CURVE_NUM);
        }
    }

    sub->mLightCurveFlags = file->mLightCurveFlags.Get(file);
    sub->mLightCurves = new (MEMORY_TAG_7, "", "", 0) EffectLightCurves[sub->mLightNum];
    position = (const unsigned int*)file->mLightCurves.Get(file);
    for (unsigned int i = 0; i < sub->mLightNum; i++) {
        if (sub->mVersion <= 35) {
            ReadOldCurves(position, sub->mLightCurves[i].mCurves, LIGHT_CURVE_NUM);
        } else {
            ReadCurves(file->mLightCurves.Get(file) + i * LIGHT_CURVE_NUM, file, sub->mLightCurves[i].mCurves,
                       LIGHT_CURVE_NUM);
        }
    }

    sub->mParamEnabled = file->mParamEnabled.Get(file);
    sub->mLightEnabled = file->mLightEnabled.Get(file);
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        sub->mParamEnabled[i] = sub->mParamEnabled[i] != 0;
    }
    for (unsigned int i = 0; i < sub->mLightNum; i++) {
        sub->mLightEnabled[i] = sub->mLightEnabled[i] != 0;
    }
    // Zero in the files as well.
    sub->mResources = new (MEMORY_TAG_7, "", "", 0) EffectResource[sub->mEntryNum];
    memset(sub->mResources, 0, sub->mEntryNum * sizeof(EffectResource));
    sub->mEndFrame = CalcEndFrame(sub, 0);
    ConvertUnits(sub);
    FindFixedValues(file, sub);
    return 1;
}

// 0x802396A0
void FreeEffectFile(eff::NB_EFF* sub) {
    if (sub->mVersion <= 35) {
        for (unsigned int i = 0; i < sub->mParamNum; i++) {
            for (unsigned int j = 0; j < CURVE_NUM; j++) {
                delete[] sub->mCurves[i].mCurves[j].mKeys;
            }
        }
        for (unsigned int i = 0; i < sub->mLightNum; i++) {
            for (unsigned int j = 0; j < LIGHT_CURVE_NUM; j++) {
                delete[] sub->mLightCurves[i].mCurves[j].mKeys;
            }
        }
        if (sub->mFixedFlags != 0) {
            delete[] sub->mFixedFlags;
        }
    }
    // The Wii only made these for the old versions, see ReadCurves.
    delete[] sub->mCurves;
    delete[] sub->mLightCurves;
    delete[] sub->mResources;
}
