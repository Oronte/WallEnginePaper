#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "control/HotkeyManager.h"
#include "control/Profiles.h"
#include "desktop/MonitorEnumerator.h"
#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

class ConfigManager;
class RenderDevice;
class Library;
struct LibraryItem;

struct MonitorEntry {
    MonitorInfo info;
    int number = 0;      // 1, 2, ... (main screen = 1)
    std::wstring label;  // "Screen 1 · LF24T35"
};

struct SurfaceStatusInfo {
    std::string monitorId;  // kSpanMonitorId in span mode
    std::wstring label;
    RECT bounds{};
    std::filesystem::path source;  // displayed wallpaper (absolute; empty = fallback shader)
    bool paused = false;
    bool autoPaused = false;  // covered by a fullscreen application
    bool hdr = false;         // screen in HDR mode
    bool hdrActive = false;   // scRGB FP16 output in use
    float sdrWhiteNits = 80.0f;
};

// Lock screen state for the user interface.
struct LockScreenStatus {
    bool busy = false;               // image being prepared or sent to Windows
    std::wstring lastError;          // last error (empty if the last operation succeeded)
    std::filesystem::path lastImage;  // last image set successfully
    bool canRestore = false;         // a copy of the original Windows image exists
};

// What the user interface can read and drive. Implemented by Application: the UI knows nothing about
// the surfaces, the render loop or the Windows desktop.
class IAppServices {
public:
    virtual ~IAppServices() = default;

    virtual ConfigManager& Config() = 0;
    virtual RenderDevice& Device() = 0;

    // Bibliotheque
    virtual const Library& GetLibrary() const = 0;
    virtual void RescanLibrary() = 0;
    // Wallpaper (file, project.json folder) or .wep package; the package settings and effects are restored.
    virtual bool ImportIntoLibrary(const std::filesystem::path& file, std::wstring& error) = 0;
    virtual bool ExportPackage(const LibraryItem& item, const std::filesystem::path& output,
                               const std::filesystem::path& preview, std::wstring& error) = 0;
    virtual void SetFileAssociation(bool enabled) = 0;
    virtual void SetLanguage(const std::string& language) = 0;  // "auto", "fr", "en"
    virtual void SetHdrOutput(bool enabled) = 0;

    // --- Lock screen (still image) ---
    virtual void SetLockScreenMode(LockScreenMode mode) = 0;
    virtual void SetLockScreenImage(const std::filesystem::path& image) = 0;  // switches to Image mode
    // Image: the file itself; other types: capture of the screen showing it. false + error otherwise.
    virtual bool UseOnLockScreen(const LibraryItem& item, std::wstring& error) = 0;
    virtual void RestoreLockScreen() = 0;  // puts back the Windows image copied before the first change
    virtual LockScreenStatus LockScreenState() const = 0;

    // Opens an address in the default browser ("Donate" button): a user action, the application
    // itself never connects to anything.
    virtual void OpenUrl(const std::wstring& url) = 0;
    virtual void SetLibraryFolders(std::vector<std::filesystem::path> folders) = 0;

    // Screens and displayed wallpapers
    virtual std::vector<MonitorEntry> Monitors() const = 0;
    virtual std::vector<SurfaceStatusInfo> Surfaces() const = 0;
    virtual void ApplyWallpaper(const LibraryItem& item, const std::string& monitorId) = 0;  // "" = all
    virtual void SetWallpaperParameter(const LibraryItem& item, const std::string& name, const ParamValue& value) = 0;
    virtual void ResetWallpaperParameters(const LibraryItem& item) = 0;
    // Wallpaper overlay effects (post effects, particles, ripples, trail).
    virtual void SetWallpaperEffects(const LibraryItem& item, const EffectSettings& effects) = 0;
    virtual void ResetWallpaperEffects(const LibraryItem& item) = 0;
    virtual void NextWallpaper() = 0;
    virtual void PreviousWallpaper() = 0;
    // Backend currently showing this wallpaper (settings of web wallpapers, which have no preview), or nullptr.
    virtual IWallpaperBackend* LiveBackendFor(const LibraryItem& item) = 0;

    // Audio of video / web wallpapers
    virtual void SetVolume(float volume) = 0;
    virtual void SetMuted(bool muted) = 0;

    // Audio reactivity (capture of the sound played by the PC + spectrum)
    virtual void SetAudioReactive(bool reactive) = 0;
    virtual void SetAudioSensitivity(float sensitivity) = 0;
    virtual void SetAudioAutoGain(bool enabled) = 0;
    virtual void SetAudioBeatSensitivity(float sensitivity) = 0;
    virtual void SetAudioSmoothing(float attackMs, float releaseMs) = 0;
    virtual void CurrentAudio(AudioSpectrum& out) const = 0;  // current spectrum (global sensitivity applied)
    virtual std::wstring AudioDeviceName() const = 0;

    // State and performance
    virtual bool IsManuallyPaused() const = 0;
    virtual void SetManualPause(bool paused) = 0;
    virtual std::wstring StatusText() const = 0;
    virtual bool IsRendering() const = 0;
    virtual float MeasuredFps() const = 0;
    virtual void SetFpsLimit(uint32_t fps) = 0;
    virtual void SetRenderScale(float scale) = 0;
    virtual void SetLayout(LayoutMode layout) = 0;

    // Demarrage, playlist, divers
    virtual void SetStartWithWindows(bool enabled) = 0;
    virtual void RestartPlaylistTimer() = 0;
    virtual double MinutesUntilPlaylistChange() const = 0;
    // Raccourcis, planification, profils, accessibilite
    virtual void ApplyHotkeys() = 0;                  // after the hotkeys were changed
    virtual void SuspendHotkeys(bool suspended) = 0;  // while a hotkey is being typed in the UI
    virtual HotkeyStatus HotkeyState(HotkeyAction action) const = 0;
    virtual void RefreshAutomation() = 0;             // scheduling, profiles or accessibility changed
    virtual std::wstring ScheduleStatus() const = 0;
    virtual const EffectiveSettings& Effective() const = 0;
    virtual bool SystemAnimationsEnabled() const = 0;

    virtual void OpenConfigFolder() = 0;
    virtual void OpenLogFile() = 0;
};

}  // namespace lwe
