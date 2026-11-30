#pragma once

#include <d3d11.h>
#include <objidl.h>

#include <cstdint>
#include <filesystem>
#include <string>

namespace lwe {

class RenderDevice;

// Saves a B8G8R8A8 texture as PNG (copy into a readback texture, WIC encoding, opaque alpha),
// scaled down to `maxWidth` pixels wide (0 = original size). Used for previews (--capture): never
// called during normal rendering.
bool SaveTextureToPng(RenderDevice& device, ID3D11Texture2D* texture, const std::filesystem::path& file,
                      uint32_t maxWidth, std::wstring& error);

// Re-encodes a PNG (WebView2 capture in memory), scaling it down to `maxWidth` pixels wide.
bool ResavePng(IStream* png, const std::filesystem::path& file, uint32_t maxWidth, std::wstring& error);

}  // namespace lwe
