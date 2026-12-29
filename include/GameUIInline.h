#pragma once
#ifndef GAMEUIINLINE_H
#define GAMEUIINLINE_H

#include "GameUI.h"

// Not in GameUI.h: SkillEffectManager.cpp calls the function three times (0x8059BF4C, 0x8059BFC0, 0x8059C038) where it
// has room to inline it, so it does not see the body. That the body stood in a header of its own is inferred; the name
// of this header is descriptive.
inline GameUI* GameUI::Order() { return instance_; }

#endif  // GAMEUIINLINE_H
