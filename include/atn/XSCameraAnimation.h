#pragma once
#ifndef ATN_XSCAMERAANIMATION_H
#define ATN_XSCAMERAANIMATION_H

#include "atn/Vector3.h"
#include "std/basic_string.h"
#include "std/map.h"

namespace atn {

// Camera animation inside an xsca file, sizeof 0xF4 (0x805BDE4C). The class, the enum, KeyAnimData, IsAnimation,
// GetKeyAnim and GetKeyAnimVectorValue are in LastWorld_tools.rso; the enumerators are not, their names say how
// 0x803918EC and Em309Ghoul.cpp use them.
// Member names without a source in their comment are descriptive.
class XSCameraAnimation {
public:
    enum AnimElement {
        ANIM_ELEMENT_ANGLE_OF_VIEW = 0,  // in degrees
        ANIM_ELEMENT_POSITION_X = 1,
        ANIM_ELEMENT_POSITION_Y = 2,
        ANIM_ELEMENT_POSITION_Z = 3,
        ANIM_ELEMENT_ROTATION_X = 4,
        ANIM_ELEMENT_ROTATION_Y = 5,
        ANIM_ELEMENT_ROTATION_Z = 6,
        ANIM_ELEMENT_TARGET_X = 7,
        ANIM_ELEMENT_TARGET_Y = 8,
        ANIM_ELEMENT_TARGET_Z = 9,
        ANIM_ELEMENT_10 = 10,
        ANIM_ELEMENT_11 = 11,
        ANIM_ELEMENT_12 = 12,
        ANIM_ELEMENT_NUM = 13,
        ANIM_ELEMENT_MAX = 0x7FFFFFFF
    };

    // sizeof 0x18.
    struct KeyAnimData {
        KeyAnimData(float value)
            : mValue(value), mInTangentX(0.0f), mInTangentY(0.0f), mOutTangentX(0.0f), mOutTangentY(0.0f),
              mIsCurve(false) {}
        KeyAnimData(float value, float inTangentX, float inTangentY, float outTangentX, float outTangentY)
            : mValue(value), mInTangentX(inTangentX), mInTangentY(inTangentY), mOutTangentX(outTangentX),
              mOutTangentY(outTangentY), mIsCurve(true) {}

        float mValue;   // +0x00
        float mInTangentX;  // +0x04: tangent before the key
        float mInTangentY;  // +0x08
        float mOutTangentX;  // +0x0C: tangent after the key
        float mOutTangentY;  // +0x10
        bool mIsCurve;  // +0x14: has tangents
    };
    typedef std::map<float, KeyAnimData> KeyAnimMap;

    explicit XSCameraAnimation(const char* name);  // 0x805BEEC8
    ~XSCameraAnimation();                          // 0x805BF168

    bool IsAnimation(AnimElement element) const;              // 0x805BF1EC
    float GetKeyAnim(AnimElement element, float frame) const;  // 0x805BF208
    // 0x805BF414
    void GetKeyAnimVectorValue(Vector3& result, AnimElement x, AnimElement y, AnimElement z, float frame) const;

    // Add a key with and without tangents; false if there is already one at that frame.
    // 0x805BF4B8, name descriptive
    bool AddKey(AnimElement element, float frame, float value, float inTangentX, float inTangentY,
                float outTangentX, float outTangentY);
    // 0x805BF594, name descriptive
    bool AddKey(AnimElement element, float frame, float value);
    void CalcLength();  // 0x805BF664, name descriptive: calculates the length from the keys

    // The name is descriptive.
    void SetUnk04(float a, float b, float c) {
        mUnk04 = a;
        mUnk08 = b;
        mUnk0C = c;
    }

    // The next four are inlined in GameCamera::ApplySwing; the names are descriptive.
    float GetEndFrame() const { return mEndFrame; }
    Vector3 GetPosition(float frame) const {
        Vector3 result;
        GetKeyAnimVectorValue(result, ANIM_ELEMENT_POSITION_X, ANIM_ELEMENT_POSITION_Y, ANIM_ELEMENT_POSITION_Z, frame);
        return result;
    }
    Vector3 GetTarget(float frame) const {  // inlined in GameActionCamera::Start and Update
        Vector3 result;
        GetKeyAnimVectorValue(result, ANIM_ELEMENT_TARGET_X, ANIM_ELEMENT_TARGET_Y, ANIM_ELEMENT_TARGET_Z, frame);
        return result;
    }
    Vector3 GetRotation(float frame) const {  // in degrees
        Vector3 result;
        GetKeyAnimVectorValue(result, ANIM_ELEMENT_ROTATION_X, ANIM_ELEMENT_ROTATION_Y, ANIM_ELEMENT_ROTATION_Z, frame);
        return result;
    }

    float mLength;                       // +0x00: frames from the first to the last key
    float mUnk04;                        // +0x04: the next three are read from the file; never read
    float mUnk08;                        // +0x08, never read
    float mUnk0C;                        // +0x0C, never read
    float mStartFrame;                   // +0x10: first frame
    float mEndFrame;                     // +0x14: last frame
    std::string mName;                   // +0x18
    KeyAnimMap mKeys[ANIM_ELEMENT_NUM];  // +0x24

private:
    float CalcCurveValue(const KeyAnimMap& keys, float frame) const;  // 0x805BF218, name descriptive
};

}  // namespace atn

#endif  // ATN_XSCAMERAANIMATION_H
