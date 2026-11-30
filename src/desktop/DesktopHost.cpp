#include "desktop/DesktopHost.h"

#include <shobjidl.h>
#include <wrl/client.h>

#include <atomic>
#include <cwchar>
#include <iterator>
#include <string>

#include "core/Log.h"
#include "core/StringUtil.h"
#include "core/Win32Util.h"

namespace lwe {
namespace {

// Undocumented Progman message: creates the WorkerW layer used for wallpaper transitions.
constexpr UINT kSpawnWorkerMessage = 0x052C;
constexpr int kLocateAttempts = 20;
constexpr DWORD kLocateRetryDelayMs = 50;

std::atomic<bool> g_legacyLayout{false};
std::atomic<HWND> g_legacyWorker{nullptr};

bool ClassNameIs(HWND window, const wchar_t* expected) noexcept {
    wchar_t name[64] = {};
    if (GetClassNameW(window, name, static_cast<int>(std::size(name))) == 0) {
        return false;
    }
    return std::wcscmp(name, expected) == 0;
}

struct LegacySearch {
    HWND iconHost = nullptr;
    HWND wallpaperWorker = nullptr;
};

BOOL CALLBACK FindLegacyWorker(HWND top, LPARAM param) {
    auto* search = reinterpret_cast<LegacySearch*>(param);
    if (FindWindowExW(top, nullptr, L"SHELLDLL_DefView", nullptr)) {
        search->iconHost = top;
        // The wallpaper WorkerW is the sibling right after the window that holds the icons.
        search->wallpaperWorker = FindWindowExW(nullptr, top, L"WorkerW", nullptr);
        return FALSE;
    }
    return TRUE;
}

// Slideshow or Windows Spotlight: reapplying the current image would break those modes.
bool WallpaperIsManagedByWindows(const std::wstring& currentPath) {
    const std::wstring lower = ToLower(currentPath);
    if (lower.find(L"irisservice") != std::wstring::npos || lower.find(L"spotlight") != std::wstring::npos) {
        return true;
    }
    Microsoft::WRL::ComPtr<IDesktopWallpaper> wallpaper;
    if (FAILED(CoCreateInstance(__uuidof(DesktopWallpaper), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&wallpaper)))) {
        return false;
    }
    DESKTOP_SLIDESHOW_STATE state{};
    return SUCCEEDED(wallpaper->GetStatus(&state)) && (state & DSS_SLIDESHOW) != 0;
}

// In Legacy mode, the WorkerW keeps the last image drawn by our surfaces: ask
// Explorer to repaint the wallpaper by reapplying the one already configured.
void ReapplySystemWallpaper() {
    wchar_t current[MAX_PATH * 2] = {};
    if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, static_cast<UINT>(std::size(current)), current, 0)) {
        return;
    }
    if (current[0] != L'\0' && WallpaperIsManagedByWindows(current)) {
        return;
    }
    SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, current, SPIF_SENDCHANGE);
}

}  // namespace

bool DesktopHost::Attach() {
    progman_ = defView_ = workerw_ = parent_ = nullptr;
    layout_ = DesktopLayout::Unknown;

    progman_ = FindWindowW(L"Progman", nullptr);
    if (!progman_) {
        log::Error(L"Progman not found: is Windows Explorer running?");
        return false;
    }

    for (int attempt = 0; attempt < kLocateAttempts; ++attempt) {
        DWORD_PTR result = 0;
        // 24H2 variant (0xD, 1) then the historical variant (0, 0): both are idempotent.
        SendMessageTimeoutW(progman_, kSpawnWorkerMessage, 0xD, 0x1, SMTO_NORMAL, 1000, &result);
        SendMessageTimeoutW(progman_, kSpawnWorkerMessage, 0, 0, SMTO_NORMAL, 1000, &result);
        if (Locate(false)) {
            break;
        }
        Sleep(kLocateRetryDelayMs);
    }
    if (!parent_ && !Locate(true)) {
        log::Error(L"Desktop WorkerW layer not found");
        return false;
    }

    g_legacyLayout = layout_ == DesktopLayout::Legacy;
    g_legacyWorker = layout_ == DesktopLayout::Legacy ? workerw_ : nullptr;

    log::Info(L"Desktop attached: {} mode (Progman={:#x}, DefView={:#x}, WorkerW={:#x})",
              layout_ == DesktopLayout::Raised ? L"24H2+ (WorkerW child of Progman)" : L"classic (separate WorkerW)",
              HwndValue(progman_), HwndValue(defView_), HwndValue(workerw_));
    return true;
}

