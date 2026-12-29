#pragma once
#ifndef GAMEUIINLINE_H
#define GAMEUIINLINE_H

#include "GameUI.h"

// Every file that calls GameUI::Order() has to include this header instead of GameUI.h: compilers that inline all calls
// leave no function behind for the others to link to. The name of this header is descriptive.
inline GameUI* GameUI::Order() { return instance_; }

#endif  // GAMEUIINLINE_H
