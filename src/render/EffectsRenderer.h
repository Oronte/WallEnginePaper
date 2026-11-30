#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <string>

#include "config/AppConfig.h"
#include "effects/Interaction.h"
#include "render/RenderTexture.h"

namespace lwe {

class RenderDevice;

// Frame state for the effects (time, sound, mouse in pixels with a top-left origin).
struct EffectFrame {
    float time = 0.0f;
    float bass = 0.0f;
    float beat = 0.0f;
    float mouseX = 0.0f;
    float mouseY = 0.0f;
    bool mouseInside = false;
    const RippleSet* ripples = nullptr;
    const CursorTrail* trail = nullptr;
};

// Post-effect chain of a surface: the wallpaper draws into a "scene" texture, then each active effect is
// applied in the chosen order (ping-pong textures; blur and bloom in two separable passes, bloom at
// half resolution), and a final pass adds ripples, particles and trail before writing into the swap
// chain. An effect at 0 costs no pass; with no effect at all, the surface does not use this path.
class EffectsRenderer {
public:
    bool Prepare(RenderDevice& device, uint32_t width, uint32_t height, std::wstring& error);
    void Release() noexcept; // rendered textures (the shaders stay)
    bool IsPrepared() const noexcept { return scene_[0].rtv != nullptr; }

    // Target where the wallpaper (or the transition) draws the base image.
    ID3D11RenderTargetView* SceneTarget() const noexcept { return scene_[0].rtv.Get(); }

    void Apply(ID3D11RenderTargetView* output, const EffectSettings& settings, const EffectFrame& frame);

private:
    enum Pass : size_t { kChromatic, kBlur, kBright, kBloomAdd, kVignette, kGrain, kScanlines, kFinal, kPassCount };

    void Draw(Pass pass, ID3D11RenderTargetView* target, uint32_t width, uint32_t height,
              ID3D11ShaderResourceView* source, ID3D11ShaderResourceView* extra, float strength,
              const std::array<float, 4>& params);

    RenderDevice* device_ = nullptr;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    // scene_[0]: base image (never overwritten: the wallpaper does not necessarily redraw it every frame);
    // scene_[1] and scene_[2]: ping-pong of the passes, full resolution.
    std::array<RenderTexture, 3> scene_;
    std::array<RenderTexture, 2> half_;   // bloom a mi-resolution
    std::array<Microsoft::WRL::ComPtr<ID3D11PixelShader>, kPassCount> shaders_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;

    std::array<float, 4> trailColor_{};
    const EffectSettings* settings_ = nullptr;
    const EffectFrame* frame_ = nullptr;
};

}  // namespace lwe
