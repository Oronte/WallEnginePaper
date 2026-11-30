#pragma once

#include <memory>
#include <string>

#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

// True when this wallpaper type is supported by this build.
bool IsBackendAvailable(WallpaperType type) noexcept;

// Creates the backend for the requested type, or returns nullptr (with a message)
// when that type is not compiled into this build.
std::unique_ptr<IWallpaperBackend> CreateWallpaperBackend(WallpaperType type, std::wstring& error);

}  // namespace lwe
