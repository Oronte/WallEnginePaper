#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/AppConfig.h"

namespace lwe {

// Paquets de fonds ".wep" : une archive zip contenant les fichiers du fond, un project.json (titre, type,
// fichier principal, apercu) et les reglages / effets du moment ("settings", "effects").
//
// Import defensif : chemins absolus, lecteurs, flux alternatifs (":"), ".." et noms de peripheriques refuses,
// taille et nombre de fichiers limites, ratio de compression surveille (bombe zip), project.json valide, et
// extraction d'abord dans un dossier temporaire de la bibliotheque, renomme seulement si tout a reussi.

struct PackageLimits {
    uint64_t maxTotalBytes = 2ull * 1024 * 1024 * 1024;  // 2 Gio decompresses au total
    uint64_t maxFileBytes = 2ull * 1024 * 1024 * 1024;
    uint32_t maxFiles = 5000;
    uint32_t maxRatio = 200;  // decompresse / compresse, au-dela de 10 Mio
};

struct ExportRequest {
    std::filesystem::path entry;  // fichier principal du fond (shader, video, image, index.html)
    WallpaperType type = WallpaperType::Shader;
    std::wstring title;
    std::wstring description;
    std::wstring author;
    std::string settingsJson;      // reglages actuels (SerializeParams), vide si aucun
    std::string effectsJson;       // effets actuels (SerializeEffects), vide si aucun
    std::filesystem::path previewPng;  // apercu genere (facultatif)
};

bool ExportPackage(const ExportRequest& request, const std::filesystem::path& output, std::wstring& error);

struct ImportedPackage {
    std::filesystem::path folder;  // dossier installe dans la bibliotheque
    std::filesystem::path entry;   // fichier principal
    WallpaperType type = WallpaperType::Shader;
    std::wstring title;
    std::string settingsJson;
    std::string effectsJson;
};

bool ImportPackage(const std::filesystem::path& package, const std::filesystem::path& libraryDir, ImportedPackage& out,
                   std::wstring& error, const PackageLimits& limits = {});

// --- Logique pure (testee) -----------------------------------------------------------------------

// Nom d'entree d'archive sur (relatif, sans "..", sans ":", sans nom de peripherique...).
bool IsSafeArchivePath(std::string_view name);

struct PackageManifest {
    std::string title;
    WallpaperType type = WallpaperType::Shader;
    std::string file;
    std::string preview;
    std::string settingsJson;
    std::string effectsJson;
};

// project.json valide : objet, titre (<= 200 car.), type connu, "file" sur et present dans `entries`.
std::optional<PackageManifest> ValidateManifest(std::string_view json, const std::vector<std::string>& entries,
                                                std::string& error);

// Nom de dossier sur pour Windows a partir d'un titre ("Mon fond : v2" -> "Mon fond - v2").
std::wstring SafeFolderName(std::wstring_view title);

}  // namespace lwe
