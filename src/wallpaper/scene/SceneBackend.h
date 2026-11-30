#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

#include "wallpaper/IWallpaperBackend.h"
#include "wallpaper/media/MediaCompositor.h"
#include "wallpaper/scene/GifAnimation.h"

namespace lwe {

// "Image" wallpaper: PNG, JPEG, BMP, WebP (first frame) or animated GIF, with mouse parallax.
// A still image is only redrawn when the parallax or a setting changes: almost free.
// With a depth map next to it (photo_depth.png), 2.5D parallax: each plane moves according to its distance.
class SceneBackend final : public IWallpaperBackend {
public:
    WallpaperType Type() const noexcept override { return WallpaperType::Scene; }

    bool Initialize(const BackendInitContext& context, std::wstring& error) override;
    void Resize(uint32_t width, uint32_t height) override;
    bool Render(ID3D11RenderTargetView* target, const FrameContext& frame) override;

    std::vector<ParamDescriptor> Parameters() const override;
    ParamMap ParameterValues() const override;
    void SetParameter(std::string_view name, const ParamValue& value) override;
    void Invalidate() override { dirty_ = true; }

private:
    void UploadGifCanvas();
    bool LoadDepth(std::wstring& error);
    bool UploadDepth();

    RenderDevice* device_ = nullptr;
    MediaCompositor compositor_;
    MediaAppearance appearance_;
    float speed_ = 1.0f;  // animated GIF speed

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> dynamicTexture_;  // GIF: canvas updated on every frame
    std::unique_ptr<GifAnimation> gif_;
    uint32_t imageWidth_ = 0;
    uint32_t imageHeight_ = 0;
    uint32_t width_ = 1;
    uint32_t height_ = 1;

    // 2.5D parallax (provided depth map).
    std::filesystem::path depthPath_;
    std::vector<float> depthRaw_;  // values read, before preparation (kept for inversion)
    uint32_t depthWidth_ = 0;
    uint32_t depthHeight_ = 0;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> depthView_;
    bool depthEnabled_ = true;
    bool depthInvert_ = false;
    float depthStrength_ = 1.0f;
    float depthFocus_ = 0.5f;
    float depthAuto_ = 0.0f;  // automatic motion (redraws every frame while active)
    double autoTime_ = 0.0;

    bool dirty_ = true;
    float drawnParallaxX_ = 0.0f;
    float drawnParallaxY_ = 0.0f;
};

}  // namespace lwe
