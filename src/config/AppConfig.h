#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace lwe {

// Wallpaper families. Each type matches an IWallpaperBackend implementation.
enum class WallpaperType : uint8_t {
    Shader,  // HLSL temps reel, style Shadertoy
    Scene,   // (animated) image + mouse parallax
    Video,   // Media Foundation, decodage materiel
    Web,     // HTML/CSS/JS/WebGL via WebView2
};

const char* ToString(WallpaperType type) noexcept;
std::optional<WallpaperType> ParseWallpaperType(std::string_view text) noexcept;
std::optional<WallpaperType> GuessWallpaperType(const std::filesystem::path& file);

using Color = std::array<float, 4>;
using ParamValue = std::variant<float, bool, Color>;
using ParamMap = std::map<std::string, ParamValue, std::less<>>;

// Persistent reference to a wallpaper (what is written to config.json).
struct WallpaperRef {
    WallpaperType type = WallpaperType::Shader;
    std::filesystem::path source;  // relative to the exe folder, or absolute

    bool Empty() const noexcept { return source.empty(); }
    bool operator==(const WallpaperRef&) const = default;
};

// Full description passed to a backend when it is initialized.
struct WallpaperDesc {
    WallpaperType type = WallpaperType::Shader;
    std::filesystem::path source;  // absolute path; empty = built-in fallback shader
    ParamMap params;               // user settings (speed, hue, audio sensitivity...)
};

enum class LayoutMode : uint8_t {
    PerMonitor,  // one independent wallpaper per screen
    Span,        // a single wallpaper stretched over the rectangle enclosing all screens
};

struct PauseRules {
    bool onFullscreenApp = true;   // fullscreen or borderless game / application on that screen
    bool onMaximizedApp = false;   // maximized window covering the screen
    bool onBattery = true;
    bool onDisplayOff = true;
    bool onSessionLocked = true;
    bool releaseGpuResources = true;  // DXGI Trim() + release of non-critical resources while paused
};

struct AudioSettings {
    float volume = 0.5f;  // volume of video/web wallpapers
    bool muted = false;
    bool reactive = true;  // capture WASAPI loopback + FFT
    float sensitivity = 1.0f;
    bool autoGain = true;  // raises quiet sources (up to +18 dB)
    float beatSensitivity = 1.0f;  // 0.25 (clear beats only) to 2
    float attackMs = 10.0f;        // rise of the bass / mid / treble levels
    float releaseMs = 200.0f;      // descente
};

// Transition between two wallpapers (manual change, playlist, schedule).
enum class TransitionType : uint8_t { Fade, Dissolve, Wipe, ZoomFade, Random };
inline constexpr int kTransitionTypeCount = 5;  // Random compris

const char* ToString(TransitionType type) noexcept;
std::optional<TransitionType> ParseTransitionType(std::string_view text) noexcept;
// Random -> a concrete type chosen from random01 in [0, 1[; other types are unchanged.
TransitionType ResolveTransitionType(TransitionType type, float random01) noexcept;

struct TransitionSettings {
    TransitionType type = TransitionType::Fade;
    float seconds = 1.0f;  // 0 = hard cut, 3 at most

    bool operator==(const TransitionSettings&) const = default;
};

struct PlaylistSettings {
    bool enabled = false;
    uint32_t intervalMinutes = 15;
    bool shuffle = false;
    bool advanceOnStartup = false;
    std::vector<std::filesystem::path> items;
    bool customTransition = false;  // sinon : transition globale (Parametres)
    TransitionSettings transition;
};

// --- Raccourcis clavier globaux -------------------------------------------------------------
enum class HotkeyAction : uint8_t { Next, Previous, Pause, Mute, TogglePanel };
inline constexpr size_t kHotkeyActionCount = 5;
const char* ToString(HotkeyAction action) noexcept;  // stable JSON key

// Combination: MOD_ALT (1) | MOD_CONTROL (2) | MOD_SHIFT (4) | MOD_WIN (8) modifiers + virtual key code.
struct Hotkey {
    uint32_t modifiers = 0;
    uint32_t key = 0;  // 0 = no hotkey
    bool Empty() const noexcept { return key == 0; }
    bool operator==(const Hotkey&) const = default;
};
// "Ctrl+Alt+Right" (JSON) <-> Hotkey; FormatHotkey(..., true) gives a readable, translated label ("Ctrl + Alt + Right arrow").
std::string FormatHotkey(const Hotkey& hotkey, bool display = false);
std::optional<Hotkey> ParseHotkey(std::string_view text);

