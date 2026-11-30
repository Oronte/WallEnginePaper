#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "config/AppConfig.h"

namespace lwe {

struct LibraryItem {
    std::string id; // == WallpaperSettingsKey(Ref().source): key of the settings in config.json
    std::wstring title;
    std::wstring description;
    std::wstring author;
    WallpaperType type = WallpaperType::Shader;
    std::filesystem::path source; // absolute path of the file to display
    std::filesystem::path previewImage; // optional preview image (project.json "preview")
    bool supported = false; // backend available in this build
    bool userImported = false; // located in %APPDATA%\WallEnginePaper\library

    WallpaperRef Ref() const;
};

// Local wallpaper catalog. Scanned sources:
//   - <exe>\assets\<family>          (wallpapers shipped with the application: shaders, web...)
//   - %APPDATA%\WallEnginePaper\library (imported wallpapers)
//   - the folders added by the user (config.libraryFolders)
// In each folder: the recognized files (.hlsl, .mp4/.webm/.mkv..., .html, images) and the
// subfolders containing a project.json { "title", "type", "file", "preview", "description", "author" }
// or an index.html.
class Library {
public:
    void Scan(const std::vector<std::filesystem::path>& extraFolders);

    const std::vector<LibraryItem>& Items() const noexcept { return items_; }
    const LibraryItem* FindBySource(const std::filesystem::path& source) const;
    const LibraryItem* FindById(std::string_view id) const;

    // Copies a file (or the folder of a project.json) into the user library.
    static bool Import(const std::filesystem::path& file, std::filesystem::path& importedSource, std::wstring& error);

private:
    void ScanFolder(const std::filesystem::path& folder, bool userImported);
    void AddItem(LibraryItem item);

    std::vector<LibraryItem> items_;
};

}  // namespace lwe
