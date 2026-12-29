#pragma once
#ifndef ATN_CALENDERTIME_H
#define ATN_CALENDERTIME_H

#include <revolution/os/OSTime.h>

namespace atn {

// 0x8004B20C: the present date and time. The name is in LastWorld_tools.rso (GetCalenderTime__3atnFv).
OSCalendarTime GetCalenderTime();

}  // namespace atn

#endif  // ATN_CALENDERTIME_H
