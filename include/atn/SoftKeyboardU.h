#pragma once
#ifndef ATN_SOFTKEYBOARDU_H
#define ATN_SOFTKEYBOARDU_H

#include "atn/SoftKeyboardBase.h"

namespace atn {

// sizeof 0x24B4, vtable 0x80792D70. The compiler generates the constructor
// (0x80503A1C) and the destructor (0x80503A58).
class SoftKeyboardU : public SoftKeyboardBase<wchar_t, 0> {};

}  // namespace atn

#endif  // ATN_SOFTKEYBOARDU_H
