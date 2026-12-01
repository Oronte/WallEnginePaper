#pragma once

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <random>
#include <vector>

#include "app/AppServices.h"
#include "audio/AudioCapture.h"
#include "control/HotkeyManager.h"
#include "control/Profiles.h"
#include "system/LockScreen.h"
#include "system/Taskbar.h"
#include "system/MediaSession.h"
#include "system/SystemStats.h"
#include "config/ConfigManager.h"
#include "core/Win32Util.h"
#include "desktop/DesktopHost.h"
#include "desktop/MonitorContext.h"
#include "input/InputForwarder.h"
#include "library/Library.h"
#include "render/FrameLimiter.h"
#include "system/GpuUsage.h"
#include "render/RenderDevice.h"
#include "ui/ControlPanel.h"
#include "ui/TrayIcon.h"
#include "watchdog/PerformanceWatchdog.h"

namespace lwe {

struct CommandLineOptions {
    bool quit = false;                        // --quit: closes the running instance
    bool minimized = false;                   // --minimized: starts without opening the UI (Windows startup)
    double exitAfterSeconds = 0.0;            // --exit-after <s> : arret automatique (tests)
    std::filesystem::path wallpaperOverride;  // --wallpaper <file>: forces a wallpaper (not saved)
    bool audioDebug = false;                  // --audio-debug: audio statistics in the log every second
    bool noAutoPause = false;                 // --no-autopause: ignores fullscreen / battery (measurements)
    double nextEverySeconds = 0.0;            // --next-every <s>: periodic next wallpaper (transition tests)
    std::filesystem::path capturePath;        // --capture <png>: image of the first screen after --capture-delay s
    double captureDelaySeconds = 4.0;
    uint32_t captureWidth = 960;              // --capture-width <px> (0 = screen size)
    bool captureDone = false;
    bool gpuTiming = false;                   // --gpu-timing: GPU usage of the process in the log (measurements)
    bool forceHdr = false;                    // --force-hdr: scRGB output even on an SDR screen (tests)
    std::wstring uiTab;                       // --ui-tab <onglet> : onglet affiche a l'ouverture
    std::filesystem::path editPath;           // --edit <file.hlsl>: opens the editor on this shader
    std::filesystem::path captureUiPath;      // --capture-ui <png>: capture of the window after --capture-delay
    bool captureUiDone = false;
    std::filesystem::path importPath;         // --import <file>: imports (double-click on a .wep)
};

CommandLineOptions ParseCommandLine();

// Orchestrator: hidden control window (system messages, tray), paced render loop,
// per-screen surface lifetime, pause rules, playlist and configuration UI.
class Application final : public IAppServices {
public:
    Application(HINSTANCE instance, CommandLineOptions options);
    ~Application() override;
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int Run();

