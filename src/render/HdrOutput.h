#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <string>

namespace lwe {

class RenderDevice;
struct MonitorInfo;

// Etat colorimetrique d'un ecran : HDR actif (espace ST.2084), niveau de blanc SDR choisi par l'utilisateur
// (Parametres Windows > Affichage > HDR > luminosite du contenu SDR), luminance maximale annoncee.
struct DisplayColorInfo {
    bool hdr = false;
    float sdrWhiteNits = 80.0f;
    float maxNits = 0.0f;
};

DisplayColorInfo QueryDisplayColor(IDXGIFactory2* factory, const MonitorInfo& monitor);

// Conversion de l'image SDR (sRGB 8 bits) vers une swap chain scRGB (FP16 lineaire, 1.0 = 80 nits) :
// linearisation sRGB puis mise a l'echelle du blanc SDR de Windows. Sans cela, une image sRGB envoyee telle
// quelle dans une sortie HDR parait delavee (ou trop sombre).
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
