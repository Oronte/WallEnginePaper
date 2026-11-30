#pragma once

#include <filesystem>
#include <future>
#include <string>

namespace lwe {

// Windows lock screen. Windows lets no application draw there: only a still image can be
// set (WinRT API Windows.System.UserProfile.LockScreen, no administrator rights). The blocking
// WinRT calls run on a dedicated MTA thread, never on the UI thread.
struct LockScreenResult {
    std::wstring error; // empty when the image was set
    std::filesystem::path originalBackup; // copy of the original image (first use only)
};

// Sets `image` on the lock screen. When `backupFolder` is not empty, the current Windows image is
// copied there first (so that it can be restored).
std::future<LockScreenResult> SetLockScreenImageAsync(std::filesystem::path image, std::filesystem::path backupFolder);

// Working folder: %APPDATA%\WallEnginePaper\lockscreen.
std::filesystem::path LockScreenFolder();

}  // namespace lwe
