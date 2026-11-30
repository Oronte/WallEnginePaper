#pragma once

#include <windows.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "core/FileWatcher.h"
#include "render/RenderTexture.h"
#include "ui/UiStyle.h"
#include "wallpaper/IWallpaperBackend.h"
#include "wallpaper/shader/ShaderSource.h"

namespace lwe {

class IAppServices;
class ShaderBackend;

// "Editor" tab: editing an HLSL shader with minimal highlighting, line numbers, compile errors on the
// offending line, live preview (compiled 0.35 s after the last keystroke), saving
// and applying as a wallpaper. The file is watched: a change made in another editor is
// reloaded (or reported when the open text has unsaved changes).
class ShaderEditor {
public:
    ShaderEditor(IAppServices& services, HWND owner);
    ~ShaderEditor();
    ShaderEditor(const ShaderEditor&) = delete;
    ShaderEditor& operator=(const ShaderEditor&) = delete;

    void Draw(float deltaSeconds, const ui::Fonts& fonts, float scale);
    bool Open(const std::filesystem::path& file);
    void NewShader();

    // Short message for the UI to show (toast), empty when none.
    std::string TakeNotice();

private:
    void DrawToolbar(float scale);
    void DrawCode(const ui::Fonts& fonts, float scale, ImVec2 size);
    void DrawPreview(float deltaSeconds, float scale, float width);
    void DrawMessages(float scale);
    void CompileNow();
    bool Save();
    void ApplyAsWallpaper();
    void CheckExternalChanges();
    std::filesystem::path VirtualPath() const;
    void JumpToLine(int line);

    IAppServices& services_;
    HWND owner_;

    std::string text_;
    std::filesystem::path path_;      // empty: new shader not saved yet
    std::string title_ = "New shader";
    bool dirty_ = false;
    bool needsCompile_ = true;
    double sinceEdit_ = 0.0;
    std::vector<CompileMessage> messages_;
    bool compiled_ = false;

    std::unique_ptr<ShaderBackend> backend_;
    RenderTexture target_;
    double previewTime_ = 0.0;
    uint64_t previewFrame_ = 0;
    MouseState previewMouse_;
    AudioSpectrum audio_;

    FileWatcher watcher_;
    bool changedOnDisk_ = false;  // changed elsewhere while the open text is not saved

    // Text area state (ImGui callbacks).
    int cursor_ = 0;              // cursor position (bytes)
    int lastCursor_ = -1;
    int pendingCursor_ = -1;      // requested jump (click on an error)
    bool focusRequest_ = false;
    bool active_ = false;

    std::string notice_;
};

}  // namespace lwe
