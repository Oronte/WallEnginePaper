#pragma once

#include <windows.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <vector>

#include "core/Win32Util.h"

namespace lwe {

// Watches a folder (not recursive) with ReadDirectoryChangesW in asynchronous I/O: Poll() never blocks and
// returns the files written, created or renamed since the previous call. Used for hot reloading shaders,
// including when they are edited in another editor (save-by-rename included).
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

    // Names (relative to the folder) of the changed files; empty when nothing is new.
    std::vector<std::filesystem::path> Poll();

private:
    bool Issue();

    std::filesystem::path path_;
    UniqueHandle directory_;
    UniqueHandle event_;
    OVERLAPPED overlapped_{};
    std::unique_ptr<DWORD[]> buffer_;  // DWORD-aligned (FILE_NOTIFY_INFORMATION)
    bool pending_ = false;
};

}  // namespace lwe
