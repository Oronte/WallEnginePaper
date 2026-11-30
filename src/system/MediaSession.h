#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>

#include "core/Win32Util.h"
#include "wallpaper/SystemData.h"

namespace lwe {

// Track now playing through the Windows media controls (GlobalSystemMediaTransportControlsSessionManager,
// C++/WinRT): title, artist, album, cover art, play / pause, position. Local Windows API, no network
// request. Polled once per second on a dedicated (MTA) thread, only when a page subscribes.
class MediaSession {
public:
    MediaSession();
    ~MediaSession();
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;

    void SetEnabled(bool enabled);
    bool IsEnabled() const noexcept { return thread_.joinable(); }

    // Copies the current state; returns its serial number (incremented on every change).
    uint64_t Snapshot(MediaInfo& out) const;

private:
    void ThreadMain();

    std::thread thread_;
    UniqueHandle stopEvent_;
    mutable std::mutex mutex_;
    MediaInfo info_;
    uint64_t serial_ = 0;
};

}  // namespace lwe
