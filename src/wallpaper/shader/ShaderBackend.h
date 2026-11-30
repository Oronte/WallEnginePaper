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

// Real-time HLSL wallpaper, compatible with the Shadertoy convention:
//
//   void mainImage(out float4 fragColor, in float2 fragCoord) { ... }
//
// Uniformes disponibles : iResolution, iTime, iTimeDelta, iFrame, iFrameRate, iMouse, iDate,
// iAudioSpectrum[16] (64 bandes empaquetees, lire via AudioBand(i) / AudioSample(x)), iAudioLevel,
// iBass, iMid, iTreble, iBeat, iBpm, iBeatTime, iBeatCount, iMouseNorm, iParallax, iMouseInside,
// iChannel0..3 + iChannelResolution[4] (voir ShaderSource.h : @buffer, @channel).
//
// Parameters exposed to the UI, declared in a comment of the shader:
//   // @param float intensity 1.0 0.0 2.0 "Intensite"
//   // @param color baseColor 0.2 0.5 1.0 "Color"
//   // @param bool  showBars  true "Show spectrum"
// Each parameter becomes a macro usable directly in the code (intensity, baseColor...).
//
// Multipass: buffers A to D (16-bit float, ping-pong feedback), rendered in order before the image.
//
// The shader folder is watched (ReadDirectoryChangesW): every save, including from another
// editor, hot-recompiles the shader; on error, the previous version stays on screen.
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

    // Built-in editor: compiles an in-memory text as if it were the file `virtualPath` (reference folder
    // for #include and images). Turns disk watching off. Keeps the previous version
    // on error; `messages` receives errors and warnings (lines of the text).
    bool CompileText(const std::string& text, const std::filesystem::path& virtualPath,
                     std::vector<CompileMessage>& messages);

    static constexpr size_t kMaxShaderParams = lwe::kMaxShaderParams;

private:
    struct Pass {
        Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
        PassSpec spec;
        std::array<RenderTexture, 2> targets;  // buffers : ping-pong
        uint32_t latest = 0;                   // texture holding the last computed frame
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
    std::filesystem::path baseFolder_;  // #include and channel images
    FileWatcher watcher_;
    bool editorMode_ = false;
    std::vector<ShaderParamSpec> params_;
    ParamMap overrides_;

    // Passes: buffers A-D (index 0-3), then the image (index 4).
    std::array<Pass, kShaderBufferCount + 1> passes_;
    ShaderLayout layout_;
    std::vector<std::pair<std::filesystem::path, LoadedTexture>> images_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> audioTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> audioView_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> keyboardTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> keyboardView_;
    std::array<uint8_t, 256> keyDown_{};
    std::array<uint8_t, 256> keyToggle_{};

    // Settings shared by every shader (applied by the engine).
    float speed_ = 1.0f;
    float hueShift_ = 0.0f;
    Color tint_{1.0f, 1.0f, 1.0f, 1.0f};
    float brightness_ = 1.0f;
    float audioSensitivity_ = 1.0f;
    float parallax_ = 1.0f;

    double shaderTime_ = 0.0;
    uint64_t localFrame_ = 0;
    uint32_t beatCountBase_ = UINT32_MAX;  // beat counter when the wallpaper started
};

}  // namespace lwe
