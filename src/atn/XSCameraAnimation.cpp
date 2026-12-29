#include "atn/XSCameraAnimation.h"

#include "atn/AnimEngine.h"

#include <algorithm>
#include <float.h>

namespace atn {

// 0x805BEEC8
XSCameraAnimation::XSCameraAnimation(const char* name)
    : mLength(0.0f), mUnk04(0.0f), mUnk08(0.0f), mUnk0C(0.0f), mStartFrame(0.0f), mEndFrame(0.0f),
      mName(name != 0 ? name : "") {}

// 0x805BF168
XSCameraAnimation::~XSCameraAnimation() {}

// 0x805BF1EC
bool XSCameraAnimation::IsAnimation(AnimElement element) const {
    return !mKeys[element].empty();
}

// 0x805BF208
float XSCameraAnimation::GetKeyAnim(AnimElement element, float frame) const {
    return CalcCurveValue(mKeys[element], frame);
}

// 0x805BF218
float XSCameraAnimation::CalcCurveValue(const KeyAnimMap& keys, float frame) const {
    if (keys.empty()) {
        return 0.0f;
    }
    if (frame < keys.begin()->first) {
        return keys.begin()->second.mValue;
    }
    KeyAnimMap::const_iterator next = keys.lower_bound(frame);
    if (next == keys.end()) {
        float value = 0.0f;
        for (KeyAnimMap::const_iterator it = keys.begin(); it != keys.end(); ++it) {
            value = it->second.mValue;
        }
        return value;
    }
    if (frame == next->first) {
        return next->second.mValue;
    }
    KeyAnimMap::const_iterator prev = next;
    --prev;
    float prevFrame = prev->first;
    float nextFrame = next->first;
    float prevValue = prev->second.mValue;
    float nextValue = next->second.mValue;
    if (!prev->second.mIsCurve || !next->second.mIsCurve) {
        return Lerp(prevValue, nextValue, (frame - prevFrame) / (nextFrame - prevFrame));
    }
    if (0.0f == prev->second.mOutTangentX && 0.0f == prev->second.mOutTangentY) {
        return prevValue;
    }
    Vector4 startPoint(prevFrame, prevValue, prev->second.mOutTangentX, prev->second.mOutTangentY);
    Vector4 endPoint(nextFrame, nextValue, next->second.mInTangentX, next->second.mInTangentY);
    AnimSegment curve(startPoint, endPoint, frame, true);
    return curve.Evaluate();
}

// 0x805BF414
void XSCameraAnimation::GetKeyAnimVectorValue(Vector3& result, AnimElement x, AnimElement y, AnimElement z,
                                              float frame) const {
    result.x = GetKeyAnim(x, frame);
    result.y = GetKeyAnim(y, frame);
    result.z = GetKeyAnim(z, frame);
}

// 0x805BF4B8
bool XSCameraAnimation::AddKey(AnimElement element, float frame, float value, float inTangentX, float inTangentY,
                               float outTangentX, float outTangentY) {
    return mKeys[element]
        .insert(KeyAnimMap::value_type(frame, KeyAnimData(value, inTangentX, inTangentY, outTangentX, outTangentY)))
        .second;
}

// 0x805BF594
bool XSCameraAnimation::AddKey(AnimElement element, float frame, float value) {
    return mKeys[element].insert(KeyAnimMap::value_type(frame, KeyAnimData(value))).second;
}

// 0x805BF664
void XSCameraAnimation::CalcLength() {
    float start = FLT_MAX;
    float end = FLT_MIN;
    for (AnimElement i = ANIM_ELEMENT_ANGLE_OF_VIEW; i < ANIM_ELEMENT_NUM; i = (AnimElement)(i + 1)) {
        const KeyAnimMap& keys = mKeys[i];
        if (!IsAnimation(i)) {
            continue;
        }
        unsigned long num = keys.size();
        if (num == 0) {
            continue;
        }
        if (num == 1) {
            KeyAnimMap::const_iterator first = keys.begin();
            KeyAnimMap::const_iterator last = mKeys[i].begin();
            start = std::min(first->first, start);
            end = std::max(last->first, end);
        } else {
            KeyAnimMap::const_iterator last = keys.end();
            KeyAnimMap::const_iterator first = keys.begin();
            --last;
            start = std::min(first->first, start);
            end = std::max(last->first, end);
        }
    }
    mStartFrame = start;
    mEndFrame = end;
    mLength = mEndFrame - mStartFrame;
}

}  // namespace atn
