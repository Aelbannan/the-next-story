#pragma once
#ifndef ATN_SINUSCURVE_H
#define ATN_SINUSCURVE_H
#include "atn/Curve.h"
#include <math.h>

namespace atn {
class SinusCurve : public Curve {
public:
    SinusCurve(float amplitude, float frequency, float phase)
        : mAmplitude(amplitude), mFrequency(frequency), mPhase(phase) {}
    virtual Curve* Integral();
    virtual Curve* Derivative();
    virtual float Eval(float t) const { return mAmplitude * (float)sin(mFrequency * t + mPhase); }
    virtual void Scale(float scale) { mAmplitude *= scale; }
private:
    float mAmplitude;
    float mFrequency;
    float mPhase;
};

}  // namespace atn
#endif  // ATN_SINUSCURVE_H
