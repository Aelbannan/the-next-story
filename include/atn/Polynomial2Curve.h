#pragma once
#ifndef ATN_POLYNOMIAL2CURVE_H
#define ATN_POLYNOMIAL2CURVE_H

#include "atn/Curve.h"

namespace atn {

class Polynomial2Curve : public Curve {
public:
    Polynomial2Curve(float a, float b, float c) : mA(a), mB(b), mC(c) {}

    virtual Curve* Integral();
    virtual Curve* Derivative();
    virtual float Eval(float t) const { return mA * (t * t) + mB * t + mC; }
    virtual void Scale(float scale) {
        mA *= scale;
        mB *= scale;
        mC *= scale;
    }

private:
    float mA;
    float mB;
    float mC;
};

}  // namespace atn

#endif  // ATN_POLYNOMIAL2CURVE_H
