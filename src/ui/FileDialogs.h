#pragma once

#include <windows.h>

#include <filesystem>
#include <optional>
#include <string>

namespace lwe {

// Native Windows dialogs (IFileOpenDialog), modal to `owner`.
std::optional<std::filesystem::path> PickWallpaperFile(HWND owner);
std::optional<std::filesystem::path> PickFolder(HWND owner);
std::optional<std::filesystem::path> PickImageFile(HWND owner);  // lock screen (PNG, JPEG, BMP)
std::optional<std::filesystem::path> PickExecutable(HWND owner);  // profile rules
// Saving a .wep package (suggested name: defaultName).
std::optional<std::filesystem::path> PickPackageDestination(HWND owner, const std::wstring& defaultName);

// Opens a folder or a file with its associated application (Explorer, Notepad...).
void OpenInShell(const std::filesystem::path& path);

}  // namespace lwe
