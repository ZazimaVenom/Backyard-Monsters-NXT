#pragma once

#include <cmath>
#include <ctime>
#include <limits>

/** Calendar events follow the host operating system's local civil time.
 * The host supplies Unix time. No player clock, frame counter or saved uptime
 * participates in scheduling. Calendar-day arithmetic preserves local opening
 * hours across daylight-saving changes; never add 86400 for a civil day. */
namespace BYMEventCalendar
{
    struct FWindow
    {
        bool Valid = false, Enabled = false, Active = false;
        double Now = 0, Start = 0, End = 0, NextStart = 0;
    };

    inline bool LocalTime(std::time_t Time, std::tm& Out)
    {
#if defined(_WIN32)
        return ::localtime_s(&Out, &Time) == 0;
#else
        return ::localtime_r(&Time, &Out) != nullptr;
#endif
    }

    inline bool CivilTime(std::tm Value, double& Out)
    {
        Value.tm_isdst = -1;
        const std::time_t Time = std::mktime(&Value);
        if (Time == static_cast<std::time_t>(-1)) return false;
        Out = static_cast<double>(Time);
        return std::isfinite(Out) && Out >= 0;
    }

    // Weekday uses Monday=0 ... Sunday=6. Six calendar days is the original
    // Creature Carnage run; the remaining day announces the following run.
    inline FWindow Resolve(double HostUnixNow, bool Enabled, int StartWeekday, int StartHour, int DurationDays)
    {
        FWindow W; W.Now = HostUnixNow; W.Enabled = Enabled;
        if (!std::isfinite(HostUnixNow) || HostUnixNow < 0 || HostUnixNow > 4102444799.
            || StartWeekday < 0 || StartWeekday > 6 || StartHour < 0 || StartHour > 23
            || DurationDays < 1 || DurationDays > 6
            || HostUnixNow > static_cast<double>((std::numeric_limits<std::time_t>::max)())) return W;
        std::tm Today{};
        if (!LocalTime(static_cast<std::time_t>(std::floor(HostUnixNow)), Today)) return W;
        std::tm Start = Today;
        const int MondayWeekday = (Today.tm_wday + 6) % 7;
        Start.tm_mday -= (MondayWeekday - StartWeekday + 7) % 7;
        Start.tm_hour = StartHour; Start.tm_min = 0; Start.tm_sec = 0;
        if (!CivilTime(Start, W.Start)) return W;
        if (W.Start > HostUnixNow)
        {
            Start.tm_mday -= 7;
            if (!CivilTime(Start, W.Start)) return W;
        }
        std::tm End = Start, Next = Start;
        End.tm_mday += DurationDays; Next.tm_mday += 7;
        if (!CivilTime(End, W.End) || !CivilTime(Next, W.NextStart)
            || W.End <= W.Start || W.NextStart <= W.End || HostUnixNow >= W.NextStart) return W;
        W.Valid = true;
        W.Active = Enabled && HostUnixNow >= W.Start && HostUnixNow < W.End;
        return W;
    }

    inline bool FormatLocal(double UnixTime, char* Out, std::size_t Capacity)
    {
        if (!Out || Capacity == 0) return false;
        Out[0] = '\0';
        if (!std::isfinite(UnixTime) || UnixTime < 0 || UnixTime > 4102444799.) return false;
        std::tm Local{};
        return LocalTime(static_cast<std::time_t>(UnixTime), Local)
            && std::strftime(Out, Capacity, "%Y-%m-%d %H:%M", &Local) > 0;
    }
}
