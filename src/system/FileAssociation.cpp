#include "system/FileAssociation.h"

#include <windows.h>
#include <shlobj.h>

#include <string>

#include "core/Log.h"

namespace lwe::fileassociation {
namespace {

constexpr wchar_t kExtensionKey[] = L"Software\\Classes\\.wep";
constexpr wchar_t kProgId[] = L"WallEnginePaper.Package";
constexpr wchar_t kProgIdKey[] = L"Software\\Classes\\WallEnginePaper.Package";

std::wstring ExecutablePath() {
    wchar_t path[MAX_PATH * 2] = {};
    const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return std::wstring(path, length);
}

bool SetString(const wchar_t* key, const wchar_t* name, const std::wstring& value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value.c_str(),
                           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

std::wstring GetString(const wchar_t* key, const wchar_t* name) {
    wchar_t buffer[1024] = {};
    DWORD size = sizeof(buffer);
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) {
        return {};
    }
    return buffer;
}

std::wstring OpenCommand() {
    return L"\"" + ExecutablePath() + L"\" --import \"%1\"";
}

}  // namespace

bool IsRegistered() {
    return GetString(kExtensionKey, nullptr) == kProgId &&
           GetString((std::wstring(kProgIdKey) + L"\\shell\\open\\command").c_str(), nullptr) == OpenCommand();
}

bool Register() {
    const std::wstring exe = ExecutablePath();
    const bool ok = SetString(kExtensionKey, nullptr, kProgId) &&
                    SetString(kExtensionKey, L"Content Type", L"application/x-wallenginepaper") &&
                    SetString(kProgIdKey, nullptr, L"WallEnginePaper wallpaper") &&
                    SetString((std::wstring(kProgIdKey) + L"\\DefaultIcon").c_str(), nullptr, L"\"" + exe + L"\",0") &&
                    SetString((std::wstring(kProgIdKey) + L"\\shell\\open\\command").c_str(), nullptr, OpenCommand());
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    log::Info(L".wep association: {}", ok ? L"enregistree" : L"echec");
    return ok;
}

void Unregister() {
    if (GetString(kExtensionKey, nullptr) == kProgId) {
        RegDeleteTreeW(HKEY_CURRENT_USER, kExtensionKey);
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, kProgIdKey);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    log::Info(L".wep association: removed");
}

}  // namespace lwe::fileassociation
