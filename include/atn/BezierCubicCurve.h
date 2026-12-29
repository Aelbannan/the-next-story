#pragma once
#ifndef ATN_BEZIERCUBICCURVE_H
#define ATN_BEZIERCUBICCURVE_H

#include "atn/MathConstant.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace atn {

// Curve through points: cubic Bezier segments that share their end points, so 3 * n + 1 points. sizeof 0x20. The class
// name is in LastWorld_tools.rso: NewCampTask has one by itself, Event::Sequence::BezierCurve holds one. All
// functions are weak and their names are descriptive.
class BezierCubicCurve {
public:
    BezierCubicCurve() { Clear(); }

    int GetCount() const { return mPoints.size(); }  // 0x8048A3A0
    Vector3 GetPoint(int index) const {              // 0x8048A350
        if (index >= 0 && index < (int)mPoints.size()) {
            return mPoints[index];
        }
        return constant::VEC3_ZERO;
    }

    void Clear() {  // 0x8048A290
        mPoints.clear();
        mLength = 0.0f;
        mLengths.clear();
        mSegmentCount = 0;
    }

    // Adds a point and makes the curve again. Inlined in ReadCurvePoint, the name is descriptive.
    void AddPoint(const Vector3& point) {
        mPoints.push_back(point);
        std::vector<Vector3> points;
        for (int i = 0; i < (int)mPoints.size(); i++) {
            points.push_back(mPoints[i]);
        }
        const Vector3* data = &points[0];
        SetPoints(data, points.size());
    }

    void SetPoints(const std::vector<Vector3>& points) {  // 0x8048A3A8
        SetPoints(&points[0], points.size());
    }
    void SetPoints(const Vector3* points, int count) {
        Clear();
        mPoints.resize(count);
        for (int i = 0; i < count; i++) {
            mPoints[i] = points[i];
        }
        if (IsValid()) {
            mLength = 0.0f;
            mSegmentCount = (mPoints.size() - 1) / 3;
            mLengths.resize(mSegmentCount);
            for (int i = 0; i < mSegmentCount; i++) {
                mLengths[i] = GetSegmentLength(i);
                mLength += mLengths[i];
            }
        }
    }

    bool IsValid() const {
        int count = mPoints.size();
        if (count < 4) {
            return false;
        }
        return (count - 1) % 3 == 0;
    }

    // Point of a segment, rate 0 to 1.
    Vector3 GetSegmentPoint(int segment, float rate) const {
        const std::vector<Vector3>& points = mPoints;
        float rest = 1.0f - rate;
        int index = segment * 3;
        Vector3 point;
        point = points[index] * rest * rest * rest + points[index + 1] * 3.0f * rate * rest * rest +
                points[index + 2] * 3.0f * rate * rate * rest + points[index + 3] * rate * rate * rate;
        return point;
    }

    float GetSegmentLength(int segment) const {  // 0x8048A968
        float length = 0.0f;
        Vector3 last;
        Vector3 point;
        float rate = 0.0f;
        last = GetSegmentPoint(segment, rate);
        for (int i = 0; i < 64; i++) {
            rate = (i + 1) / 64.0f;
            point = GetSegmentPoint(segment, rate);
            length += point.GetDistance(last);
            last = point;
        }
        return length;
    }

    // Point of the whole curve, rate 0 to 1 (0x8052DADC). Inlined in Event::Manager::GetCurveValue.
    Vector3 GetPosition(float rate) const {
        if (rate <= 0.0f) {
            return mPoints[0];
        }
        if (rate >= 1.0f) {
            return mPoints[mPoints.size() - 1];
        }
        float length = mLength * rate;
        for (int i = 0; i < mSegmentCount; i++) {
            if (length <= mLengths[i]) {
                float segmentRate = length == 0.0f ? 0.0f : length / mLengths[i];
                return GetSegmentPoint(i, segmentRate);
            }
            length -= mLengths[i];
        }
        return constant::VEC3_ZERO;
    }

    // 0x8057C478 adds points to the list itself.
    std::vector<Vector3> mPoints;  // +0x00
    float mLength;                      // +0x0C: of all segments
    std::vector<float> mLengths;        // +0x10: of each segment
    int mSegmentCount;                  // +0x1C
};

}  // namespace atn

#endif  // ATN_BEZIERCUBICCURVE_H
