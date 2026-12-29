#ifndef STD_IOS_BASE_INIT_H
#define STD_IOS_BASE_INIT_H

#include "std/ios.h"

// The part of <iostream> that every file gets: the counted initialisers of the standard streams.
namespace std {

static __nInit sStreamInit;
static __wInit sWideStreamInit;

}  // namespace std

#endif  // STD_IOS_BASE_INIT_H
