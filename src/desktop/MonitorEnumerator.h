#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace lwe {

inline constexpr char kSpanMonitorId[] = "span";

struct MonitorInfo {
    HMONITOR handle = nullptr;
    std::string id; // stable identifier (display device path), config.json key
    std::wstring gdiName; // \\.\DISPLAYn: may change from one boot to the next
    std::wstring friendlyName; // EDID name of the monitor ("DELL U2720Q")
    RECT bounds{}; // physical pixels, virtual screen coordinates
    RECT workArea{};
    UINT dpi = 96;
    bool primary = false;

    int Width() const noexcept { return bounds.right - bounds.left; }
    int Height() const noexcept { return bounds.bottom - bounds.top; }
};

// Active screens, main screen first, then sorted from left to right.
// The process being Per-Monitor DPI Aware v2, all coordinates are physical pixels.
std::vector<MonitorInfo> EnumerateMonitors();

// Pseudo screen covering the bounding rectangle of all screens ("span" mode).
MonitorInfo MakeSpanMonitor(const std::vector<MonitorInfo>& monitors);

}  // namespace lwe
