#pragma once

#include <windows.h>

#include <filesystem>
#include <optional>
#include <string>

namespace lwe {

// Boites de dialogue Windows natives (IFileOpenDialog), modales pour `owner`.
std::optional<std::filesystem::path> PickWallpaperFile(HWND owner);
std::optional<std::filesystem::path> PickFolder(HWND owner);
std::optional<std::filesystem::path> PickImageFile(HWND owner);  // ecran de verrouillage (PNG, JPEG, BMP)
std::optional<std::filesystem::path> PickExecutable(HWND owner);  // regles de profils
// Enregistrement d'un paquet .wep (nom propose : defaultName).
std::optional<std::filesystem::path> PickPackageDestination(HWND owner, const std::wstring& defaultName);

// Ouvre un dossier ou un fichier avec l'application associee (Explorateur, Bloc-notes...).
void OpenInShell(const std::filesystem::path& path);

}  // namespace lwe