struct HotkeySettings {
    bool enabled = true;
    std::array<Hotkey, kHotkeyActionCount> keys = DefaultHotkeys();
    static std::array<Hotkey, kHotkeyActionCount> DefaultHotkeys() noexcept;
};

// --- Planification ---------------------------------------------------------------------------
enum class ScheduleMode : uint8_t { TimeSlots, Sun, Theme };

struct TimeSlot {
    uint32_t startMinutes = 7 * 60;  // minutes since midnight
    uint32_t endMinutes = 19 * 60;   // end excluded; end <= start: the slot goes past midnight
    WallpaperRef wallpaper;
    bool operator==(const TimeSlot&) const = default;
};

struct ScheduleSettings {
    bool enabled = false;
    ScheduleMode mode = ScheduleMode::TimeSlots;
    std::vector<TimeSlot> slots;
    // Sun: coordinates typed by hand (no geolocation), offsets in minutes.
    double latitude = 48.8566;
    double longitude = 2.3522;
    int sunriseOffsetMinutes = 0;
    int sunsetOffsetMinutes = 0;
    WallpaperRef dayWallpaper;
    WallpaperRef nightWallpaper;
    // Windows light / dark theme (AppsUseLightTheme).
    WallpaperRef lightWallpaper;
    WallpaperRef darkWallpaper;
};

// --- Profils ---------------------------------------------------------------------------------
struct Profile {
    std::string name;
    uint32_t fpsLimit = 60;
    float renderScale = 1.0f;
    bool pauseOnFullscreen = true;
    bool pauseOnMaximized = false;
    bool pauseOnBattery = true;
    float volume = 0.5f;
    bool muted = false;
    bool operator==(const Profile&) const = default;
};

// Automatic switch: when the executable (e.g. "game.exe", case-insensitive) is in the foreground.
struct ProfileRule {
    std::string executable;
    std::string profile;
    bool operator==(const ProfileRule&) const = default;
};

struct ProfileSettings {
    std::string active;        // profile picked by hand ("" = base settings, no profile)
    bool autoSwitch = true;    // per-executable rules
    std::string batteryProfile = "Battery";  // applied on battery ("" = none)
    std::vector<ProfileRule> rules;
    std::vector<Profile> profiles = DefaultProfiles();
    static std::vector<Profile> DefaultProfiles();
};

// --- Overlay effects (per wallpaper) -------------------------------------------------------------
// Post effects applied to the final image (shader, video, image; not web wallpapers, which draw themselves).
enum class EffectId : uint8_t { Chromatic, Blur, Bloom, Vignette, Grain, Scanlines };
inline constexpr size_t kEffectCount = 6;
enum class OverlayType : uint8_t { None, Rain, Snow, Fireflies, Dust };
inline constexpr size_t kOverlayCount = 5;
const char* ToString(EffectId effect) noexcept;
const char* ToString(OverlayType overlay) noexcept;

struct EffectSettings {
    std::array<float, kEffectCount> strength{};  // 0 = off (no cost), 1 = strong
    std::array<EffectId, kEffectCount> order{EffectId::Chromatic, EffectId::Blur,  EffectId::Bloom,
                                             EffectId::Vignette,  EffectId::Grain, EffectId::Scanlines};
    OverlayType overlay = OverlayType::None;
    float overlayIntensity = 0.6f;
    float overlayAudio = 0.5f;   // reaction to bass / beats
    float overlayMouse = 0.5f;   // reaction to the mouse
    bool ripples = false;        // ripples when clicking the desktop
    float rippleStrength = 0.5f;
    bool trail = false;          // glowing trail behind the cursor
    Color trailColor{0.55f, 0.42f, 1.0f, 1.0f};

    float Strength(EffectId effect) const noexcept { return strength[static_cast<size_t>(effect)]; }
    // At least one effect, overlay or interaction active: otherwise the wallpaper is drawn directly, at no cost.
    bool Active() const noexcept;
    // Must be redrawn every frame even when the wallpaper did not change (grain, particles).
    bool Animated() const noexcept;
    bool operator==(const EffectSettings&) const = default;
};

// System integration for web wallpapers (collected only when a page subscribes).
struct IntegrationSettings {
    bool media = true;        // track now playing (Windows media controls)
    bool systemStats = true;  // CPU, RAM, GPU, batterie
};

// Accessibility: "Show animations in Windows" (SPI_GETCLIENTAREAANIMATION).
enum class ReducedMotion : uint8_t { Auto, On, Off };

