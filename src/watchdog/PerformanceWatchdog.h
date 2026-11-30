#pragma once

#include <windows.h>

#include <vector>

#include "config/AppConfig.h"
#include "desktop/MonitorEnumerator.h"

namespace lwe {

// Watches, at a low rate (~2 Hz), what makes a wallpaper useless or unwanted:
//   - a fullscreen / borderless application (game, video, presentation) on a given screen;
//   - optionally a maximized window covering the screen;
//   - switching to battery.
// A covered screen is not visible anyway: pausing it costs the user nothing
// and gives the GPU back to the game.
class PerformanceWatchdog {
public:
    // `ignoredWindow`: our own configuration window (must never pause the wallpapers).
    void Update(const PauseRules& rules, const std::vector<MonitorInfo>& monitors, HWND ignoredWindow);

    bool OnBattery() const noexcept { return onBattery_; }
    bool PresentationMode() const noexcept { return presentationMode_; }

    // True when every screen touched by `area` is covered.
    bool IsAreaCovered(const RECT& area) const;
    size_t CoveredMonitorCount() const noexcept { return covered_.size(); }

private:
    bool IsMonitorCovered(const MonitorInfo& monitor, const PauseRules& rules, HWND ignoredWindow) const;

    bool onBattery_ = false;
    bool presentationMode_ = false;
    std::vector<RECT> monitors_;
    std::vector<RECT> covered_;
};

}  // namespace lwe
