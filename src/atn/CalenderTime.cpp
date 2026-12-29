// The name of the file is descriptive. That of its function is in LastWorld_tools.rso (GetCalenderTime__3atnFv, spelled
// like this) and fits the place between Bgm.cpp and Camera.cpp: the files of atn/ are mostly in alphabetical order.
#include "atn/CalenderTime.h"

namespace atn {

// The present date and time.
OSCalendarTime GetCalenderTime() {
    OSCalendarTime time;
    OSTicksToCalendarTime(OSGetTime(), &time);
    return time;
}

}  // namespace atn
