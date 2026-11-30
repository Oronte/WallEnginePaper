#pragma once

#include <filesystem>

namespace lwe {

inline constexpr wchar_t kProductName[] = L"WallEnginePaper";

// Full path of WallEnginePaper.exe.
std::filesystem::path ExecutablePath();

// Folder containing the executable (and the assets/ folder shipped with it).
std::filesystem::path ExecutableDir();

// %APPDATA%\WallEnginePaper (created when missing). On first launch, the configuration of the former
// %APPDATA%\LocalWallpaperEngine folder is taken over automatically.
std::filesystem::path AppDataDir();

// %APPDATA%\WallEnginePaper\library: wallpapers imported by the user.
std::filesystem::path UserLibraryDir();

// Relative path -> resolved from the executable folder; absolute path -> unchanged.
std::filesystem::path ResolveAppPath(const std::filesystem::path& path);

// Inverse of ResolveAppPath: makes paths inside the executable folder relative to it,
// so that config.json stays valid when the application is moved.
std::filesystem::path MakePortablePath(const std::filesystem::path& path);

}  // namespace lwe
