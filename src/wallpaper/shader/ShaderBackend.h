#pragma once

#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "core/FileWatcher.h"
#include "render/RenderTexture.h"
#include "render/TextureLoader.h"
#include "wallpaper/IWallpaperBackend.h"
#include "wallpaper/shader/ShaderSource.h"

namespace lwe {

// Fond d'ecran HLSL temps reel, compatible avec la convention Shadertoy :
//
//   void mainImage(out float4 fragColor, in float2 fragCoord) { ... }
//
// Uniformes disponibles : iResolution, iTime, iTimeDelta, iFrame, iFrameRate, iMouse, iDate,
// iAudioSpectrum[16] (64 bandes empaquetees, lire via AudioBand(i) / AudioSample(x)), iAudioLevel,
// iBass, iMid, iTreble, iBeat, iBpm, iBeatTime, iBeatCount, iMouseNorm, iParallax, iMouseInside,
// iChannel0..3 + iChannelResolution[4] (voir ShaderSource.h : @buffer, @channel).
//
// Parametres exposes a l'interface, declares dans un commentaire du shader :
//   // @param float intensity 1.0 0.0 2.0 "Intensite"
//   // @param color baseColor 0.2 0.5 1.0 "Couleur"
//   // @param bool  showBars  true "Afficher le spectre"
// Chaque parametre devient une macro utilisable directement dans le code (intensity, baseColor...).
//
// Multi-passes : buffers A a D (float 16 bits, feedback ping-pong), rendus dans l'ordre avant l'image.
//
// Le dossier du shader est surveille (ReadDirectoryChangesW) : toute sauvegarde, y compris depuis un autre
// editeur, recompile le shader a chaud ; en cas d'erreur, la version precedente reste affichee.
class ShaderBackend final : public IWallpaperBackend {
public:
    WallpaperType Type() const noexcept override { return WallpaperType::Shader; }

    bool Initialize(const BackendInitContext& context, std::wstring& error) override;
    void Resize(uint32_t width, uint32_t height) override;
    bool Render(ID3D11RenderTargetView* target, const FrameContext& frame) override;

    std::vector<ParamDescriptor> Parameters() const override;
    ParamMap ParameterValues() const override;
    void SetParameter(std::string_view name, const ParamValue& value) override;

    void MaintenanceTick() override;

    // Editeur integre : compile un texte en memoire comme s'il etait le fichier `virtualPath` (dossier de
    // reference pour #include et images). Desactive la surveillance du disque. Garde la version precedente
    // en cas d'erreur ; `messages` recoit erreurs et avertissements (lignes du texte).
    bool CompileText(const std::string& text, const std::filesystem::path& virtualPath,
                     std::vector<CompileMessage>& messages);

    static constexpr size_t kMaxShaderParams = lwe::kMaxShaderParams;

private:
    struct Pass {
        Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
        PassSpec spec;
        std::array<RenderTexture, 2> targets;  // buffers : ping-pong
        uint32_t latest = 0;                   // texture contenant la derniere image calculee
        uint32_t width = 0;
        uint32_t height = 0;
    };

    bool LoadAndCompile(std::wstring& error);
    bool Compile(const std::string& userSource, const std::string& displayName, std::wstring& error,
                 std::vector<CompileMessage>* messages = nullptr);
    bool ApplyParameter(std::string_view name, const ParamValue& value);
    void CreatePassTargets();
    void LoadChannelImages();
    void UpdateAudioTexture(const AudioSpectrum& audio);
    void UpdateKeyboardTexture();
    void BindChannels(const Pass& pass);
    void WatchSourceFolder();

    RenderDevice* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> clampSampler_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> wrapSampler_;
    uint32_t width_ = 1;
    uint32_t height_ = 1;

    std::filesystem::path sourcePath_;
    std::filesystem::path baseFolder_;  // #include et images des canaux
    FileWatcher watcher_;
    bool editorMode_ = false;
    std::vector<ShaderParamSpec> params_;
    ParamMap overrides_;

    // Passes : buffers A-D (index 0-3) puis l'image (index 4).
    std::array<Pass, kShaderBufferCount + 1> passes_;
    ShaderLayout layout_;
    std::vector<std::pair<std::filesystem::path, LoadedTexture>> images_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> audioTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> audioView_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> keyboardTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> keyboardView_;
    std::array<uint8_t, 256> keyDown_{};
    std::array<uint8_t, 256> keyToggle_{};

    // Reglages communs a tous les shaders (appliques par le moteur).
    float speed_ = 1.0f;
    float hueShift_ = 0.0f;
    Color tint_{1.0f, 1.0f, 1.0f, 1.0f};
    float brightness_ = 1.0f;
    float audioSensitivity_ = 1.0f;
    float parallax_ = 1.0f;

    double shaderTime_ = 0.0;
    uint64_t localFrame_ = 0;
    uint32_t beatCountBase_ = UINT32_MAX;  // compteur de beats au lancement du fond
};

}  // namespace lwe
