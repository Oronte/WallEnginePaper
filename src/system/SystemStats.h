#pragma once

#include <windows.h>
#include <pdh.h>

#include <cstdint>

#include "wallpaper/SystemData.h"

struct IDXGIAdapter;

namespace lwe {

// System statistics for web wallpapers (wep.system): CPU (GetSystemTimes), RAM (GlobalMemoryStatusEx),
// GPU and video memory (PDH "GPU Engine" / "GPU Adapter Memory" counters), battery. Sampled once
// per second on the main thread, only when a page subscribes; Stop() releases everything.
class SystemStats {
public:
    ~SystemStats() { Stop(); }

    // `adapter` (optional): size of the dedicated video memory.
    void Start(IDXGIAdapter* adapter);
    void Stop();
    bool IsRunning() const noexcept { return running_; }

    // New sample (deltas since the previous one).
    void Sample(SystemStatsInfo& out);

private:
    bool running_ = false;
    uint64_t lastIdle_ = 0;
    uint64_t lastTotal_ = 0;
    PDH_HQUERY query_ = nullptr;
    PDH_HCOUNTER gpuCounter_ = nullptr;
    PDH_HCOUNTER vramCounter_ = nullptr;
    double vramTotalGb_ = 0.0;
};

}  // namespace lwe
