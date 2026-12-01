#include "system/Taskbar.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <system_error>
#include <vector>

#include "core/Log.h"
#include "core/Paths.h"
#include "core/Win32Util.h"
#include "desktop/DesktopHost.h"
#include "system/TaskbarHookIds.h"

namespace lwe {
namespace {

// Undocumented user32 structures (stable since Windows 10 1607, used by TranslucentTB).
enum AccentState : int {
    kAccentDisabled = 0,
    kAccentGradient = 1,             // opaque color
    kAccentTransparentGradient = 2,  // color with alpha
    kAccentBlurBehind = 3,
    kAccentAcrylicBlurBehind = 4,
};
struct AccentPolicy {
    int state;
    int flags;     // 2: use the color below
    DWORD color;   // 0xAABBGGRR
    int animationId;
};
struct CompositionData {
    int attribute;  // 19 = WCA_ACCENT_POLICY
    void* data;
    SIZE_T size;
};
using SetWindowCompositionAttributeFn = BOOL(WINAPI*)(HWND, CompositionData*);

SetWindowCompositionAttributeFn SetCompositionFn() {
    static const auto fn = reinterpret_cast<SetWindowCompositionAttributeFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
    return fn;
}

void SetAccent(HWND taskbar, int state, DWORD color) {
    if (const auto fn = SetCompositionFn()) {
        AccentPolicy policy{state, 2, color, 0};
        CompositionData data{19, &policy, sizeof(policy)};
        fn(taskbar, &data);
    }
}

DWORD ToAbgr(const Color& color, bool acrylic) {
    const auto byte = [](float v) { return static_cast<DWORD>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    // Acrylic with a fully transparent tint makes the taskbar lag (known DWM issue): at least 1/255.
    const DWORD alpha = acrylic ? std::max<DWORD>(byte(color[3]), 1) : byte(color[3]);
    return (alpha << 24) | (byte(color[2]) << 16) | (byte(color[1]) << 8) | byte(color[0]);
}

std::vector<HWND> Taskbars() {
    std::vector<HWND> taskbars;
    if (HWND main = FindWindowW(L"Shell_TrayWnd", nullptr)) {
        taskbars.push_back(main);
    }
    for (HWND other = nullptr; (other = FindWindowExW(nullptr, other, L"Shell_SecondaryTrayWnd", nullptr)) != nullptr;) {
        taskbars.push_back(other);
    }
    return taskbars;
}

// Screens with at least one application window, and those with a maximized one.
struct ScreenWindows {
    std::vector<HMONITOR> visible;
    std::vector<HMONITOR> maximized;
};

BOOL CALLBACK CollectWindow(HWND window, LPARAM param) {
    if (!IsWindowVisible(window) || IsIconic(window) || GetWindowTextLengthW(window) == 0 ||
        (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) || IsShellChrome(window) ||
        DesktopHost::IsShellDesktopWindow(window) || IsCloaked(window)) {
        return TRUE;
    }
    auto& screens = *reinterpret_cast<ScreenWindows*>(param);
    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    screens.visible.push_back(monitor);
    if (IsZoomed(window)) {
        screens.maximized.push_back(monitor);
    }
    return TRUE;
}

bool Has(const std::vector<HMONITOR>& list, HMONITOR monitor) {
    return std::find(list.begin(), list.end(), monitor) != list.end();
}

// Copy of the hook in %APPDATA%\WallEnginePaper\taskbar, named after its date: Explorer keeps a loaded DLL
// locked until it restarts, so updates and rebuilds can still replace the one next to the executable.
std::filesystem::path StageHook() {
    const std::filesystem::path source = ExecutableDir() / kTaskbarHookDllName;
    std::error_code ec;
    const auto stamp = std::filesystem::last_write_time(source, ec);
    if (ec) {
        return {};
    }
    const std::filesystem::path folder = AppDataDir() / L"taskbar";
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path target =
        folder / std::format(L"WallEnginePaperTaskbar-{}.dll", stamp.time_since_epoch().count());
    if (!std::filesystem::exists(target, ec)) {
        if (!std::filesystem::copy_file(source, target, ec)) {
            return {};
        }
        // Older copies: deleted once no Explorer holds them any more (locked ones fail silently).
        for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
            if (entry.path() != target) {
                std::filesystem::remove(entry.path(), ec);
            }
        }
    }
    return target;
}

using InitializeXamlDiagnosticsExFn = HRESULT(WINAPI*)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, CLSID, LPCWSTR);

HRESULT InjectHook(DWORD explorerPid, const std::filesystem::path& dll) {
    ScopedComInit com(COINIT_MULTITHREADED);
    const HMODULE xaml = LoadLibraryExW(L"Windows.UI.Xaml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto initialize =
        xaml ? reinterpret_cast<InitializeXamlDiagnosticsExFn>(GetProcAddress(xaml, "InitializeXamlDiagnosticsEx")) : nullptr;
    if (!initialize) {
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    }
    // Explorer's XAML may not be ready yet (session start): retried for 10 s.
    // shortcut: closing the app during these retries waits for them, add a cancel flag if that ever shows.
    HRESULT hr = E_FAIL;
    for (int attempt = 0; attempt < 20; ++attempt) {
        hr = initialize(L"VisualDiagConnection1", explorerPid, L"", dll.c_str(), kTaskbarHookClsid, nullptr);
        if (SUCCEEDED(hr)) {
            break;
        }
        Sleep(500);
    }
    return hr;
}

}  // namespace

// The taskbar is XAML from Windows 11 (build 22000) on: the composition attribute ends up under its background.
bool IsXamlTaskbar() {
    using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    RTL_OSVERSIONINFOW info{sizeof(info)};
    const auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    return fn && fn(&info) == 0 && info.dwBuildNumber >= 22000;
}

void TaskbarStyler::EnsureHook(HWND mainTaskbar) {
    if (injection_.valid()) {
        if (injection_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }
        const HRESULT hr = injection_.get();
        if (SUCCEEDED(hr)) {
            log::Info(L"Taskbar: hook loaded into Explorer");
        } else {
            log::Warn(L"Taskbar: hook not loaded into Explorer ({}), the Windows background stays visible",
                      HResultToString(hr));
        }
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(mainTaskbar, &pid);
    if (pid == 0 || pid == hookedExplorer_) {
        return;
    }
    hookedExplorer_ = pid;  // one attempt per Explorer process (a restarted Explorer gets a new one)
    const std::filesystem::path dll = StageHook();
    if (dll.empty()) {
        log::Warn(L"Taskbar: {} missing next to the executable", kTaskbarHookDllName);
        return;
    }
    if (HANDLE loaded = OpenEventW(SYNCHRONIZE, FALSE, TaskbarHookLoadedEvent(dll.filename().wstring()).c_str())) {
        CloseHandle(loaded);  // this copy is already there (previous run of the application)
        return;
    }
    injection_ = std::async(std::launch::async, [pid, dll]() { return InjectHook(pid, dll); });
}

void TaskbarStyler::Update(const TaskbarSettings& settings) {
    if (!settings.enabled) {
        Restore();
        return;
    }
    if (!visibility_) {
        CoCreateInstance(CLSID_AppVisibility, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&visibility_));
    }
    BOOL startOpen = FALSE;
    if (visibility_ && FAILED(visibility_->IsLauncherVisible(&startOpen))) {
        startOpen = FALSE;
    }
    ScreenWindows screens;
    EnumWindows(CollectWindow, reinterpret_cast<LPARAM>(&screens));

    const std::vector<HWND> taskbars = Taskbars();
    TaskbarLooks looks{};
    for (HWND taskbar : taskbars) {
        const HMONITOR monitor = MonitorFromWindow(taskbar, MONITOR_DEFAULTTONEAREST);
        // Most specific enabled situation first.
        const bool matches[kTaskbarStateCount] = {true, Has(screens.visible, monitor), Has(screens.maximized, monitor),
                                                  startOpen != FALSE};
        size_t chosen = 0;
        for (size_t i = kTaskbarStateCount; i-- > 1;) {
            if (matches[i] && settings.states[i].enabled) {
                chosen = i;
                break;
            }
        }
        const TaskbarAppearance& look = settings.states[chosen];
        if (xamlTaskbar_) {
            if (looks.count < std::size(looks.entries)) {
                TaskbarLookEntry& entry = looks.entries[looks.count++];
                entry.taskbar = reinterpret_cast<uint64_t>(taskbar);
                entry.accent = static_cast<uint32_t>(look.accent);
                std::copy(look.color.begin(), look.color.end(), entry.color);
            }
        } else {
            static constexpr int kStates[kTaskbarAccentCount] = {kAccentDisabled, kAccentGradient, kAccentTransparentGradient,
                                                                 kAccentBlurBehind, kAccentAcrylicBlurBehind};
            SetAccent(taskbar, kStates[static_cast<size_t>(look.accent)],
                      ToAbgr(look.color, look.accent == TaskbarAccent::Acrylic));
        }
    }
    if (xamlTaskbar_) {
        if (!taskbars.empty()) {
            EnsureHook(taskbars.front());
        }
        if (!looksView_) {
            looksMapping_.reset(CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(TaskbarLooks),
                                                   kTaskbarLooksMapping));
            looksView_ = looksMapping_ ? MapViewOfFile(looksMapping_.get(), FILE_MAP_WRITE, 0, 0, sizeof(TaskbarLooks)) : nullptr;
        }
        if (looksView_) {
            // shortcut: no lock with the hook; a torn read shows a wrong look for 100 ms at most.
            std::memcpy(looksView_, &looks, sizeof(looks));
        }
    }
    if (!applied_) {
        log::Info(L"Taskbar styling on ({})", xamlTaskbar_ ? L"Windows 11, Explorer hook" : L"composition attribute");
    }
    applied_ = true;
}

void TaskbarStyler::Restore() {
    if (!applied_) {
        return;
    }
    applied_ = false;
    visibility_.Reset();  // before COM is uninitialized
    if (looksView_) {
        UnmapViewOfFile(looksView_);
        looksView_ = nullptr;
    }
    looksMapping_.reset();  // no shared memory: the hook puts the Windows brushes back
    for (HWND taskbar : Taskbars()) {
        SetAccent(taskbar, kAccentDisabled, 0);
        // Explorer then redraws its own background (what TranslucentTB does on exit).
        SendNotifyMessageW(taskbar, WM_DWMCOMPOSITIONCHANGED, 1, 0);
    }
    log::Info(L"Taskbar styling off");
}

}  // namespace lwe
