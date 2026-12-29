#pragma once
#ifndef ATN_POLYNOMIAL1CURVE_H
#define ATN_POLYNOMIAL1CURVE_H

#include "atn/Curve.h"

namespace atn {

class Polynomial1Curve : public Curve {
public:
    Polynomial1Curve(float a, float b) : mA(a), mB(b) {}

    virtual Curve* Integral();
    virtual Curve* Derivative();
    virtual float Eval(float t) const { return mA * t + mB; }
    virtual void Scale(float scale) {
        mA *= scale;
        mB *= scale;
    }

private:
    float mA;
    float mB;
};

}  // namespace atn

#endif  // ATN_POLYNOMIAL1CURVE_H
