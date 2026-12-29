#ifndef __MWERKS__
// Found before the header of the host, because this directory is on the include path
#ifdef _MSC_VER
#include <../ucrt/time.h>
#else
#include_next <time.h>
#endif
#else
#pragma once

typedef signed int time_t;

struct tm {
  int tm_sec;
  int tm_min;
  int tm_hour;
  int tm_mday;
  int tm_mon;
  int tm_year;
  int tm_wday;
  int tm_yday;
  int tm_isdst;
};
#endif  // __MWERKS__
