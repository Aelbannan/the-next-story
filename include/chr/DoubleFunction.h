#pragma once
#ifndef CHR_DOUBLEFUNCTION_H
#define CHR_DOUBLEFUNCTION_H

#include <boost/function.hpp>

namespace chr {

// Calls two functions one after the other, sizeof 0x28. Used by the GetNextFunc at 0x8019C234 and 0x801AEA04.
// The name is in the type information of the game (0x8077ED78).
class DoubleFunction {
public:
    DoubleFunction(boost::function<void()> first, boost::function<void()> second)  // 0x8019C8A8
        : mFirst(first), mSecond(second) {}

    void operator()() {
        mFirst();
        mSecond();
    }

private:
    boost::function<void()> mFirst;   // +0x00
    boost::function<void()> mSecond;  // +0x14
};

}  // namespace chr

#endif  // CHR_DOUBLEFUNCTION_H
