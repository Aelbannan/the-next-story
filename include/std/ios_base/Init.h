#ifndef STD_IOS_BASE_INIT_H
#define STD_IOS_BASE_INIT_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <iostream>
#else

#include "std/ios.h"

// The part of <iostream> that every file gets: the counted initialisers of the standard streams.
namespace std {

static __nInit sStreamInit;
static __wInit sWideStreamInit;

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_IOS_BASE_INIT_H
