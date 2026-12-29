#pragma once
#ifndef ATN_CONSTANTCURVE_H
#define ATN_CONSTANTCURVE_H

#include "atn/Curve.h"

namespace atn {

class ConstantCurve : public Curve {
public:
    ConstantCurve(float value) : mValue(value) {}

    virtual Curve* Integral();
    virtual Curve* Derivative();
    virtual float Eval(float t) const { return mValue; }
    virtual void Scale(float scale) { mValue *= scale; }

private:
    float mValue;
};

}  // namespace atn

#endif  // ATN_CONSTANTCURVE_H
