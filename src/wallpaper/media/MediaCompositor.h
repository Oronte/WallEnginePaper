#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

class RenderDevice;

// Display settings shared by image and video wallpapers.
struct MediaAppearance {
    enum Fit : int { kCover = 0, kContain = 1, kStretch = 2 };

    int fit = kCover;
    float parallax = 0.0f;  // mouse parallax amplitude (0 = off)
    float hue = 0.0f;       // degres
    Color tint{1.0f, 1.0f, 1.0f, 1.0f};
    float brightness = 1.0f;

    static std::vector<ParamDescriptor> Descriptors(float defaultParallax);
    bool Apply(std::string_view name, const ParamValue& value);  // true when `name` is a display setting
    void Store(ParamMap& values) const;
};

// Prepared depth map (1 = near) and 2.5D parallax settings.
struct DepthView {
    ID3D11ShaderResourceView* view = nullptr;
    float strength = 1.0f;  // relief
    float focus = 0.5f;     // profondeur immobile
    float x = 0.0f;         // viewpoint (-1.5..1.5): mouse x parallax, plus the automatic motion
    float y = 0.0f;
};

// Draws a texture (video frame, image) into a target: fit (fill / fit / stretch),
// mouse parallax (slight zoom + offset, never revealing the edges) and color correction.
class MediaCompositor {
public:
    bool Initialize(RenderDevice& device, std::wstring& error, bool wantDepth = false);

    void Draw(ID3D11RenderTargetView* target, uint32_t targetWidth, uint32_t targetHeight,
              ID3D11ShaderResourceView* source, uint32_t sourceWidth, uint32_t sourceHeight,
              const MediaAppearance& appearance, float parallaxX, float parallaxY, const DepthView* depth = nullptr);

private:
    RenderDevice* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> depthShader_;  // 2.5D parallax (images with a depth map)
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
};

}  // namespace lwe
