#pragma once
#ifndef ATN_NATURALCUBICCURVE_H
#define ATN_NATURALCUBICCURVE_H

#include "atn/Vector3.h"
#include "std/vector.h"
#include "atn/MathConstant.h"

namespace atn {

// Cubic polynomial of one coordinate for one piece of the curve, sizeof 0x10 (0x804640E4). The name is in
// LastWorld_tools.rso, which has a vector of them (std::vector<atn::Cubic>); those of the members are descriptive.
struct Cubic {
    Cubic() {}  // 0x8032B314 copies one that has no value

    // Inlined in NaturalCubicCurve::CalcPolynomials; the name is descriptive.
    void Set(float a, float b, float c, float d) {
        mA = a;
        mB = b;
        mC = c;
        mD = d;
    }
    float Calc(float t) const { return ((mD * t + mC) * t + mB) * t + mA; }

    float mA;  // +0x00
    float mB;  // +0x04
    float mC;  // +0x08
    float mD;  // +0x0C
};

// Natural cubic spline through a list of points, sizeof 0x50. The name is in LastWorld_tools.rso; it is this class by
// its contents: NaturalCubicCurve::CalcPolynomials makes such a spline, and it holds the only
// vectors of atn::Cubic. Used by
// gmk::CharaPathMove, gmk::WindyItem, Event::Actor, 0x8032A9F4, 0x80468B68 and 0x80489D08.
// Member names without a source in their comment are descriptive.
class NaturalCubicCurve {
public:
    // Inlined by the classes that own one.
    NaturalCubicCurve() : mPointNum(0), mLength(0.0f) {}

    // Inlined in Em403WarLion::Em403WarLion; the name is descriptive.
    void Clear() {
        mPointNum = 0;
        mLength = 0.0f;
        mFirstPoint = constant::VEC3_ZERO;
        mLastPoint = constant::VEC3_ZERO;
        mCurveX.clear();
        mCurveY.clear();
        mCurveZ.clear();
        mLengths.clear();
    }

    // Builds the curve. Inlined twice in Event::ActionActorPosition::Notify.
    // 0x8032AF90, name descriptive
    void Create(const std::vector<Vector3>& points) { Create(points.size(), &points[0]); }
    void Create(int count, const Vector3* point) {
        mPointNum = count;
        mCurveX.resize(count - 1);
        mCurveY.resize(count - 1);
        mCurveZ.resize(count - 1);
        std::vector<float> x(count);
        std::vector<float> y(count);
        std::vector<float> z(count);
        for (int i = 0; i < count; i++) {
            x[i] = point[i].x;
            y[i] = point[i].y;
            z[i] = point[i].z;
        }
        CalcPolynomials(&x[0], &mCurveX[0]);
        CalcPolynomials(&y[0], &mCurveY[0]);
        CalcPolynomials(&z[0], &mCurveZ[0]);
        mFirstPoint = point[0];
        mLastPoint = point[count - 1];
        mLength = 0.0f;
        mLengths.resize(count - 1);
        for (int i = 0; i < count - 1; i++) {
            mLengths[i] = CalcPieceLength(i);
            mLength += mLengths[i];
        }
    }
    // Fills the polynomials of one coordinate: natural cubic spline through the values.
    void CalcPolynomials(const float* values, Cubic* polynomials) {  // 0x8032B7F0, name descriptive
        std::vector<float> gamma(mPointNum);
        std::vector<float> delta(mPointNum);
        std::vector<float> slope(mPointNum);
        gamma[0] = 0.5f;
        for (int i = 1; i < mPointNum - 1; i++) {
            gamma[i] = 1.0f / (4.0f - gamma[i - 1]);
        }
        gamma[mPointNum - 1] = 1.0f / (2.0f - gamma[mPointNum - 2]);
        delta[0] = 3.0f * (values[1] - values[0]) * gamma[0];
        for (int i = 1; i < mPointNum - 1; i++) {
            delta[i] = (3.0f * (values[i + 1] - values[i - 1]) - delta[i - 1]) * gamma[i];
        }
        delta[mPointNum - 1] = (3.0f * (values[mPointNum - 1] - values[mPointNum - 2]) - delta[mPointNum - 2]) *
                               gamma[mPointNum - 1];
        slope[mPointNum - 1] = delta[mPointNum - 1];
        for (int i = mPointNum - 2; i >= 0; i--) {
            slope[i] = delta[i] - gamma[i] * slope[i + 1];
        }
        for (int i = 0; i < mPointNum - 1; i++) {
            polynomials[i].Set(values[i], slope[i], 3.0f * (values[i + 1] - values[i]) - 2.0f * slope[i] - slope[i + 1],
                               2.0f * (values[i] - values[i + 1]) + slope[i] + slope[i + 1]);
        }
    }
    // Length of a piece, measured in 64 steps.
    float CalcPieceLength(int index) const {  // 0x8032C1EC, name descriptive
        float length = 0.0f;
        Vector3 previous;
        previous.x = mCurveX[index].Calc(0.0f);
        previous.y = mCurveY[index].Calc(0.0f);
        previous.z = mCurveZ[index].Calc(0.0f);
        for (int i = 0; i < 64; i++) {
            float t = (i + 1) / 64.0f;
            Vector3 position;
            position.x = mCurveX[index].Calc(t);
            position.y = mCurveY[index].Calc(t);
            position.z = mCurveZ[index].Calc(t);
            length += (position - previous).GetLength();
            previous = position;
        }
        return length;
    }

    // The next two are inlined at 0x80463FD4 and in three more functions; the names are descriptive.
    // Point of one piece, t from 0 to 1.
    Vector3 GetPiecePosition(int index, float t) const {
        if (index < 0) {
            return mFirstPoint;
        }
        if (index >= mPointNum - 1) {
            return mLastPoint;
        }
        if (mPointNum < 2) {
            return constant::VEC3_ZERO;
        }
        Vector3 result;
        result.x = mCurveX[index].Calc(t);
        result.y = mCurveY[index].Calc(t);
        result.z = mCurveZ[index].Calc(t);
        return result;
    }
    // Point at a part of the length, from 0 to 1.
    Vector3 GetPosition(float rate) const {
        if (rate <= 0.0f) {
            return mFirstPoint;
        }
        if (rate >= 1.0f) {
            return mLastPoint;
        }
        float length = mLength * rate;
        for (int i = 0; i < mPointNum - 1; i++) {
            if (length <= mLengths[i]) {
                return GetPiecePosition(i, 0.0f == length ? 0.0f : length / mLengths[i]);
            }
            length -= mLengths[i];
        }
        return mFirstPoint;
    }

    int mPointNum;              // +0x00, number of points
    float mLength;              // +0x04
    Vector3 mFirstPoint;        // +0x08
    Vector3 mLastPoint;         // +0x14
    std::vector<Cubic> mCurveX;  // +0x20, x of every piece of the curve
    std::vector<Cubic> mCurveY;  // +0x2C
    std::vector<Cubic> mCurveZ;  // +0x38
    std::vector<float> mLengths;  // +0x44, length of every piece
};

}  // namespace atn

#endif  // ATN_NATURALCUBICCURVE_H
