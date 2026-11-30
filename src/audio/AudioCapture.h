#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "core/Win32Util.h"
#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

// Captures the sound played by the PC (WASAPI "loopback" on the default audio output) and computes the
// spectrum on a dedicated thread. Only what goes to the speakers: never the microphone, and nothing leaves the
// PC. Automatically follows changes of the default output (headset plugged in, another sound card...).
class AudioCapture {
public:
    AudioCapture();
    ~AudioCapture();
    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;

    // Starts / stops the capture (stopped: no thread, no cost).
    void SetEnabled(bool enabled);
    bool IsEnabled() const noexcept { return thread_.joinable(); }

    // Last computed spectrum (falls back to zero when nothing plays or the capture is stopped).
    void Snapshot(AudioSpectrum& out) const;
    std::wstring DeviceName() const;
    bool IsCapturing() const noexcept { return capturing_; }

    // Diagnostics (--audio-debug): summary of the analyzed signal in the log once per second.
    void SetDebugLogging(bool enabled) noexcept { debug_ = enabled; }
    // Auto gain for quiet sources (see SpectrumAnalyzer::SetAutoGain).
    void SetAutoGain(bool enabled) noexcept { autoGain_ = enabled; }
    // Rhythm analysis: beat sensitivity (0.25 to 2), bass / mid / treble smoothing (ms).
    void SetBeatSensitivity(float sensitivity) noexcept { beatSensitivity_ = sensitivity; }
    void SetSmoothing(float attackMs, float releaseMs) noexcept {
        attackMs_ = attackMs;
        releaseMs_ = releaseMs;
    }

private:
    void ThreadMain();

    std::thread thread_;
    UniqueHandle stopEvent_;
    std::atomic<bool> capturing_{false};
    std::atomic<bool> debug_{false};
    std::atomic<bool> autoGain_{true};
    std::atomic<float> beatSensitivity_{1.0f};
    std::atomic<float> attackMs_{10.0f};
    std::atomic<float> releaseMs_{200.0f};

    mutable std::mutex mutex_;
    AudioSpectrum spectrum_;
    std::wstring deviceName_;
};

}  // namespace lwe
