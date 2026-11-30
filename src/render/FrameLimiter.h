#pragma once

#include <cstdint>

#include "core/Win32Util.h"

namespace lwe {

// Paces rendering at N frames per second without busy waiting: a high-resolution timer (Windows 10 1803+)
// is waited on with MsgWaitForMultipleObjectsEx, so that messages (tray, notifications)
// are handled immediately and the CPU sleeps between two frames.
class FrameLimiter {
public:
    FrameLimiter();

    void SetTargetFps(uint32_t fps) noexcept;
    uint32_t TargetFps() const noexcept { return fps_; }

    void Reset() noexcept;
    bool IsFrameDue() const noexcept;
    void OnFrameRendered() noexcept;

    // Returns when the next frame is due OR a message arrives in the queue.
    void WaitForFrameOrMessage() const { WaitUntil(next_); }

    // Deadline of the next frame (QueryPerformanceCounter units).
    int64_t NextDeadline() const noexcept { return next_; }
    // Waits until `deadline` (QPC) or a message arrives; allows combining several paces.
    void WaitUntil(int64_t deadline) const;

    bool UsesHighResolutionTimer() const noexcept { return highResolution_; }

private:
    int64_t Now() const noexcept;

    UniqueHandle timer_;
    bool highResolution_ = false;
    int64_t frequency_ = 1;
    int64_t period_ = 1;
    int64_t next_ = 0;
    uint32_t fps_ = 60;
};

}  // namespace lwe
