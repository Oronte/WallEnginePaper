#pragma once

#include <optional>
#include <string>

#include "config/AppConfig.h"
#include "control/SunTimes.h"

namespace lwe {

// Moment and context for evaluating the schedule (provided by the application; pure logic, tested).
struct ScheduleContext {
    int year = 2026;
    int month = 1;
    int day = 1;
    double minutesOfDay = 0.0;     // local time, minutes since midnight
    double utcOffsetHours = 0.0;   // local offset of the day (daylight saving included)
    bool lightTheme = false;       // Windows apps theme
};

struct ScheduleDecision {
    WallpaperRef wallpaper;   // empty: nothing to impose (no slot covers this moment)
    std::string reason;       // "plage 07:00-19:00", "jour", "nuit", "theme clair"...
};

// Wallpaper imposed by the schedule at this moment, according to the chosen mode.
ScheduleDecision EvaluateSchedule(const ScheduleSettings& schedule, const ScheduleContext& context);

// Time slot containing this moment (end excluded; a slot whose end precedes its start goes past midnight).
bool SlotContains(const TimeSlot& slot, double minutesOfDay) noexcept;

// "07:30"; "24:00" for the end of the day.
std::string FormatMinutes(double minutes);

}  // namespace lwe
