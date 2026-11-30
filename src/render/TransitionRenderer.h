#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>

#include "config/AppConfig.h"

namespace lwe {

class RenderDevice;

// Composes two images (old and new wallpaper, rendered into RenderTextures) with a transition shader:
// fade, dissolve (noise), wipe, zoom-fade. The bytecode is compiled once for the whole
// application; each surface creates its own D3D objects (a few bytes).
class TransitionRenderer {
public:
    bool Initialize(RenderDevice& device, std::wstring& error);

    // `progress` in [0, 1]; `seed` in [0, 1] (wipe direction, dissolve pattern).
    // `type` must not be Random (resolved by the caller).
    void Draw(ID3D11RenderTargetView* target, ID3D11ShaderResourceView* from, ID3D11ShaderResourceView* to,
              uint32_t width, uint32_t height, float progress, TransitionType type, float seed);

private:
    RenderDevice* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
};

}  // namespace lwe