    // --- IAppServices ------------------------------------------------------------------------
    ConfigManager& Config() override { return config_; }
    RenderDevice& Device() override { return device_; }
    const Library& GetLibrary() const override { return library_; }
    void RescanLibrary() override;
    bool ImportIntoLibrary(const std::filesystem::path& file, std::wstring& error) override;
    bool ExportPackage(const LibraryItem& item, const std::filesystem::path& output, const std::filesystem::path& preview,
                       std::wstring& error) override;
    void SetFileAssociation(bool enabled) override;
    void SetLanguage(const std::string& language) override;
    void SetHdrOutput(bool enabled) override;
    void SetLockScreenMode(LockScreenMode mode) override;
    void SetLockScreenImage(const std::filesystem::path& image) override;
    bool UseOnLockScreen(const LibraryItem& item, std::wstring& error) override;
    void RestoreLockScreen() override;
    LockScreenStatus LockScreenState() const override;
    void OpenUrl(const std::wstring& url) override;
    void SetLibraryFolders(std::vector<std::filesystem::path> folders) override;
    std::vector<MonitorEntry> Monitors() const override;
    std::vector<SurfaceStatusInfo> Surfaces() const override;
    void ApplyWallpaper(const LibraryItem& item, const std::string& monitorId) override;
    void SetWallpaperParameter(const LibraryItem& item, const std::string& name, const ParamValue& value) override;
    void SetWallpaperEffects(const LibraryItem& item, const EffectSettings& effects) override;
    void ResetWallpaperEffects(const LibraryItem& item) override;
    void ResetWallpaperParameters(const LibraryItem& item) override;
    void NextWallpaper() override;
    void PreviousWallpaper() override;
    IWallpaperBackend* LiveBackendFor(const LibraryItem& item) override;
    void SetVolume(float volume) override;
    void SetMuted(bool muted) override;
    void SetAudioReactive(bool reactive) override;
    void SetAudioSensitivity(float sensitivity) override;
    void SetAudioAutoGain(bool enabled) override;
    void SetAudioBeatSensitivity(float sensitivity) override;
    void SetAudioSmoothing(float attackMs, float releaseMs) override;
    void CurrentAudio(AudioSpectrum& out) const override;
    std::wstring AudioDeviceName() const override { return audioCapture_.DeviceName(); }
    bool IsManuallyPaused() const override { return (pauseReasons_ & kPauseManual) != 0; }
    void SetManualPause(bool paused) override { SetPauseReason(kPauseManual, paused); }
    std::wstring StatusText() const override;
    bool IsRendering() const override;
    float MeasuredFps() const override { return measuredFps_; }
    void SetFpsLimit(uint32_t fps) override;
    void SetRenderScale(float scale) override;
    void SetLayout(LayoutMode layout) override;
    void SetStartWithWindows(bool enabled) override;
    void RestartPlaylistTimer() override;
    double MinutesUntilPlaylistChange() const override;
    void ApplyHotkeys() override;
    void SuspendHotkeys(bool suspended) override;
    HotkeyStatus HotkeyState(HotkeyAction action) const override { return hotkeys_.Status(action); }
    void RefreshAutomation() override;
    std::wstring ScheduleStatus() const override { return scheduleStatus_; }
    const EffectiveSettings& Effective() const override { return effective_; }
    bool SystemAnimationsEnabled() const override { return systemAnimations_; }
    void OpenConfigFolder() override;
    void OpenLogFile() override;

private:
    enum PauseReason : uint32_t {
        kPauseManual = 1u << 0,
        kPauseDisplayOff = 1u << 1,
        kPauseSessionLocked = 1u << 2,
        kPauseBattery = 1u << 3,
    };

    bool Initialize();
    void Shutdown();
    bool CreateControlWindow();
    void RunMessageLoop();

    void RebuildSurfaces();
    void ScheduleRebuild();
    void DestroySurfaces();
    void InstallWallpaper(MonitorContext& surface, const WallpaperDesc& desc, const TransitionRequest& transition = {});
    // Setting -> concrete transition (random type resolved, seed drawn); hard cut when disabled.
    TransitionRequest MakeTransition(const TransitionSettings& settings);
    const TransitionSettings& PlaylistTransition() const;
    WallpaperRef AssignedWallpaper(const MonitorInfo& monitor) const;
    void AssignWallpaper(const MonitorInfo& monitor, const WallpaperRef& ref);
    std::wstring MonitorLabel(const MonitorInfo& monitor) const;

    FrameTiming NextTiming();
    void RenderFrame();
    void UpdateIdleState(bool anyPresented);
    void RecoverFromDeviceLoss();

    void SetPauseReason(uint32_t reason, bool active);
    bool IsPaused() const noexcept { return pauseReasons_ != 0; }
    bool AnySurfaceRunning() const;
    void ApplyPauseState();
    void ApplyAudioOutput();
    void UpdateAudioCapture();
    void ReplaceFailedBackends();
    void WatchdogTick();
    PauseRules EffectivePauseRules() const;
    void MaintenanceTick();
    void PlaylistTick();
    std::vector<const LibraryItem*> RotationCandidates() const;
    void AdvanceWallpapers(int direction = 1);
    void ApplyWallpaperRef(const WallpaperRef& ref, const std::string& monitorId, const TransitionRequest& transition);
    void RememberCurrent(const MonitorContext& surface);
    EffectSettings EffectsFor(const std::filesystem::path& source) const;

    // Profiles and accessibility: effective settings recomputed, only the differences are applied.
    void RefreshEffectiveSettings(const std::string& profile);
    std::string DesiredProfile() const;
    void ProfileTick();
    void ScheduleTick(bool force);
    bool ScheduleOwnsWallpaper() const;
    void OnHotkey(HotkeyAction action);
    void ToggleControlPanel();
    void ImportFromCommandLine();
    // System data for web wallpapers: collected only when a visible page subscribes to it.
    void SystemFeedsTick();
    void LockScreenTick();
    void StartLockScreenJob(const std::filesystem::path& image);
    bool CaptureForLockScreen(MonitorContext& surface, bool fixedImage);
    MonitorContext* PrimarySurface() const;
    void RefreshTheme();

    void OpenControlPanel();
    void CloseControlPanel();
    void RenderControlPanel();

    void ShowTrayMenu();
    void ExecuteCommand(UINT command);
    void UpdateTrayTooltip();
    void LogSessionStatistics() const;
    double ProcessCpuMs() const;

