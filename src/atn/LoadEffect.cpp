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

// Begin of the file. The pointers are offsets in the file.
// TODO(M1): they have 32 bits there, so this must not be laid over a real file on 64-bit hosts (tns::OffsetPtr, or a
// copy in a type of the host). The same is true of EffectCurve::mKeys and of the other types with pointers that the
// file contains.
struct EffectFile {
    char mMagic[4];                // +0x00
    unsigned int mVersion;         // +0x04
    unsigned int mUnk08;           // +0x08, never used
    unsigned int mParamNum;        // +0x0C
    unsigned int mEntryNum;        // +0x10
    EffectEntry* mEntries;         // +0x14
    EffectParam* mParams;          // +0x18
    unsigned int mLightNum;        // +0x1C
    EffectLightParam* mLights;     // +0x20
    unsigned char mUnk24[4];       // +0x24, never used
    unsigned int* mCurveFlags;     // +0x28
    EffectCurves* mCurves;         // +0x2C
    int* mParamEnabled;            // +0x30
    int* mLightEnabled;            // +0x34
    unsigned int* mLightCurveFlags;  // +0x38
    EffectLightCurves* mLightCurves;  // +0x3C
    unsigned int* mFixedFlags;     // +0x40: only since version 36
    EffectResource* mResources;      // +0x44: the same
};

}  // namespace atn

// The names of the types and of the tables are descriptive.
namespace {

enum { CURVE_COLOR = 3, CURVE_ROTATION = 15, CURVE_ORBIT_ROTATION = 19, CURVE_NUM = 22, LIGHT_CURVE_NUM = 13 };

// 0x80783A18
SwapFormat sFileFormat[] = {
    {SwapFormat::TYPE_SKIP, 4}, {SwapFormat::TYPE_32, 8}, {SwapFormat::TYPE_SKIP, 4}, {SwapFormat::TYPE_32, 2},
    {SwapFormat::TYPE_32, 2},   {SwapFormat::TYPE_32, 2}, {SwapFormat::TYPE_END},
};
// 0x80783A50: the five colors of an EffectParam
SwapFormat sColorFormat[] = {
    {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_32, 4},
    {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_END},
};
// 0x80783A80
SwapFormat sParamFormat[] = {
    {SwapFormat::TYPE_SKIP, 0x40},
    {SwapFormat::TYPE_32, 1},
    {SwapFormat::TYPE_32, 10},
    {SwapFormat::TYPE_32, 14},
    {SwapFormat::TYPE_32, 15},
    {SwapFormat::TYPE_32, 15},
    {SwapFormat::TYPE_32, 15},
    {SwapFormat::TYPE_32, 15},
    {SwapFormat::TYPE_STRUCT, 1, sColorFormat},
    {SwapFormat::TYPE_32, 5},
    {SwapFormat::TYPE_32, 15},
    {SwapFormat::TYPE_32, 3},
    {SwapFormat::TYPE_32, 7},
    {SwapFormat::TYPE_32, 4},
    {SwapFormat::TYPE_END},
};
// 0x80783AF8: the first part of an EffectEntry
SwapFormat sEntryNameFormat[] = {
    {SwapFormat::TYPE_SKIP, 0x100},
    {SwapFormat::TYPE_32, 1},
    {SwapFormat::TYPE_32, 1},
    {SwapFormat::TYPE_END},
};
// 0x80783B18
SwapFormat sEntryFormat[] = {
    {SwapFormat::TYPE_STRUCT, 1, sEntryNameFormat},
    {SwapFormat::TYPE_32, 12},
    {SwapFormat::TYPE_END},
};
// 0x80783B30: EffectLightParam::Key
SwapFormat sLightKeyFormat[] = {
    {SwapFormat::TYPE_32, 1}, {SwapFormat::TYPE_32, 3}, {SwapFormat::TYPE_32, 2},
    {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_32, 4}, {SwapFormat::TYPE_END},
};
// 0x80783B60
SwapFormat sLightFormat[] = {
    {SwapFormat::TYPE_32, 1}, {SwapFormat::TYPE_SKIP, 0x20},              {SwapFormat::TYPE_32, 1},
    {SwapFormat::TYPE_32, 1}, {SwapFormat::TYPE_STRUCT, 4, sLightKeyFormat}, {SwapFormat::TYPE_END},
};
// 0x80783B90
SwapFormat sFlagFormat[] = {
    {SwapFormat::TYPE_32, 1},
    {SwapFormat::TYPE_END},
};
// 0x80783BA0
SwapFormat sCurveKeyFormat[] = {
    {SwapFormat::TYPE_32, 2},
    {SwapFormat::TYPE_END},
};

// Makes a pointer from an offset in the file.
// TODO(M1): one of the places that patch pointers into the file, see EffectFile; SwapPointer below is the other one.
template <class T>
inline T* GetPointer(T* offset, const EffectFile* file) {
    return (T*)((uintptr_t)offset + (uintptr_t)file);
}

// The same for an offset in the other byte order. The parts of the number come in another order here than in
// SwapEndian() (0x80239104, 0x80239368), so it is a function of its own; both names are descriptive.
template <class T>
inline T* SwapPointer(T* const& value) {
    unsigned int bits = *(const unsigned int*)&value;
    bits = (bits >> 24) | (bits << 24) | ((bits >> 8) & 0xFF00) | ((bits << 8) & 0xFF0000);
    return (T*)(uintptr_t)bits;
}

template <class T>
inline T* GetSwappedPointer(T* offset, const EffectFile* file) {
    return GetPointer(SwapPointer(offset), file);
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
        sub->mFixedFlags = file->mFixedFlags;
    }
}

