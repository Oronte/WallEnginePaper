#pragma once

#include <windows.h>
#include <pdh.h>

namespace lwe {

// GPU usage of this process (Windows "GPU Engine" counters, like Task Manager):
// 3D engines (rendering, compositions) and video decode. Used for measurements (--gpu-timing); a shared
// GPU makes D3D timestamps useless for this (they include the work of other applications).
class GpuUsage {
public:
    ~GpuUsage() { Stop(); }
    bool Start();
    void Stop();
    bool IsRunning() const noexcept { return query_ != nullptr; }

    // Percentages since the previous sample (-1 when unavailable).
    void Sample(double& render3d, double& videoDecode);

private:
    PDH_HQUERY query_ = nullptr;
    PDH_HCOUNTER render_ = nullptr;
    PDH_HCOUNTER decode_ = nullptr;
};

}  // namespace lwe
