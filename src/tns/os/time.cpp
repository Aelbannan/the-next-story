// The time base (OSTime.h): ticks of a quarter of the bus clock since the start
// of the year 2000, in local time.

#include "os_internal.hpp"

#include <chrono>
#include <ctime>

using tns::os::TICKS_PER_SEC;

namespace {

constexpr s64 SECS_PER_DAY = 24 * 60 * 60;

s64 floorDiv(s64 a, s64 b) { return a / b - (a % b < 0 ? 1 : 0); }

// Days from 2000-01-01 to the first of March of the given year. Counting years
// from March puts the leap day last.
s64 daysToMarch(s64 year) {
    return year * 365 + floorDiv(year, 4) - floorDiv(year, 100) +
           floorDiv(year, 400) - 730425;
}

s64 secondsToTicks(std::chrono::nanoseconds time) {
    const s64 nsec = time.count();
    return nsec / 1000000000 * TICKS_PER_SEC +
           nsec % 1000000000 * TICKS_PER_SEC / 1000000000;
}

// The local time now, in ticks since 2000.
s64 wallClockTicks() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t secs = std::chrono::system_clock::to_time_t(now);

    std::tm local = {};
#if defined(_WIN32)
    localtime_s(&local, &secs);
#else
    localtime_r(&secs, &local);
#endif

    const s64 year = local.tm_year + 1900;
    // From the first of March of the previous year to the first of January
    const s64 days = daysToMarch(year - 1) + 306 + local.tm_yday;
    const s64 localSecs = days * SECS_PER_DAY + local.tm_hour * 3600 +
                          local.tm_min * 60 + local.tm_sec;

    const auto fraction = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now - std::chrono::system_clock::from_time_t(secs));
    return localSecs * TICKS_PER_SEC + secondsToTicks(fraction);
}

s64 steadyTicks() {
    return secondsToTicks(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()));
}

} // namespace

extern "C" {

// Starts at the wall clock and then only goes forward.
s64 OSGetTime(void) {
    static const s64 offset = wallClockTicks() - steadyTicks();
    return offset + steadyTicks();
}

OSTick OSGetTick(void) { return static_cast<OSTick>(OSGetTime()); }

void OSTicksToCalendarTime(s64 time, OSCalendarTime* cal) {
    const s64 secs = floorDiv(time, TICKS_PER_SEC);
    const s64 usecs = (time - secs * TICKS_PER_SEC) * 1000000 / TICKS_PER_SEC;
    const s64 days = floorDiv(secs, SECS_PER_DAY);
    const s32 secOfDay = static_cast<s32>(secs - days * SECS_PER_DAY);

    cal->usec = static_cast<s32>(usecs % 1000);
    cal->msec = static_cast<s32>(usecs / 1000);
    cal->sec = secOfDay % 60;
    cal->min = secOfDay / 60 % 60;
    cal->hour = secOfDay / 3600;
    // 2000-01-01 was a Saturday
    cal->wday = static_cast<s32>(days + 6 - floorDiv(days + 6, 7) * 7);

    // The year whose first of March is the last one not after the day. The
    // estimate is at most one year off.
    s64 year = 2000 + floorDiv(days * 400, 146097);
    while (daysToMarch(year + 1) <= days) {
        year++;
    }
    while (daysToMarch(year) > days) {
        year--;
    }

    // 153 days in each run of five months, starting with March
    const s32 dayOfYear = static_cast<s32>(days - daysToMarch(year));
    const s32 month = (dayOfYear * 5 + 2) / 153;
    cal->mday = dayOfYear - (month * 153 + 2) / 5 + 1;
    cal->mon = month < 10 ? month + 2 : month - 10;
    if (month >= 10) {
        year++;
    }
    cal->year = static_cast<s32>(year);
    cal->yday = static_cast<s32>(days - (daysToMarch(year - 1) + 306));
}

// The fields may be out of their range, the month as well.
s64 OSCalendarTimeToTicks(const OSCalendarTime* cal) {
    const s64 monthsFromMarch = static_cast<s64>(cal->mon) - 2;
    const s64 year = cal->year + floorDiv(monthsFromMarch, 12);
    const s64 month = monthsFromMarch - floorDiv(monthsFromMarch, 12) * 12;
    const s64 days = daysToMarch(year) + (month * 153 + 2) / 5 + cal->mday - 1;

    const s64 secs = days * SECS_PER_DAY + static_cast<s64>(cal->hour) * 3600 +
                     static_cast<s64>(cal->min) * 60 + cal->sec;
    const s64 usecs = static_cast<s64>(cal->msec) * 1000 + cal->usec;
    return secs * TICKS_PER_SEC + usecs * (TICKS_PER_SEC / 125000) / 8;
}

} // extern "C"
