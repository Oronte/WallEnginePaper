#include "core/Win32Util.h"

#include <dwmapi.h>

#include <algorithm>
#include <cwchar>
#include <format>
#include <iterator>

namespace lwe {

HrError::HrError(HRESULT hr, const char* what)
    : std::runtime_error(std::format("{} (HRESULT 0x{:08X})", what, static_cast<unsigned>(hr))), hr_(hr) {}

std::wstring HResultToString(HRESULT hr) {
    wchar_t* buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
        static_cast<DWORD>(hr), 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    std::wstring text;
    if (length > 0 && buffer) {
        text.assign(buffer, length);
        while (!text.empty() && (text.back() == L'\r' || text.back() == L'\n' || text.back() == L' ' ||
                                 text.back() == L'.')) {
            text.pop_back();
        }
    }
    if (buffer) {
        LocalFree(buffer);
    }
    if (text.empty()) {
        return std::format(L"0x{:08X}", static_cast<unsigned>(hr));
    }
    return std::format(L"0x{:08X}: {}", static_cast<unsigned>(hr), text);
}

// Shell elements that sometimes cover the whole screen without being applications.
bool IsShellChrome(HWND window) {
    wchar_t name[64] = {};
    GetClassNameW(window, name, static_cast<int>(std::size(name)));
    static constexpr const wchar_t* kIgnored[] = {
        L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Progman", L"WorkerW",
        L"XamlExplorerHostIslandWindow",  // Alt+Tab / task view (Windows 11)
        L"Windows.UI.Core.CoreWindow",    // Start menu, search, notification center
        L"ForegroundStaging", L"MultitaskingViewFrame",
    };
    return std::any_of(std::begin(kIgnored), std::end(kIgnored),
                       [&](const wchar_t* ignored) { return std::wcscmp(name, ignored) == 0; });
}

bool IsCloaked(HWND window) {
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
}

}  // namespace lwe
