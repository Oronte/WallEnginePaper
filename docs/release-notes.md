## WallEnginePaper 2.2

Animated wallpaper engine for Windows 10/11, 100% local: no network request, no account, no telemetry.

### What's new
- **Taskbar** page, TranslucentTB style: the Windows taskbar becomes opaque, transparent, blurred or acrylic, with a tint and its opacity. One look per situation (desktop, visible window, maximized window, Start menu open), chosen for each screen. Turned off or when the application closes, the Windows look comes back.
- On Windows 11, the taskbar draws its background in XAML: a small module (`WallEnginePaperTaskbar.dll`) is loaded into Explorer to draw the chosen look there, the same technique as TranslucentTB. No administrator rights; some antivirus software may flag this kind of loading. On Windows 10, the classic composition effect is used.

### Files
- `WallEnginePaper-x.y.z-setup.exe`: per-user installer (no administrator rights), optional start with Windows, clean uninstall.
- `WallEnginePaper-x.y.z-portable.zip`: portable version (executable + bundled wallpapers).
- `WallEnginePaper-x.y.z-symbols.zip`: debug symbols (`.pdb`).
