#include "render/HdrOutput.h"

#include <dxgi1_6.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "core/StringUtil.h"
#include "core/Win32Util.h"
#include "desktop/MonitorEnumerator.h"
#include "render/RenderDevice.h"

namespace lwe {
namespace {

using Microsoft::WRL::ComPtr;

constexpr char kConversionShader[] = R"hlsl(
Texture2D gSdr : register(t0);

cbuffer HdrConstants : register(b0)
{
    float scale;      // blanc SDR / 80 nits
    float3 padding;
};

float3 SrgbToLinear(float3 c)
{
    float3 low = c / 12.92;
    float3 high = pow(abs((c + 0.055) / 1.055), 2.4);
    return lerp(low, high, step(0.04045, c));
}

float4 main(float4 position : SV_Position) : SV_Target
{
    float3 c = gSdr.Load(int3(position.xy, 0)).rgb;
    return float4(SrgbToLinear(c) * scale, 1.0);
}
)hlsl";

struct HdrConstants {
    float scale;
    float padding[3];
};

// Niveau de blanc SDR (QueryDisplayConfig + DISPLAYCONFIG_SDR_WHITE_LEVEL), en nits ; 80 si inconnu.
float SdrWhiteNits(const std::wstring& gdiName) {
    UINT32 pathCount = 0;
    UINT32 modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) {
        return 80.0f;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) !=
        ERROR_SUCCESS) {
        return 80.0f;
    }
    for (UINT32 i = 0; i < pathCount; ++i) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        source.header.size = sizeof(source);
        source.header.adapterId = paths[i].sourceInfo.adapterId;
        source.header.id = paths[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || gdiName != source.viewGdiDeviceName) {
            continue;
        }
        DISPLAYCONFIG_SDR_WHITE_LEVEL white{};
        white.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
        white.header.size = sizeof(white);
        white.header.adapterId = paths[i].targetInfo.adapterId;
        white.header.id = paths[i].targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&white.header) == ERROR_SUCCESS && white.SDRWhiteLevel > 0) {
            return static_cast<float>(white.SDRWhiteLevel) / 1000.0f * 80.0f;  // 1000 = 80 nits
        }
    }
    return 80.0f;
}

ComPtr<ID3DBlob> ConversionBytecode(std::string& diagnostics) {
    static ComPtr<ID3DBlob> blob;
    if (!blob) {
        blob = RenderDevice::CompileShader(kConversionShader, "lwe_hdr_output", "main", "ps_5_0", diagnostics);
    }
    return blob;
}

}  // namespace

DisplayColorInfo QueryDisplayColor(IDXGIFactory2* factory, const MonitorInfo& monitor) {
    DisplayColorInfo info;
    if (!factory || !monitor.handle) {
        return info;  // ecran virtuel du mode etendu : traite en SDR
    }
    ComPtr<IDXGIFactory1> factory1;
    if (FAILED(factory->QueryInterface(IID_PPV_ARGS(&factory1)))) {
        return info;
    }
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT a = 0; factory1->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; ++a) {
        ComPtr<IDXGIOutput> output;
        for (UINT o = 0; adapter->EnumOutputs(o, &output) != DXGI_ERROR_NOT_FOUND; ++o) {
            DXGI_OUTPUT_DESC desc{};
            ComPtr<IDXGIOutput6> output6;
            if (SUCCEEDED(output->GetDesc(&desc)) && desc.Monitor == monitor.handle &&
                SUCCEEDED(output.As(&output6))) {
                DXGI_OUTPUT_DESC1 desc1{};
                if (SUCCEEDED(output6->GetDesc1(&desc1))) {
                    info.hdr = desc1.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
                    info.maxNits = desc1.MaxLuminance;
                }
            }
            output.Reset();
        }
        adapter.Reset();
    }
    info.sdrWhiteNits = SdrWhiteNits(monitor.gdiName);
    return info;
}

bool HdrConverter::Initialize(RenderDevice& device, std::wstring& error) {
    device_ = &device;
    std::string diagnostics;
    const ComPtr<ID3DBlob> code = ConversionBytecode(diagnostics);
    if (!code) {
        error = L"shader de conversion HDR : " + Utf8ToWide(diagnostics);
        return false;
    }
    HRESULT hr = device.Device()->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader_);
    if (SUCCEEDED(hr)) {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(HdrConstants);
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        hr = device.Device()->CreateBuffer(&desc, nullptr, &constants_);
    }
    if (FAILED(hr)) {
        error = L"ressources HDR : " + HResultToString(hr);
        return false;
    }
    return true;
}

void HdrConverter::Draw(ID3D11RenderTargetView* output, ID3D11ShaderResourceView* sdr, uint32_t width,
                        uint32_t height, float sdrWhiteNits) {
    ID3D11DeviceContext* context = device_->Context();
    HdrConstants c{};
    c.scale = std::clamp(sdrWhiteNits, 40.0f, 600.0f) / 80.0f;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(context->Map(constants_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &c, sizeof(c));
        context->Unmap(constants_.Get(), 0);
    }
    const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
    ID3D11Buffer* buffer = constants_.Get();
    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none);
    context->OMSetRenderTargets(1, &output, nullptr);
    context->RSSetViewports(1, &viewport);
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(device_->FullscreenVertexShader(), nullptr, 0);
    context->PSSetShader(shader_.Get(), nullptr, 0);
    context->PSSetShaderResources(0, 1, &sdr);
    context->PSSetConstantBuffers(0, 1, &buffer);
    context->Draw(3, 0);
    context->PSSetShaderResources(0, 1, &none);
}

}  // namespace lwe
