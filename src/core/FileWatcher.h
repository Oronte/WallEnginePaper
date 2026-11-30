#pragma once

#include <windows.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <vector>

#include "core/Win32Util.h"

namespace lwe {

// Surveillance d'un dossier (non recursive) par ReadDirectoryChangesW en E/S asynchrone : Poll() ne bloque
// jamais et renvoie les fichiers ecrits, crees ou renommes depuis l'appel precedent. Sert au rechargement a
// chaud des shaders, y compris quand ils sont modifies dans un autre editeur (sauvegarde par renommage comprise).
class FileWatcher {
public:
    FileWatcher() = default;
    ~FileWatcher();
    FileWatcher(const FileWatcher&) = delete;
    FileWatcher& operator=(const FileWatcher&) = delete;

    bool Watch(const std::filesystem::path& directory);
    void Stop();
    bool IsWatching() const noexcept { return directory_ != nullptr; }
    const std::filesystem::path& Directory() const noexcept { return path_; }

    // Noms (relatifs au dossier) des fichiers modifies ; vide si rien de neuf.
    std::vector<std::filesystem::path> Poll();

private:
    bool Issue();

    std::filesystem::path path_;
    UniqueHandle directory_;
    UniqueHandle event_;
    OVERLAPPED overlapped_{};
    std::unique_ptr<DWORD[]> buffer_;  // aligne sur DWORD (FILE_NOTIFY_INFORMATION)
    bool pending_ = false;
};

}  // namespace lwe
