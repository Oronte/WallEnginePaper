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

// Onglet "Editeur" : edition d'un shader HLSL avec coloration minimale, numeros de ligne, erreurs de
// compilation a la ligne concernee, apercu en direct (compile 0,35 s apres la derniere frappe), sauvegarde
// et application comme fond. Le fichier est surveille : une modification faite dans un autre editeur est
// rechargee (ou signalee si le texte ouvert a des modifications non enregistrees).
class ShaderEditor {
public:
    ShaderEditor(IAppServices& services, HWND owner);
    ~ShaderEditor();
    ShaderEditor(const ShaderEditor&) = delete;
    ShaderEditor& operator=(const ShaderEditor&) = delete;

    void Draw(float deltaSeconds, const ui::Fonts& fonts, float scale);
    bool Open(const std::filesystem::path& file);
    void NewShader();

    // Message court a afficher par l'interface (toast), vide si rien.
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
    std::filesystem::path path_;      // vide : nouveau shader pas encore enregistre
    std::string title_ = "Nouveau shader";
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
    bool changedOnDisk_ = false;  // modifie ailleurs alors que le texte ouvert n'est pas enregistre

    // Etat de la zone de texte (rappels ImGui).
    int cursor_ = 0;              // position du curseur (octets)
    int lastCursor_ = -1;
    int pendingCursor_ = -1;      // saut demande (clic sur une erreur)
    bool focusRequest_ = false;
    bool active_ = false;

    std::string notice_;
};

}  // namespace lwe
