#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

// Shared by WallEnginePaper.exe and WallEnginePaperTaskbar.dll (loaded into Explorer, Windows 11).
namespace lwe {

// COM class of the XAML diagnostics "TAP" that Explorer instantiates (InitializeXamlDiagnosticsEx).
inline constexpr CLSID kTaskbarHookClsid = {0xaf268ec6, 0xa21c, 0x4843, {0x81, 0x1d, 0xdf, 0xbc, 0x27, 0xf6, 0x50, 0x74}};

// Shared memory written by the application, read by the hook 10 times per second: the look of each taskbar.
// It exists only while the custom look is on; the handle dies with the application, so a crash also brings
// the Windows look back.
inline constexpr wchar_t kTaskbarLooksMapping[] = L"Local\\WallEnginePaper.TaskbarLooks";

struct TaskbarLookEntry {
    uint64_t taskbar;  // HWND of Shell_TrayWnd / Shell_SecondaryTrayWnd
    uint32_t accent;   // TaskbarAccent (0 Normal, 1 Opaque, 2 Clear, 3 Blur, 4 Acrylic)
    float color[4];    // RGBA 0..1
};
struct TaskbarLooks {
    uint32_t count;
    TaskbarLookEntry entries[16];
};

// Created by each copy of the hook once loaded in Explorer (named after its file): the same copy is never
// injected twice into the same Explorer, while a new build still gets loaded.
inline std::wstring TaskbarHookLoadedEvent(const std::wstring& dllFileName) {
    return L"Local\\WallEnginePaper.TaskbarHookLoaded." + dllFileName;
}

inline constexpr wchar_t kTaskbarHookDllName[] = L"WallEnginePaperTaskbar.dll";

}  // namespace lwe