// 0x80239030
int ReadEffectFile(EffectFile* file, eff::NB_EFF* sub) {
    SwapStruct((char*)file, sFileFormat);
    if (file->mVersion < 34) {
        return 0;
    }
    if (file->mVersion < 36) {
        if (ErrorMessage::instance_ != 0) {
            ErrorMessage::instance_->AddError("old eff version!");
        }
    }
    sub->mVersion = file->mVersion;
    EffectEntry* entries = GetPointer(file->mEntries, file);
    EffectParam* params = GetPointer(file->mParams, file);
    EffectLightParam* lights = GetPointer(file->mLights, file);
    file->mCurveFlags = GetPointer(file->mCurveFlags, file);
    file->mCurves = GetPointer(file->mCurves, file);
    file->mParamEnabled = GetPointer(file->mParamEnabled, file);
    file->mLightEnabled = GetPointer(file->mLightEnabled, file);
    file->mLightCurveFlags = GetPointer(file->mLightCurveFlags, file);
    file->mLightCurves = GetPointer(file->mLightCurves, file);
    if (sub->mVersion > 35) {
        file->mFixedFlags = GetSwappedPointer(file->mFixedFlags, file);
        file->mResources = GetSwappedPointer(file->mResources, file);
    }

    sub->mParams = params;
    for (unsigned int i = 0; i < file->mParamNum; i++) {
        SwapStruct((char*)&sub->mParams[i], sParamFormat);
    }
    sub->mParamNum = file->mParamNum;

    sub->mEntries = entries;
    for (unsigned int i = 0; i < file->mEntryNum; i++) {
        SwapStruct((char*)&sub->mEntries[i], sEntryFormat);
        if (file->mVersion <= 34) {
            sub->mEntries[i].mSubName[0] = '\0';
        }
    }
    sub->mEntryNum = file->mEntryNum;

    sub->mLights = lights;
    for (unsigned int i = 0; i < file->mLightNum; i++) {
        SwapStruct((char*)&sub->mLights[i], sLightFormat);
    }
    sub->mLightNum = file->mLightNum;

    sub->mCurveFlags = file->mCurveFlags;
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        SwapStruct((char*)&sub->mCurveFlags[i], sFlagFormat);
    }
    if (sub->mVersion <= 35) {
        const unsigned int* position = (const unsigned int*)file->mCurves;
        sub->mCurves = new (MEMORY_TAG_7, "", "", 0) EffectCurves[sub->mParamNum];
        for (unsigned int i = 0; i < sub->mParamNum; i++) {
            for (int j = 0; j < CURVE_NUM; j++) {
                EffectCurve& curve = sub->mCurves[i].mCurves[j];
                curve.mNum = SwapEndian(*position);
                position++;
                curve.mKeys = new (MEMORY_TAG_7, "", "", 0) EffectCurveKey[curve.mNum];
                memcpy(curve.mKeys, position, curve.mNum * sizeof(EffectCurveKey));
                for (unsigned int k = 0; k < curve.mNum; k++) {
                    SwapStruct((char*)&curve.mKeys[k], sCurveKeyFormat);
                }
                position += curve.mNum * 2;
            }
        }
    } else {
        sub->mCurves = file->mCurves;
        for (unsigned int i = 0; i < sub->mParamNum; i++) {
            for (int j = 0; j < CURVE_NUM; j++) {
                EffectCurve& curve = sub->mCurves[i].mCurves[j];
                curve.mNum = SwapEndian(curve.mNum);
                curve.mKeys = GetSwappedPointer(curve.mKeys, file);
                for (unsigned int k = 0; k < curve.mNum; k++) {
                    SwapStruct((char*)&curve.mKeys[k], sCurveKeyFormat);
                }
            }
        }
    }

    sub->mLightCurveFlags = file->mLightCurveFlags;
    for (unsigned int i = 0; i < sub->mLightNum; i++) {
        SwapStruct((char*)&sub->mLightCurveFlags[i], sFlagFormat);
    }
    if (sub->mVersion <= 35) {
        const unsigned int* position = (const unsigned int*)file->mLightCurves;
        sub->mLightCurves = new (MEMORY_TAG_7, "", "", 0) EffectLightCurves[sub->mLightNum];
        for (unsigned int i = 0; i < sub->mLightNum; i++) {
            for (int j = 0; j < LIGHT_CURVE_NUM; j++) {
                EffectCurve& curve = sub->mLightCurves[i].mCurves[j];
                curve.mNum = SwapEndian(*position);
                position++;
                curve.mKeys = new (MEMORY_TAG_7, "", "", 0) EffectCurveKey[curve.mNum];
                memcpy(curve.mKeys, position, curve.mNum * sizeof(EffectCurveKey));
                for (unsigned int k = 0; k < curve.mNum; k++) {
                    SwapStruct((char*)&curve.mKeys[k], sCurveKeyFormat);
                }
                position += curve.mNum * 2;
            }
        }
    } else {
        sub->mLightCurves = file->mLightCurves;
        for (unsigned int i = 0; i < sub->mLightNum; i++) {
            for (int j = 0; j < LIGHT_CURVE_NUM; j++) {
                EffectCurve& curve = sub->mLightCurves[i].mCurves[j];
                curve.mNum = SwapEndian(curve.mNum);
                curve.mKeys = GetSwappedPointer(curve.mKeys, file);
                for (unsigned int k = 0; k < curve.mNum; k++) {
                    SwapStruct((char*)&curve.mKeys[k], sCurveKeyFormat);
                }
            }
        }
    }

    sub->mParamEnabled = file->mParamEnabled;
    sub->mLightEnabled = file->mLightEnabled;
    for (unsigned int i = 0; i < sub->mParamNum; i++) {
        sub->mParamEnabled[i] = file->mParamEnabled[i] != 0;
    }
    for (unsigned int i = 0; i < sub->mLightNum; i++) {
        sub->mLightEnabled[i] = file->mLightEnabled[i] != 0;
    }
    if (sub->mVersion <= 35) {
        sub->mResources = new (MEMORY_TAG_7, "", "", 0) EffectResource[sub->mEntryNum];
    } else {
        sub->mResources = file->mResources;
    }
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
        delete[] sub->mCurves;
        for (unsigned int i = 0; i < sub->mLightNum; i++) {
            for (unsigned int j = 0; j < LIGHT_CURVE_NUM; j++) {
                delete[] sub->mLightCurves[i].mCurves[j].mKeys;
            }
        }
        delete[] sub->mLightCurves;
        if (sub->mFixedFlags != 0) {
            delete[] sub->mFixedFlags;
        }
        delete[] sub->mResources;
    }
}