bool DesktopHost::Locate(bool allowProgmanFallback) {
    defView_ = FindWindowExW(progman_, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView_) {
        // Icons still in Progman: either the 24H2 layout (WorkerW child of Progman), or
        // the old layout whose WorkerW is not created yet (retry).
        HWND worker = FindWindowExW(progman_, nullptr, L"WorkerW", nullptr);
        if (worker || allowProgmanFallback) {
            layout_ = DesktopLayout::Raised;
            parent_ = progman_;
            workerw_ = worker;
            return true;
        }
        return false;
    }

    LegacySearch search;
    EnumWindows(FindLegacyWorker, reinterpret_cast<LPARAM>(&search));
    if (search.wallpaperWorker) {
        layout_ = DesktopLayout::Legacy;
        parent_ = search.wallpaperWorker;
        workerw_ = search.wallpaperWorker;
        defView_ = FindWindowExW(search.iconHost, nullptr, L"SHELLDLL_DefView", nullptr);
        return true;
    }
    return false;
}

bool DesktopHost::IsAttached() const noexcept {
    return parent_ && IsWindow(parent_) && progman_ && IsWindow(progman_);
}

RECT DesktopHost::ToParentCoordinates(const RECT& screenRect) const {
    RECT rect = screenRect;
    MapWindowPoints(HWND_DESKTOP, parent_, reinterpret_cast<POINT*>(&rect), 2);
    return rect;
}

HWND DesktopHost::CreateSurfaceWindow(const RECT& screenRect, const wchar_t* className, HINSTANCE instance) const {
    if (!IsAttached()) {
        return nullptr;
    }
    const RECT rect = ToParentCoordinates(screenRect);
    const bool raised = layout_ == DesktopLayout::Raised;

    // 24H2: Progman is composed through DirectComposition; its children must be "layered"
    // (opacity 255) to be taken into account by the compositor.
    DWORD exStyle = WS_EX_NOACTIVATE;
    if (raised) {
        exStyle |= WS_EX_LAYERED;
    }

    HWND window = CreateWindowExW(exStyle, className, L"WallEnginePaper",
                                  WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, rect.left, rect.top,
                                  rect.right - rect.left, rect.bottom - rect.top, parent_, nullptr, instance, nullptr);
    if (!window) {
        log::Error(L"CreateWindowEx (surface) failed: error {}", GetLastError());
        return nullptr;
    }
    if (raised) {
        SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
        // Right below the icons...
        SetWindowPos(window, defView_, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        // ...and above the WorkerW that paints the static wallpaper.
        if (workerw_) {
            SetWindowPos(workerw_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
    return window;
}

void DesktopHost::RestoreDesktop() const {
    if (layout_ == DesktopLayout::Legacy) {
        if (workerw_ && IsWindow(workerw_)) {
            RedrawWindow(workerw_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        }
        ReapplySystemWallpaper();
    } else if (progman_ && IsWindow(progman_)) {
        RedrawWindow(progman_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    log::Info(L"Windows desktop restored");
}

void DesktopHost::EmergencyRestore() noexcept {
    if (!g_legacyLayout) {
        // 24H2+: our windows die with the process and Progman recomposes by itself.
        return;
    }
    if (HWND worker = g_legacyWorker; worker && IsWindow(worker)) {
        RedrawWindow(worker, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    ReapplySystemWallpaper();
}

bool DesktopHost::IsLayered(HWND window) noexcept {
    return (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_LAYERED) != 0;
}

void DesktopHost::SetLayered(HWND window, bool layered) noexcept {
    LONG_PTR style = GetWindowLongPtrW(window, GWL_EXSTYLE);
    style = layered ? (style | WS_EX_LAYERED) : (style & ~static_cast<LONG_PTR>(WS_EX_LAYERED));
    SetWindowLongPtrW(window, GWL_EXSTYLE, style);
    if (layered) {
        SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
    }
}

bool DesktopHost::IsShellDesktopWindow(HWND root) noexcept {
    return root && (ClassNameIs(root, L"Progman") || ClassNameIs(root, L"WorkerW"));
}

}  // namespace lwe
