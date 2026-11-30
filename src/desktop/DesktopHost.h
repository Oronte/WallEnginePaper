#pragma once

#include <windows.h>

namespace lwe {

enum class DesktopLayout {
    Unknown,
    // Windows 10 -> 11 23H2: after 0x052C, the icons (SHELLDLL_DefView) move into a top-level
    // WorkerW and a second WorkerW, right behind it, receives the wallpaper.
    Legacy,
    // Windows 11 24H2+ ("raised desktop"): SHELLDLL_DefView and the wallpaper WorkerW are
    // both children of Progman. Our surfaces are inserted between them in the Z order.
    Raised,
};

// Attaches the render windows behind the desktop icons and restores the desktop at the end.
class DesktopHost {
public:
    // Finds (or has Explorer create) the wallpaper layer. Idempotent.
    bool Attach();
    bool IsAttached() const noexcept;

    DesktopLayout Layout() const noexcept { return layout_; }
    HWND Parent() const noexcept { return parent_; }

    // Creates a child window covering `screenRect` (physical screen coordinates) in the wallpaper
    // layer, at the right place in the Z order. Returns nullptr on failure.
    HWND CreateSurfaceWindow(const RECT& screenRect, const wchar_t* className, HINSTANCE instance) const;

    // Forces Explorer to repaint the native wallpaper (no black / frozen leftover after us).
    // Call once all the surfaces are destroyed.
    void RestoreDesktop() const;

    // Minimal stateless version, usable from an unhandled exception filter.
    static void EmergencyRestore() noexcept;

    static bool IsLayered(HWND window) noexcept;
    static void SetLayered(HWND window, bool layered) noexcept;

    // True when `root` is a desktop root window (Progman / WorkerW).
    static bool IsShellDesktopWindow(HWND root) noexcept;

private:
    bool Locate(bool allowProgmanFallback);
    RECT ToParentCoordinates(const RECT& screenRect) const;

    HWND progman_ = nullptr;
    HWND defView_ = nullptr; // SHELLDLL_DefView: the view that holds the icons
    HWND workerw_ = nullptr; // wallpaper WorkerW
    HWND parent_ = nullptr; // actual parent of our surfaces
    DesktopLayout layout_ = DesktopLayout::Unknown;
};

}  // namespace lwe
