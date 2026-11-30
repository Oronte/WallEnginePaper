#pragma once

#include <windows.h>
#include <d3d11.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "config/AppConfig.h"
#include "wallpaper/SystemData.h"

namespace lwe {

class RenderDevice;

inline constexpr size_t kAudioBandCount = 64;

// Spectre audio normalise [0, 1] (64 bandes logarithmiques) + niveau global + analyse rythmique.
struct AudioSpectrum {
    std::array<float, kAudioBandCount> bands{};
    float level = 0.0f;
    // Frequency zones (~20-250 Hz, 250 Hz-4 kHz, 4-16 kHz), smoothed (adjustable attack / release).
    float bass = 0.0f;
    float mid = 0.0f;
    float treble = 0.0f;
    float beat = 0.0f;       // 1 on the beat, decays until the next one
    float bpm = 0.0f;        // tempo estime (0 = inconnu)
    float beatTime = 1e6f;   // seconds since the last beat
    uint32_t beatCount = 0;  // incremented on every beat (edge detection)
    // Recent waveform (~21 ms), 0.5 = silence: row 1 of the shaders' audio texture.
    std::array<float, kAudioBandCount> waveform = MakeSilentWaveform();

    static std::array<float, kAudioBandCount> MakeSilentWaveform() noexcept {
        std::array<float, kAudioBandCount> silent{};
        silent.fill(0.5f);
        return silent;
    }
};

// Pointer state seen from a given surface (computed by MonitorContext from InputForwarder).
struct MouseState {
    float x = 0.0f;  // render pixels, bottom-left origin (Shadertoy convention)
    float y = 0.0f;
    float clickX = 0.0f;  // position of the last left click on the desktop
    float clickY = 0.0f;
    bool inside = false;   // cursor on this screen
    bool pressed = false;  // primary button held on the desktop (not on another window)
    float normX = 0.0f;    // [-1, 1], 0 = screen center, y up
    float normY = 0.0f;
    float parallaxX = 0.0f;  // normX/normY smoothed (inertia) for the parallax
    float parallaxY = 0.0f;
};

struct FrameContext {
    double time = 0.0;  // seconds since start (wall clock, pauses excluded)
    float deltaTime = 0.0f;
    uint64_t frameIndex = 0;
    float frameRate = 60.0f;  // FPS cible
    uint32_t width = 0;       // render size (back buffer pixels)
    uint32_t height = 0;
    MouseState mouse;
    const AudioSpectrum* audio = nullptr;
};

enum class ParamKind : uint8_t { Float, Bool, Color, Choice };

// Parameter exposed to the UI (slider, checkbox, color picker).
struct ParamDescriptor {
    std::string name;
    std::string label;
    ParamKind kind = ParamKind::Float;
    ParamValue defaultValue = 0.0f;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    std::vector<std::string> options;  // ParamKind::Choice : libelles, valeur = index (float)
};

struct BackendInitContext {
    RenderDevice& device;
    HWND surfaceWindow;  // desktop child window (WebView2 attaches to it)
    uint32_t width;
    uint32_t height;
    const WallpaperDesc& desc;
    float volume = 0.5f;  // audio output of video / web wallpapers
    bool muted = false;
};

// Contract shared by every wallpaper type. A backend belongs to a single surface
// (one screen, or all screens in Span mode) and lives on the UI/render thread.
class IWallpaperBackend {
public:
    virtual ~IWallpaperBackend() = default;

    virtual WallpaperType Type() const noexcept = 0;

    virtual bool Initialize(const BackendInitContext& context, std::wstring& error) = 0;
    virtual void Resize(uint32_t width, uint32_t height) = 0;

    // Draws a frame into `target` (back buffer of the surface swap chain).
    // Returns false when nothing changed since the previous frame (still image, video without a new
    // frame...): the surface then skips Present and the screen keeps the last image, at no cost.
    // The first call after Initialize/Resize must always draw.
    virtual bool Render(ID3D11RenderTargetView* target, const FrameContext& frame) = 0;

    // The next Render must draw even if nothing changed (target change: transition, effects).
    virtual void Invalidate() {}

    // false: the backend displays its content itself (e.g. WebView2); the surface does no Present.
    virtual bool PresentsToSwapChain() const noexcept { return true; }

    virtual std::vector<ParamDescriptor> Parameters() const = 0;
    virtual ParamMap ParameterValues() const = 0;
    virtual void SetParameter(std::string_view name, const ParamValue& value) = 0;

    virtual void OnPauseChanged(bool /*paused*/) {}
    virtual void ReleaseNonCriticalResources() {}

    // Called ~once per second when not paused: hot reload, light background tasks.
    virtual void MaintenanceTick() {}

    // Global volume / mute (Settings > Audio), for wallpapers that make sound.
    virtual void SetAudioOutput(float /*volume*/, bool /*muted*/) {}

    // System data (now playing, statistics, theme): topics requested by the wallpaper (SystemTopic),
    // then a snapshot pushed once per second (the theme is always provided).
    virtual uint32_t SystemTopics() const { return 0; }
    // Wallpapers that display themselves (web): asynchronous PNG capture of their content (--capture).
    virtual bool CapturePreview(const std::filesystem::path& /*file*/, uint32_t /*maxWidth*/) { return false; }
    virtual void PushSystemData(const SystemSnapshot& /*snapshot*/) {}

    // Asynchronous failure (unreadable video file, missing WebView2 runtime...): the application then
    // replaces the wallpaper with the fallback shader.
    virtual bool HasFailed(std::wstring& /*error*/) const { return false; }
};

}  // namespace lwe
