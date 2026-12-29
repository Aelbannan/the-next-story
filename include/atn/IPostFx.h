#pragma once
#ifndef ATN_IPOSTFX_H
#define ATN_IPOSTFX_H

#include "atn/IRender.h"

namespace atn {

// Base of the effects of the PostFxManager. The name is in the type information (0x80778D30).
class IPostFx : public IRender {};

}  // namespace atn

#endif  // ATN_IPOSTFX_H
