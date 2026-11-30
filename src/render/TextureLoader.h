#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace lwe {

struct LoadedTexture {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    uint32_t width = 0;
    uint32_t height = 0;
    explicit operator bool() const noexcept { return view != nullptr; }
};

// WIC decoding (PNG, JPEG, BMP, GIF, WebP when the Windows codec is present) into an immutable RGBA
// texture, scaled down when needed so that the largest dimension does not exceed `maxDimension`.
LoadedTexture LoadTextureFromFile(ID3D11Device* device, const std::filesystem::path& file, uint32_t maxDimension);
LoadedTexture LoadTextureFromMemory(ID3D11Device* device, const void* data, size_t size, uint32_t maxDimension);

// Grayscale (0..1, 16-bit precision) of an image, scaled down when needed (depth maps).
bool LoadGrayscalePixels(const std::filesystem::path& file, uint32_t maxDimension, std::vector<float>& pixels,
                         uint32_t& width, uint32_t& height);

// RCDATA resource embedded in the executable (e.g. the logo).
LoadedTexture LoadTextureFromResource(ID3D11Device* device, int resourceId, uint32_t maxDimension);

}  // namespace lwe
