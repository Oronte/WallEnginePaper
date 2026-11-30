#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace lwe {

// System data exposed to (web) wallpapers: now playing, statistics, Windows theme.
// Collected locally, only when a page subscribes (wep.on('media' | 'system')).

enum SystemTopic : uint32_t {
    kTopicMedia = 1u << 0,
    kTopicSystem = 1u << 1,
};

struct MediaInfo {
    bool available = false;  // an application exposes a media session
    std::wstring title;
    std::wstring artist;
    std::wstring album;
    std::wstring app;       // application identifier (e.g. Spotify.exe)
    bool playing = false;
    double positionSeconds = 0.0;
    double durationSeconds = 0.0;
    std::string artworkDataUrl;  // "data:image/png;base64,..." ("" when there is no cover art)
    uint64_t trackSerial = 0;    // changes with the track (the cover art is only sent again at that moment)
};

struct SystemStatsInfo {
    float cpuPercent = 0.0f;
    float ramPercent = 0.0f;
    double ramUsedGb = 0.0;
    double ramTotalGb = 0.0;
    float gpuPercent = -1.0f;  // -1 : indisponible (compteurs PDH absents)
    double vramUsedGb = -1.0;  // dedicated video memory in use (whole system), -1 when unknown
    double vramTotalGb = 0.0;
    int batteryPercent = -1;   // -1: no battery
    bool charging = false;
};

struct ThemeInfo {
    bool dark = true;
    std::array<float, 4> accent{0.55f, 0.38f, 1.0f, 1.0f};
};

// Snapshot pushed to the backends once per second; serial numbers avoid useless sends.
struct SystemSnapshot {
    const MediaInfo* media = nullptr;
    uint64_t mediaSerial = 0;
    const SystemStatsInfo* stats = nullptr;
    uint64_t statsSerial = 0;
    ThemeInfo theme;
    uint64_t themeSerial = 0;
};

}  // namespace lwe
