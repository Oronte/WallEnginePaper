#pragma once

#include <windows.h>
#include <shobjidl_core.h>
#include <wrl/client.h>

#include <future>

#include "config/AppConfig.h"
#include "core/Win32Util.h"

namespace lwe {

// Taskbar look, TranslucentTB style, one look per taskbar (Shell_TrayWnd, Shell_SecondaryTrayWnd) chosen from
// what its screen shows. Windows 11: WallEnginePaperTaskbar.dll is loaded into Explorer (XAML diagnostics, like
// TranslucentTB) and draws the looks in the taskbar's XAML (the composition attribute renders black or dimmed
// there). Windows 10: SetWindowCompositionAttribute, the undocumented call Explorer uses itself; Explorer resets
// it on many events (Start, hover), so Update() is called often.
bool IsXamlTaskbar();

class TaskbarStyler {
public:
    ~TaskbarStyler() { Restore(); }

    // Looks at each screen (Start open, maximized or visible window) and applies the matching appearance.
    void Update(const TaskbarSettings& settings);
    // Gives the taskbars their Windows look back (feature turned off, application closing).
    void Restore();

private:
    // Loads the hook into the Explorer showing the taskbar (once per Explorer process, in the background).
    void EnsureHook(HWND mainTaskbar);

    bool applied_ = false;
    Microsoft::WRL::ComPtr<IAppVisibility> visibility_;  // Start menu open (IsLauncherVisible)
    const bool xamlTaskbar_ = IsXamlTaskbar();            // Windows 11: looks drawn by the hook
    UniqueHandle looksMapping_;                           // TaskbarLooks shared with the hook
    void* looksView_ = nullptr;
    DWORD hookedExplorer_ = 0;
    std::future<HRESULT> injection_;
};

}  // namespace lwe
