#pragma once

// How often the display of the game retraces: 60000 times in 1001 seconds.

#include <cstdint>

namespace tns {

constexpr int64_t RETRACE_PERIOD_NS = 1000000000LL * 1001 / 60000;
constexpr double RETRACE_PERIOD = 1e9 * 1001 / 60000; // in nanoseconds, not rounded

} // namespace tns
