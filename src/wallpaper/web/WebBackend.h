#pragma once

#include <windows.h>
#include <wrl/client.h>

#include <WebView2.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

// Web wallpaper (HTML / CSS / JS / WebGL) displayed by Microsoft WebView2 in the surface window.
//
// 100% local: the wallpaper folder is served under https://wallpaper.example/ (virtual domain, no
// network request); every other request or navigation is blocked, the browser background
// services are turned off.
//
// API exposed to the page: window.wallEnginePaper
//   .mouse { x, y, nx, ny, inside }   .audio (Float32Array(64))   .audioLevel   .audioBands { bass, mid, treble }
//   .bpm   .beat   .params {...}   .volume  .paused   .media {...}   .system {...}   .theme { dark, accent }
//   .on('mouse' | 'audio' | 'beat' | 'params' | 'pause' | 'media' | 'system' | 'theme', callback)
// The desktop icons capturing the mouse, moves and clicks are also replayed in the page as
// forme d'evenements pointermove / mousemove / mousedown / mouseup / click.
//
// Settings: "properties" section of project.json, e.g.
//   "properties": { "count": { "type": "slider", "label": "Particules", "value": 300, "min": 50, "max": 1000 },
//                   "color": { "type": "color", "value": [0.5, 0.3, 1.0] }, "trails": { "type": "bool", "value": true } }
class WebBackend final : public IWallpaperBackend {
public:
    ~WebBackend() override;

    WallpaperType Type() const noexcept override { return WallpaperType::Web; }

    bool Initialize(const BackendInitContext& context, std::wstring& error) override;
    void Resize(uint32_t width, uint32_t height) override;
    bool Render(ID3D11RenderTargetView* target, const FrameContext& frame) override;
    bool PresentsToSwapChain() const noexcept override { return false; }

    std::vector<ParamDescriptor> Parameters() const override;
    ParamMap ParameterValues() const override;
    void SetParameter(std::string_view name, const ParamValue& value) override;

    void OnPauseChanged(bool paused) override;
    void SetAudioOutput(float volume, bool muted) override;
    uint32_t SystemTopics() const override { return topics_; }
    void PushSystemData(const SystemSnapshot& snapshot) override;
    bool CapturePreview(const std::filesystem::path& file, uint32_t maxWidth) override;
    bool HasFailed(std::wstring& error) const override;

    static bool RuntimeAvailable();

private:
    struct Property {
        ParamDescriptor desc;
        ParamValue value;
    };

    void LoadProperties();
    HRESULT OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* environment);
    HRESULT OnControllerCreated(HRESULT result, ICoreWebView2Controller* controller);
    void Fail(const std::wstring& message);
    void Post(const std::wstring& json);
    void SendParams();
    void SendVolume();
    void ApplyVisibility();
    void UpdateBounds();

    HWND parent_ = nullptr;
    std::filesystem::path folder_;
    std::filesystem::path entry_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment_;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webview_;

    std::vector<Property> properties_;
    bool registered_ = false;  // counted in the shared WebView2 environment
    bool ready_ = false;
    bool failed_ = false;
    std::wstring error_;
    bool paused_ = false;
    float volume_ = 0.5f;
    bool muted_ = false;

    float lastX_ = -1.0f;
    float lastY_ = -1.0f;
    bool lastDown_ = false;
    bool lastInside_ = false;
    uint32_t lastBeatCount_ = UINT32_MAX;
    uint32_t topics_ = 0;            // topics requested by the page (wep.on('media' | 'system'))
    uint64_t sentMediaSerial_ = 0;   // last sends (0: nothing sent since loading)
    uint64_t sentTrackSerial_ = 0;
    uint64_t sentStatsSerial_ = 0;
    uint64_t sentThemeSerial_ = 0;
};

}  // namespace lwe
