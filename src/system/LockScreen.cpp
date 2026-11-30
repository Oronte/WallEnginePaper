#include "system/LockScreen.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.UserProfile.h>

#include <system_error>

#include "core/Log.h"
#include "core/Paths.h"

namespace lwe {
namespace {

namespace wsu = winrt::Windows::System::UserProfile;
namespace ws = winrt::Windows::Storage;

// file:///C:/WINDOWS/Web/Screen/img100.jpg -> C:\WINDOWS\Web\Screen\img100.jpg
std::filesystem::path PathFromUri(const winrt::Windows::Foundation::Uri& uri) {
    if (!uri || uri.SchemeName() != L"file") {
        return {};
    }
    std::wstring path(winrt::Windows::Foundation::Uri::UnescapeComponent(uri.Path()));
    if (path.size() > 2 && path[0] == L'/' && path[2] == L':') {
        path.erase(0, 1);
    }
    return std::filesystem::path(path).make_preferred();
}

LockScreenResult Run(const std::filesystem::path& image, const std::filesystem::path& backupFolder) {
    LockScreenResult result;
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    try {
        if (!backupFolder.empty()) {
            // Copie de l'image actuelle (Windows peut la remplacer ensuite : « Windows a la une », mises a jour).
            const std::filesystem::path original = PathFromUri(wsu::LockScreen::OriginalImageFile());
            std::error_code ec;
            if (!original.empty() && std::filesystem::is_regular_file(original, ec)) {
                std::filesystem::create_directories(backupFolder, ec);
                const std::filesystem::path backup = backupFolder / (L"original" + original.extension().wstring());
                if (std::filesystem::copy_file(original, backup, std::filesystem::copy_options::overwrite_existing, ec)) {
                    result.originalBackup = backup;
                }
            }
        }
        const ws::StorageFile file = ws::StorageFile::GetFileFromPathAsync(std::filesystem::absolute(image).wstring()).get();
        wsu::LockScreen::SetImageFileAsync(file).get();
        log::Info(L"Ecran de verrouillage : {}", image.wstring());
    } catch (const winrt::hresult_error& e) {
        result.error = std::wstring(e.message());
        if (result.error.empty()) {
            result.error = std::format(L"erreur 0x{:08X}", static_cast<uint32_t>(e.code().value));
        }
        log::Error(L"Ecran de verrouillage impossible ({}) : {}", image.wstring(), result.error);
    }
    winrt::uninit_apartment();
    return result;
}

}  // namespace

std::future<LockScreenResult> SetLockScreenImageAsync(std::filesystem::path image, std::filesystem::path backupFolder) {
    return std::async(std::launch::async, [image = std::move(image), backup = std::move(backupFolder)] {
        return Run(image, backup);
    });
}

std::filesystem::path LockScreenFolder() {
    return AppDataDir() / L"lockscreen";
}

}  // namespace lwe
