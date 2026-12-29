#pragma once

// The types of the SDK: src/tns/os writes all of them, so smaller ones would overflow
#include <revolution/os/OSThread.h>

#include "os.h"

#define OSMillisecondsToTicks(msec) ((msec) * (OS_TIMER_CLOCK / 1000))
#define OSSleepMilliseconds(msec)                                              \
  OSSleepTicks(OSMillisecondsToTicks((OSTime)msec))
