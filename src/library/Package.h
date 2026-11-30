#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/AppConfig.h"

namespace lwe {

// ".wep" wallpaper packages: a zip archive holding the wallpaper files, a project.json (title, type,
// main file, preview) and the current settings / effects ("settings", "effects").
//
// Defensive import: absolute paths, drives, alternate streams (":"), ".." and device names rejected,
// size and file count limited, compression ratio watched (zip bomb), project.json validated, and
// extraction first into a temporary folder of the library, renamed only once everything succeeded.

struct PackageLimits {
    uint64_t maxTotalBytes = 2ull * 1024 * 1024 * 1024; // 2 GiB decompressed in total
    uint64_t maxFileBytes = 2ull * 1024 * 1024 * 1024;
    uint32_t maxFiles = 5000;
    uint32_t maxRatio = 200; // decompressed / compressed, beyond 10 MiB
};

struct ExportRequest {
    std::filesystem::path entry; // main file of the wallpaper (shader, video, image, index.html)
    WallpaperType type = WallpaperType::Shader;
    std::wstring title;
    std::wstring description;
    std::wstring author;
    std::string settingsJson; // current settings (SerializeParams), empty if none
    std::string effectsJson; // current effects (SerializeEffects), empty if none
    std::filesystem::path previewPng;  // generated preview (optional)
};

bool ExportPackage(const ExportRequest& request, const std::filesystem::path& output, std::wstring& error);

struct ImportedPackage {
    std::filesystem::path folder; // folder installed in the library
    std::filesystem::path entry;   // main file
    WallpaperType type = WallpaperType::Shader;
    std::wstring title;
    std::string settingsJson;
    std::string effectsJson;
};

bool ImportPackage(const std::filesystem::path& package, const std::filesystem::path& libraryDir, ImportedPackage& out,
                   std::wstring& error, const PackageLimits& limits = {});

// --- Logique pure (testee) -----------------------------------------------------------------------

// Safe archive entry name (relative, no "..", no ":", no device name...).
bool IsSafeArchivePath(std::string_view name);

struct PackageManifest {
    std::string title;
    WallpaperType type = WallpaperType::Shader;
    std::string file;
    std::string preview;
    std::string settingsJson;
    std::string effectsJson;
};

// Valid project.json: object, title (<= 200 chars), known type, "file" safe and present in `entries`.
std::optional<PackageManifest> ValidateManifest(std::string_view json, const std::vector<std::string>& entries,
                                                std::string& error);

// Safe Windows folder name from a title ("My wallpaper: v2" -> "My wallpaper - v2").
std::wstring SafeFolderName(std::wstring_view title);

}  // namespace lwe
