#pragma once
#ifndef ATN_STATECONVERT_H
#define ATN_STATECONVERT_H

#include <revolution/GX.h>

GXCompare ToGXCompare(int func);        // 0x800D1C60, name descriptive: comparison of the exporter to the one of the GX
GXBlendFactor ToGXBlendFactor(int factor);  // 0x800D1CD4, name descriptive: the same for a blend factor

#endif  // ATN_STATECONVERT_H
