#pragma once

#include <d3d11.h>

#include <cstdint>
#include <filesystem>

#include "render/TextureLoader.h"

namespace lwe {

// Extracts a frame (around 1.5 s) of a video with IMFSourceReader and scales it down for a thumbnail.
LoadedTexture LoadVideoThumbnail(ID3D11Device* device, const std::filesystem::path& file, uint32_t maxDimension);

}  // namespace lwe
