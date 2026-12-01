#pragma once

#include <windows.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app/AppServices.h"
#include "effects/Interaction.h"
#include "render/EffectsRenderer.h"
#include "render/RenderTexture.h"
#include "render/TextureLoader.h"
#include "ui/ShaderEditor.h"
#include "ui/UiStyle.h"
#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

struct LibraryItem;

// Content of the configuration window (Dear ImGui immediate mode): sidebar, Library, Screens, Lock screen,
// Playlist, Automation, Editor, Settings. Owns the thumbnails and the live preview (rendered offscreen on the shared device).
class ControlPanelViews {
public:
    ControlPanelViews(IAppServices& services, HWND owner);
    ~ControlPanelViews();
    ControlPanelViews(const ControlPanelViews&) = delete;
    ControlPanelViews& operator=(const ControlPanelViews&) = delete;

    void SetStyle(const ui::Fonts& fonts, float scale);
    void Draw(float deltaSeconds);
    // Key pressed in the window: true when it was consumed by hotkey capture.
    bool OnKeyDown(unsigned int virtualKey);
    // Command line (--ui-tab, --edit).
    void SelectTab(std::wstring_view tab);
    void EditShader(const std::filesystem::path& file);
    // Files dropped on the window (wallpapers, folders, .wep packages).
    void ImportFiles(const std::vector<std::filesystem::path>& files);

private:
    enum class Tab { Library, Screens, LockScreen, Taskbar, Playlist, Automation, Editor, Settings };
    enum class ToastKind { Info, Success, Error };
    enum class Filter { All, Shader, Video, Web, Scene };

    struct Thumbnail {
        RenderTexture rendered;  // shaders: one image rendered at t = 4 s
        LoadedTexture image;     // images and project.json previews
        bool attempted = false;
    };

    void DrawSidebar(float width);
    void DrawTopBar();
    void DrawDonateButton(const ImVec2& size);
    void DrawLockScreen();
    void DrawTaskbar();
    void Celebrate(ImVec2 at);  // confetti + sound (wallpaper applied)
    const LoadedTexture& CachedImage(const std::filesystem::path& file, uint32_t maxDimension);
    void DrawLibrary(float deltaSeconds);
    void DrawLibraryToolbar();
    void DrawLibraryGrid(const std::vector<const LibraryItem*>& items);
    void DrawCardContextMenu(const LibraryItem& item);
    void DrawDetails(float deltaSeconds);
    void DrawParameters(const LibraryItem& item);
    void DrawEffects(const LibraryItem& item);
    void DrawScreens();
    void DrawPlaylist();
    void DrawSettings();
    void DrawAutomation();
    void DrawEditor(float deltaSeconds);
    void OpenInEditor(const LibraryItem& item);
    void ExportItem(const LibraryItem& item);
    std::filesystem::path WritePreview(const LibraryItem& item);
    void DrawHotkeys();
    void DrawSchedule();
    void DrawProfiles();
    bool WallpaperCombo(const char* id, WallpaperRef& ref);
    void DrawToast(float deltaSeconds);

    std::vector<const LibraryItem*> FilteredItems() const;
    const LibraryItem* SelectedItem() const;
    void Apply(const LibraryItem& item, const std::string& monitorId);
    std::string MonitorLabel(const std::string& monitorId) const;
    std::vector<std::string> ScreensShowing(const LibraryItem& item) const;

    ImTextureID ThumbnailFor(const LibraryItem& item);
    void GeneratePendingThumbnail();
    Thumbnail BuildThumbnail(const LibraryItem& item);
    void InvalidateThumbnail(const std::string& id);
    void RetireAllThumbnails();
    void DrawPlaceholder(ImDrawList* drawList, ImVec2 min, ImVec2 max, WallpaperType type, float rounding,
                         ImDrawFlags flags) const;

    void EnsurePreview(const LibraryItem& item);
    void RenderPreview(float deltaSeconds, const MouseState& mouse);
    bool DrawParameter(const ParamDescriptor& desc, ParamValue& value);
    bool DrawTransitionSettings(TransitionSettings& transition, const char* id);

    void Toast(std::string message, ToastKind kind = ToastKind::Info);

    IAppServices& services_;
    HWND owner_;
    ui::Fonts fonts_;
    float scale_ = 1.0f;

    Tab tab_ = Tab::Library;
    Tab shownTab_ = Tab::Library;
    double tabChangedAt_ = -10.0;   // UI clock at the last tab change (transition)
    int settingsPage_ = 0;
    std::string lastAppliedId_;     // card that was just applied (flash)
    Filter filter_ = Filter::All;
    char search_[128] = {};
    std::string selectedId_;
    std::string targetMonitor_;    // "" = all screens
    std::string selectedMonitor_;  // Screens tab
    float renderScaleEdit_ = -1.0f;

    LoadedTexture logo_;
    std::map<std::string, Thumbnail> thumbnails_;
    std::vector<std::string> pendingThumbnails_;
    // Thumbnails replaced during the current frame: released at the start of the next one, once
    // the ImGui draw lists that could reference them were submitted.
    std::vector<Thumbnail> retiredThumbnails_;

    std::string previewId_;
    std::unique_ptr<IWallpaperBackend> previewBackend_;
    RenderTexture previewTarget_;
    std::wstring previewError_;
    double previewTime_ = 0.0;
    uint64_t previewFrame_ = 0;
    MouseState previewMouse_;
    // Effects in the preview (same settings as the wallpaper, clicking the preview triggers the ripples).
    EffectsRenderer previewEffects_;
    RippleSet previewRipples_;
    CursorTrail previewTrail_;
    float previewEffectsTime_ = 0.0f;
    AudioSpectrum silence_;       // thumbnails: snapshot without sound
    AudioSpectrum previewAudio_;  // live preview: current spectrum

    std::unique_ptr<ShaderEditor> editor_;  // created when the tab is first opened
    int capturingHotkey_ = -1;  // action being captured (-1: none)
    char ruleExecutable_[260] = {};

    std::string toast_;
    float toastTime_ = 0.0f;
    ToastKind toastKind_ = ToastKind::Info;

    // Images displayed by the UI (lock screen): replaced without being released mid-frame.
    std::map<std::wstring, LoadedTexture> imageCache_;
    std::vector<LoadedTexture> retiredImages_;

    // Snapshot per frame (avoids querying the application again for every card).
    std::vector<SurfaceStatusInfo> surfaces_;
    std::vector<MonitorEntry> monitors_;
};

}  // namespace lwe