    static LRESULT CALLBACK StaticWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    HINSTANCE instance_;
    CommandLineOptions options_;
    UniqueHandle instanceMutex_;

    ConfigManager config_;
    RenderDevice device_;
    DesktopHost desktop_;
    InputForwarder input_;
    Library library_;
    PerformanceWatchdog watchdog_;
    FrameLimiter limiter_;
    FrameLimiter uiLimiter_;
    TrayIcon tray_;
    AudioCapture audioCapture_;
    AudioSpectrum audio_;  // spectrum of the current frame (global sensitivity applied)
    // Declared after device_/desktop_: destroyed before them.
    std::vector<MonitorInfo> monitors_;
    std::vector<std::unique_ptr<MonitorContext>> surfaces_;
    std::unique_ptr<ControlPanel> panel_;

    HWND controlWindow_ = nullptr;
    UINT taskbarCreatedMessage_ = 0;
    HPOWERNOTIFY displayNotification_ = nullptr;
    bool sessionNotificationsRegistered_ = false;

    uint32_t pauseReasons_ = 0;
    bool running_ = false;
    bool shutDown_ = false;
    bool trayHintShown_ = false;
    bool mediaFoundationStarted_ = false;

    int64_t qpcFrequency_ = 1;
    int64_t qpcStart_ = 0;
    int64_t qpcLast_ = 0;
    int64_t uiQpcLast_ = 0;
    uint64_t frameIndex_ = 0;
    uint64_t startTickMs_ = 0;
    uint64_t loopWakeups_ = 0;
    uint64_t framesRendered_ = 0;
    uint32_t ticksWithoutSurface_ = 0;

    uint64_t fpsWindowStartMs_ = 0;
    uint64_t fpsWindowFrames_ = 0;
    float measuredFps_ = 0.0f;

    std::map<std::string, int> failureRetries_;  // per screen: one retry before the fallback shader
    uint64_t playlistAnchorMs_ = 0;
    uint64_t lastForcedNextMs_ = 0;
    // Idle: no surface has presented anything for a while and the mouse is still (still image,
    // video between two slow frames...) -> the loop only wakes up ~10 times per second.
    uint32_t idleFrames_ = 0;
    int64_t idleUntilQpc_ = 0;
    POINT lastCursor_{};
    bool lastPrimaryDown_ = false;
    // Steady-state measurement: CPU time and frames after 5 s (loading excluded).
    double warmCpuMs_ = -1.0;
    uint64_t warmTickMs_ = 0;
    uint64_t warmFrames_ = 0;
    // --gpu-timing: GPU usage of this process, averaged over the steady state.
    GpuUsage gpuUsage_;
    double gpuRenderSum_ = 0.0;
    double gpuDecodeSum_ = 0.0;
    uint32_t gpuSamples_ = 0;
    std::mt19937 random_{std::random_device{}()};

    HotkeyManager hotkeys_;
    EffectiveSettings effective_;
    std::string pendingProfile_;
    int pendingProfileTicks_ = 0;
    bool systemAnimations_ = true;
    bool lightTheme_ = true;
    WallpaperRef scheduleTarget_;  // last wallpaper imposed by the schedule
    std::wstring scheduleStatus_;
    std::map<std::string, std::vector<WallpaperRef>> history_;

    MediaSession media_;
    TaskbarStyler taskbar_;

    // Lock screen: one send to Windows at a time (MTA thread), the next one waits.
    std::future<LockScreenResult> lockJob_;
    std::filesystem::path lockJobImage_;
    std::filesystem::path lockQueued_;
    LockScreenStatus lockStatus_;
    std::filesystem::path lockFollowed_;  // Follow mode: wallpaper already sent
    uint64_t lockDueMs_ = 0;              // Follow mode: wallpaper change seen, send at this time
    std::filesystem::path lockCapture_;   // expected capture (written by the renderer)
    uintmax_t lockCaptureSize_ = 0;
    uint64_t lockCaptureDeadlineMs_ = 0;
    bool lockCaptureFixed_ = false;       // capture for Image mode (becomes the chosen image)
    uint32_t lockCaptureCounter_ = 0;
    SystemStats stats_;
    MediaInfo mediaInfo_;
    uint64_t mediaSerial_ = 0;
    SystemStatsInfo statsInfo_;
    uint64_t statsSerial_ = 0;
    ThemeInfo theme_;
    uint64_t themeSerial_ = 0;  // per screen: previous wallpapers (Previous wallpaper)
};

}  // namespace lwe
