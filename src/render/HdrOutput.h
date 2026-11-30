#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <string>

namespace lwe {

class RenderDevice;
struct MonitorInfo;

// Color state of a screen: HDR active (ST.2084 space), SDR white level chosen by the user
// (Windows Settings > Display > HDR > SDR content brightness), advertised maximum luminance.
struct DisplayColorInfo {
    bool hdr = false;
    float sdrWhiteNits = 80.0f;
    float maxNits = 0.0f;
};

DisplayColorInfo QueryDisplayColor(IDXGIFactory2* factory, const MonitorInfo& monitor);

// Conversion of the SDR image (8-bit sRGB) to an scRGB swap chain (linear FP16, 1.0 = 80 nits):
// sRGB linearization, then scaling to the Windows SDR white. Without it, an sRGB image sent as is
// to an HDR output looks washed out (or too dark).
class HdrConverter {
public:
    bool Initialize(RenderDevice& device, std::wstring& error);
    void Draw(ID3D11RenderTargetView* output, ID3D11ShaderResourceView* sdr, uint32_t width, uint32_t height,
              float sdrWhiteNits);

private:
    RenderDevice* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
};

}  // namespace lwe
