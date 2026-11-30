#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "config/AppConfig.h"
#include "core/Win32Util.h"
#include "desktop/MonitorEnumerator.h"
#include "input/InputForwarder.h"
#include "render/RenderTexture.h"
#include "render/TransitionRenderer.h"
#include "render/EffectsRenderer.h"
#include "render/HdrOutput.h"
#include "effects/Interaction.h"
#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

class DesktopHost;
class RenderDevice;

struct FrameTiming {
    double seconds = 0.0;
    float deltaSeconds = 0.0f;
    uint64_t frameIndex = 0;
    float targetFps = 60.0f;
};

enum class SurfaceStatus { Presented, Skipped, DeviceLost, Error };

// Transition requested on a wallpaper change (type already resolved: never Random).
struct TransitionRequest {
    TransitionType type = TransitionType::Fade;
    float seconds = 0.0f;  // 0 = coupe nette
    float seed = 0.0f; // [0, 1]: wipe direction, dissolve pattern
};

// A render surface = a child window in the wallpaper layer + its DXGI swap chain
// + the wallpaper backend drawing into it. One per screen (or a single one in Span mode).
class MonitorContext {
public:
    MonitorContext(RenderDevice& device, const DesktopHost& host, HINSTANCE instance, MonitorInfo info);
    ~MonitorContext();
    MonitorContext(const MonitorContext&) = delete;
    MonitorContext& operator=(const MonitorContext&) = delete;

    // hdrRequested: scRGB FP16 output when the screen is in HDR (forceHdr: even in SDR, for tests).
    bool Create(float renderScale, bool hdrRequested, std::wstring& error, bool forceHdr = false);
    const DisplayColorInfo& DisplayColor() const noexcept { return color_; }
    bool HdrActive() const noexcept { return hdrActive_; }

    // With a transition: the old backend keeps being rendered (the "from" texture) until the end of the
    // fade, then it is released. Without a transition, or when either wallpaper displays itself (web), hard cut.
    void AttachBackend(std::unique_ptr<IWallpaperBackend> backend, WallpaperDesc desc,
                       const TransitionRequest& transition = {});
    bool InTransition() const noexcept { return outgoing_ != nullptr; }

    // Post effects, particles and mouse interaction of the displayed wallpaper (none active: no cost).
    void SetEffects(const EffectSettings& effects);
    IWallpaperBackend* Backend() const noexcept { return backend_.get(); }
    const WallpaperDesc& Desc() const noexcept { return desc_; }

    const MonitorInfo& Info() const noexcept { return info_; }
    HWND Window() const noexcept { return window_; }
    uint32_t BufferWidth() const noexcept { return bufferWidth_; }
    uint32_t BufferHeight() const noexcept { return bufferHeight_; }
    bool UsesFlipModel() const noexcept { return flipModel_; }

    void UpdatePointer(const GlobalPointerState& pointer, float deltaSeconds);
    // Reduced motion (accessibility): the parallax stays centered.
    void SetParallaxEnabled(bool enabled) noexcept { parallaxEnabled_ = enabled; }
    SurfaceStatus RenderFrame(const FrameTiming& timing, const AudioSpectrum& audio);
    void Show();

    // `globalPause`: manual pause, display off, battery...; `autoPause`: this screen is covered
    // by a fullscreen application (PerformanceWatchdog). The backend is only notified on changes.
    void SetPaused(bool globalPause, bool autoPause);
    bool IsPaused() const noexcept { return paused_; }
    bool IsAutoPaused() const noexcept { return autoPaused_; }

    void MaintenanceTick();

    // Saves the next wallpaper frame as PNG (--capture), scaled down to maxWidth pixels wide.
    void RequestCapture(std::filesystem::path file, uint32_t maxWidth);

private:
    void ComputeBufferSize(float renderScale);
    bool CreateSwapChain(std::wstring& error);
    HRESULT TryCreateSwapChain(DXGI_SWAP_EFFECT effect, UINT bufferCount);
    bool PrepareTransition();
    // Final image target: the swap chain, or the SDR texture converted to scRGB afterwards.
    ID3D11RenderTargetView* FinalTarget() const noexcept { return hdrActive_ ? sdrTexture_.rtv.Get() : renderTarget_.Get(); }
    void ProbeHdrConversion();
    void EndTransition();

    RenderDevice& device_;
    const DesktopHost& host_;
    HINSTANCE instance_;
    MonitorInfo info_;

    HWND window_ = nullptr;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> renderTarget_;
    UniqueHandle frameLatencyWaitable_; // signaled when the swap chain can accept a new frame
    uint32_t bufferWidth_ = 1;
    uint32_t bufferHeight_ = 1;
    bool flipModel_ = false;

    std::unique_ptr<IWallpaperBackend> backend_;
    WallpaperDesc desc_;

    // Transition in progress (outgoing_ != nullptr).
    std::unique_ptr<IWallpaperBackend> outgoing_;
    TransitionRequest transition_;
    float transitionElapsed_ = 0.0f;
    uint32_t transitionFrames_ = 0;
    RenderTexture fromTexture_;
    RenderTexture toTexture_;
    std::unique_ptr<TransitionRenderer> transitionRenderer_;
    MouseState mouse_;

    bool latencyTokenHeld_ = false;
    bool parallaxEnabled_ = true;
    // Effects (effectsOn_: textures ready and at least one effect active).
    EffectSettings effects_;
    std::unique_ptr<EffectsRenderer> effectsRenderer_;
    bool effectsOn_ = false;
    float effectsTime_ = 0.0f;
    RippleSet ripples_;
    CursorTrail trail_;
    bool PrepareEffects();

    DisplayColorInfo color_;
    bool hdrActive_ = false;
    bool hdrProbe_ = false;
    RenderTexture sdrTexture_;
    std::unique_ptr<HdrConverter> hdrConverter_;

    std::filesystem::path capturePath_;
    uint32_t captureWidth_ = 0;
    bool paused_ = false;
    bool autoPaused_ = false;
    bool occluded_ = false;
    double lastOcclusionTest_ = 0.0;
    bool presentErrorLogged_ = false;
};

}  // namespace lwe
