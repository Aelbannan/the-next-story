#include "atn/SinusCurve.h"
#include "atn/CosinusCurve.h"
#include "atn/ConstantCurve.h"
#include "atn/Polynomial1Curve.h"
#include "atn/Polynomial2Curve.h"

#include "MemoryTag.h"

namespace atn {


Curve* SinusCurve::Integral() {
    mIntegral.reset(new (MEMORY_TAG_1, "", "", 0) CosinusCurve(-mAmplitude / mFrequency, mFrequency, mPhase));
    return mIntegral.get();
}

Curve* SinusCurve::Derivative() {
    // BUG: mAmplitude is left out.
    mDerivative.reset(new (MEMORY_TAG_1, "", "", 0) CosinusCurve(mFrequency, mFrequency, mPhase));
    return mDerivative.get();
}


Curve* CosinusCurve::Integral() {
    mIntegral.reset(new (MEMORY_TAG_1, "", "", 0) SinusCurve(mAmplitude / mFrequency, mFrequency, mPhase));
    return mIntegral.get();
}

Curve* CosinusCurve::Derivative() {
    // BUG: mAmplitude is left out.
    mDerivative.reset(new (MEMORY_TAG_1, "", "", 0) SinusCurve(-mFrequency, mFrequency, mPhase));
    return mDerivative.get();
}


Curve* ConstantCurve::Integral() {
    mIntegral.reset(new (MEMORY_TAG_1, "", "", 0) Polynomial1Curve(mValue, 0.0f));
    return mIntegral.get();
}

Curve* ConstantCurve::Derivative() {
    mDerivative.reset(new (MEMORY_TAG_1, "", "", 0) ConstantCurve(0.0f));
    return mDerivative.get();
}


Curve* Polynomial1Curve::Integral() {
    mIntegral.reset(new (MEMORY_TAG_1, "", "", 0) Polynomial2Curve(mA / 2.0f, mB, 0.0f));
    return mIntegral.get();
}

Curve* Polynomial1Curve::Derivative() {
    mDerivative.reset(new (MEMORY_TAG_1, "", "", 0) ConstantCurve(mA));
    return mDerivative.get();
}


Curve* Polynomial2Curve::Integral() {
    // There is no curve of the third degree.
    mIntegral.reset(new (MEMORY_TAG_1, "", "", 0) ConstantCurve(0.0f));
    return mIntegral.get();
}

Curve* Polynomial2Curve::Derivative() {
    mDerivative.reset(new (MEMORY_TAG_1, "", "", 0) Polynomial1Curve(mA / 2.0f, mB));  // BUG: 2 * mA was meant
    return mDerivative.get();
}

}  // namespace atn