// Windows lock screen (still image only: Windows lets nothing animate there).
enum class LockScreenMode : uint8_t { Off, Image, Follow };
struct LockScreenSettings {
    LockScreenMode mode = LockScreenMode::Off;  // Image: chosen image; Follow: capture of the desktop wallpaper
    std::filesystem::path image;                // Image mode
    std::filesystem::path originalBackup;       // copy of the Windows image before the first change
    bool operator==(const LockScreenSettings&) const = default;
};

// Taskbar look (TranslucentTB style): one appearance per situation, the most specific enabled one wins
// (Start open > maximized window > visible window > desktop).
enum class TaskbarAccent : uint8_t { Normal, Opaque, Clear, Blur, Acrylic };
inline constexpr size_t kTaskbarAccentCount = 5;
enum class TaskbarState : uint8_t { Desktop, VisibleWindow, MaximizedWindow, StartOpen };
inline constexpr size_t kTaskbarStateCount = 4;
const char* ToString(TaskbarAccent accent) noexcept;
const char* ToString(TaskbarState state) noexcept;

struct TaskbarAppearance {
    bool enabled = true;  // always true for Desktop
    TaskbarAccent accent = TaskbarAccent::Clear;
    Color color{0.0f, 0.0f, 0.0f, 0.0f};  // tint (alpha = opacity); ignored by Normal
    bool operator==(const TaskbarAppearance&) const = default;
};

struct TaskbarSettings {
    bool enabled = false;
    std::array<TaskbarAppearance, kTaskbarStateCount> states{{
        {true, TaskbarAccent::Clear, {0.0f, 0.0f, 0.0f, 0.0f}},
        {false, TaskbarAccent::Blur, {0.0f, 0.0f, 0.0f, 0.25f}},
        {true, TaskbarAccent::Acrylic, {0.06f, 0.06f, 0.09f, 0.6f}},
        {false, TaskbarAccent::Normal, {0.0f, 0.0f, 0.0f, 1.0f}},
    }};
    bool operator==(const TaskbarSettings&) const = default;
};

// Interface feel: animations, particles and sounds (also muted by reduced motion mode).
struct InterfaceSettings {
    bool animations = true;
    bool particles = true;  // confetti, sparks, hearts
    bool sounds = true;
    float soundVolume = 0.5f;
    bool operator==(const InterfaceSettings&) const = default;
};

struct AppConfig {
    // v2: renamed to WallEnginePaper, start with Windows on by default.
    static constexpr int kCurrentVersion = 2;

    int version = kCurrentVersion;
    uint32_t fpsLimit = 60;
    float renderScale = 1.0f;  // < 1: rendered at a lower resolution, then stretched by the DWM (saves GPU)
    LayoutMode layout = LayoutMode::PerMonitor;

    WallpaperRef defaultWallpaper{WallpaperType::Shader, L"assets/shaders/aurora.hlsl"};
    WallpaperRef spanWallpaper;
    std::map<std::string, WallpaperRef> monitorWallpapers;  // key = stable screen identifier (UTF-8)
    std::map<std::string, ParamMap> wallpaperSettings;      // key = WallpaperSettingsKey(source)
    std::map<std::string, EffectSettings> effects;          // key = WallpaperSettingsKey(source)

    PauseRules pause;
    AudioSettings audio;
    PlaylistSettings playlist;
    TransitionSettings transition;
    HotkeySettings hotkeys;
    ScheduleSettings schedule;
    ProfileSettings profiles;
    ReducedMotion reducedMotion = ReducedMotion::Auto;
    IntegrationSettings integration;
    bool associateWep = false;
    std::string language = "auto";
    bool hdrOutput = false;  // scRGB FP16 output on HDR screens (otherwise sRGB, handled by Windows)
    LockScreenSettings lockScreen;
    TaskbarSettings taskbar;
    InterfaceSettings ui;
    bool startWithWindows = true;
    std::vector<std::filesystem::path> libraryFolders;

    void Sanitize();
};

// Stable key (lowercase, '/' separators) indexing the settings of a wallpaper.
std::string WallpaperSettingsKey(const std::filesystem::path& source);

std::string SerializeConfig(const AppConfig& config);
// Configuration pieces exchanged in .wep packages (project.json: "settings", "effects").
std::string SerializeParams(const ParamMap& params);
ParamMap ParseParams(std::string_view json);
std::string SerializeEffects(const EffectSettings& effects);
EffectSettings ParseEffects(std::string_view json);
bool DeserializeConfig(std::string_view text, AppConfig& out, std::string& error);

}  // namespace lwe
