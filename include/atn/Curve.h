#pragma once
#ifndef ATN_CURVE_H
#define ATN_CURVE_H

#include "boost/scoped_ptr.hpp"

namespace atn {

// Function of one variable. The members come before the vtable pointer (+0x08); the destructor (0x8005C594) is not
// virtual.
class Curve {
public:
    Curve() {}

protected:
    // Both keep the last result of the function with the same name.
    boost::scoped_ptr<Curve> mIntegral;    // +0x00
    boost::scoped_ptr<Curve> mDerivative;  // +0x04

public:
    virtual Curve* Integral() = 0;
    virtual Curve* Derivative() = 0;
    virtual float Eval(float t) const = 0;
    virtual void Scale(float scale) = 0;

    // Integral between two values (0x8048A2BC). The name is descriptive.
    float GetArea(float from, float to) {
        Curve* integral = Integral();
        float start = integral->Eval(from);
        return integral->Eval(to) - start;
    }
};

}  // namespace atn

#endif  // ATN_CURVE_H
