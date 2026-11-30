#include "wallpaper/shader/ShaderBackend.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <type_traits>

#include "core/Log.h"
#include "core/StringUtil.h"
#include "core/Win32Util.h"
#include "desktop/DesktopHost.h"
#include "render/RenderDevice.h"

namespace lwe {
namespace {

using Microsoft::WRL::ComPtr;

constexpr size_t kImagePass = kShaderBufferCount;
constexpr uint32_t kMaxChannelImage = 2048;
constexpr DXGI_FORMAT kBufferFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;

// Miroir exact du cbuffer LweGlobals (regles d'empaquetage HLSL : registres de 16 octets).
struct ShaderConstants {
    float iResolution[3];
    float iTime;
    float iMouse[4];
    float iTimeDelta;
    float iFrame;
    float iFrameRate;
    float iAudioLevel;
    float iDate[4];
    float iMouseNorm[2];
    float iParallax[2];
    float iTint[4];
    float iHueShift;
    float iBrightness;
    float iAudioSensitivity;
    float iMouseInside;
    float iBass;
    float iMid;
    float iTreble;
    float iBeat;
    float iBpm;
    float iBeatTime;
    float iBeatCount;
    float iLweReserved0;
    float iChannelResolution[kShaderChannelCount][4];
    float iAudioSpectrum[kAudioBandCount];
    float iParams[kMaxShaderParams][4];
};
static_assert(sizeof(ShaderConstants) == 720, "ShaderConstants doit correspondre au cbuffer HLSL");
static_assert(sizeof(ShaderConstants) % 16 == 0, "Un constant buffer doit etre un multiple de 16 octets");

constexpr char kPreludeCore[] = R"hlsl(#line 1 "lwe_prelude"
// ---- WallEnginePaper : prelude genere ----
cbuffer LweGlobals : register(b0)
{
    float3 iResolution;
    float  iTime;
    float4 iMouse;
    float  iTimeDelta;
    float  iFrame;
    float  iFrameRate;
    float  iAudioLevel;
    float4 iDate;
    float2 iMouseNorm;
    float2 iParallax;
    float4 iTint;
    float  iHueShift;
    float  iBrightness;
    float  iAudioSensitivity;
    float  iMouseInside;
    float  iBass;        // graves ~20-250 Hz, lisses [0, 1]
    float  iMid;         // mediums ~250 Hz-4 kHz
    float  iTreble;      // aigus ~4-16 kHz
    float  iBeat;        // 1 au beat, decroit jusqu'au suivant
    float  iBpm;         // tempo estime (0 = inconnu)
    float  iBeatTime;    // secondes depuis le dernier beat
    float  iBeatCount;   // nombre de beats depuis le lancement du fond
    float  iLweReserved0;
    float4 iChannelResolution[4];  // xy : taille en pixels de iChannelN
    float4 iAudioSpectrum[16];
    float4 iParams[16];
};

// Entrees des passes (@channel) : buffers, images, audio (64x2), clavier (256x3).
Texture2D iChannel0 : register(t0);
Texture2D iChannel1 : register(t1);
Texture2D iChannel2 : register(t2);
Texture2D iChannel3 : register(t3);
SamplerState iChannel0Sampler : register(s0);
SamplerState iChannel1Sampler : register(s1);
SamplerState iChannel2Sampler : register(s2);
SamplerState iChannel3Sampler : register(s3);

// Lecture des canaux dans la convention Shadertoy (v = 0 en bas) : Channel0(uv) ... Channel3(uv),
// ChannelFetch(iChannelN, int2 pixel) ; en GLSL : texture(iChannelN, uv), texelFetch(iChannelN, p, 0).
float4 LweSample(Texture2D t, SamplerState s, float2 uv) { return t.Sample(s, float2(uv.x, 1.0 - uv.y)); }
float4 ChannelFetch(Texture2D t, int2 p)
{
    uint w, h;
    t.GetDimensions(w, h);
    return t.Load(int3(p.x, (int)h - 1 - p.y, 0));
}
float4 Channel0(float2 uv) { return LweSample(iChannel0, iChannel0Sampler, uv); }
float4 Channel1(float2 uv) { return LweSample(iChannel1, iChannel1Sampler, uv); }
float4 Channel2(float2 uv) { return LweSample(iChannel2, iChannel2Sampler, uv); }
float4 Channel3(float2 uv) { return LweSample(iChannel3, iChannel3Sampler, uv); }

float AudioBand(int band)
{
    band = clamp(band, 0, 63);
    return iAudioSpectrum[band >> 2][band & 3];
}

float AudioSample(float x)
{
    float f = saturate(x) * 63.0;
    int i = (int)floor(f);
    return lerp(AudioBand(i), AudioBand(i + 1), f - (float)i);
}

float AudioRange(int first, int last)
{
    float sum = 0.0;
    for (int i = first; i <= last; ++i)
        sum += AudioBand(i);
    return sum / (float)(last - first + 1);
}

// Zones de frequences (~20-250 Hz, 250 Hz-4 kHz, 4-16 kHz) calculees par l'analyseur, lissees.
float AudioBass()   { return iBass; }
float AudioMid()    { return iMid; }
float AudioTreble() { return iTreble; }

float3 LweHueShift(float3 color, float degrees)
{
    if (abs(degrees) < 0.01)
        return color;
    const float3 k = float3(0.57735, 0.57735, 0.57735);
    float a = radians(degrees);
    float c = cos(a);
    return color * c + cross(k, color) * sin(a) + k * dot(k, color) * (1.0 - c);
}
)hlsl";

// Facilite le portage depuis Shadertoy (GLSL). Desactivable en ecrivant LWE_NO_GLSL_COMPAT
// n'importe ou dans le shader (par exemple dans un commentaire).
constexpr char kPreludeGlslCompat[] = R"hlsl(
typedef float2 vec2;
typedef float3 vec3;
typedef float4 vec4;
typedef int2 ivec2;
typedef int3 ivec3;
typedef int4 ivec4;
typedef float2x2 mat2;
typedef float3x3 mat3;
typedef float4x4 mat4;
#define fract frac
#define mix lerp
#define inversesqrt rsqrt
#define mod(x, y) ((x) - (y) * floor((x) / (y)))
#define texture(t, uv) LweSample(t, t##Sampler, (uv))
#define texelFetch(t, p, lod) ChannelFetch(t, (p))
)hlsl";

constexpr char kImageEpilogue[] = R"hlsl(
float4 LwePixelMain(float4 lwePosition : SV_Position) : SV_Target
{
    // SV_Position a son origine en haut a gauche ; Shadertoy en bas a gauche.
    float2 lweFragCoord = float2(lwePosition.x, iResolution.y - lwePosition.y);
    float4 lweColor = float4(0.0, 0.0, 0.0, 1.0);
    mainImage(lweColor, lweFragCoord);
    float3 lweRgb = LweHueShift(lweColor.rgb, iHueShift) * iTint.rgb * iBrightness;
    return float4(saturate(lweRgb), 1.0);
}
)hlsl";

// Passe d'un buffer : valeurs brutes (flottants 16 bits), sans reglages de couleur.
constexpr char kBufferEpilogue[] = R"hlsl(
float4 LweBuffer{0}(float4 lwePosition : SV_Position) : SV_Target
{{
    float2 lweFragCoord = float2(lwePosition.x, iResolution.y - lwePosition.y);
    float4 lweColor = float4(0.0, 0.0, 0.0, 0.0);
    mainBuffer{0}(lweColor, lweFragCoord);
    return lweColor;
}}
)hlsl";

// Utilise si le fichier configure est introuvable ou ne compile pas : un degrade sobre et anime.
constexpr char kBuiltinFallback[] = R"hlsl(
void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;
    float wave = 0.5 + 0.5 * sin(iTime * 0.25 + uv.x * 3.0 + iParallax.x * 0.5);
    float3 top = float3(0.06, 0.08, 0.16);
    float3 bottom = float3(0.14, 0.06, 0.20);
    float3 color = lerp(bottom, top, uv.y) + 0.04 * wave;
    float glow = exp(-length(fragCoord - iMouse.xy) / (0.25 * iResolution.y)) * iMouseInside;
    fragColor = float4(color + glow * float3(0.05, 0.07, 0.12), 1.0);
}
)hlsl";

const std::vector<ParamDescriptor>& EngineParameters() {
    static const std::vector<ParamDescriptor> params = {
        {"speed", "Vitesse", ParamKind::Float, 1.0f, 0.0f, 4.0f},
        {"hue", "Teinte (degrés)", ParamKind::Float, 0.0f, -180.0f, 180.0f},
        {"tint", "Filtre couleur", ParamKind::Color, Color{1.0f, 1.0f, 1.0f, 1.0f}, 0.0f, 1.0f},
        {"brightness", "Luminosité", ParamKind::Float, 1.0f, 0.0f, 2.0f},
        {"audioSensitivity", "Sensibilité audio", ParamKind::Float, 1.0f, 0.0f, 4.0f},
        {"parallax", "Parallaxe souris", ParamKind::Float, 1.0f, 0.0f, 2.0f},
    };
    return params;
}

bool AssignFloat(const ParamValue& value, float& out) {
    if (const auto* f = std::get_if<float>(&value)) {
        out = *f;
        return true;
    }
    if (const auto* b = std::get_if<bool>(&value)) {
        out = *b ? 1.0f : 0.0f;
        return true;
    }
    return false;
}

// Cache de bytecode partage par toutes les surfaces : le meme fond affiche sur N ecrans n'est
// compile qu'une fois (~0,4 s de CPU economisees par ecran supplementaire). La cle est la source
// complete generee et le point d'entree ; les shaders utilisant #include ne sont pas mis en cache.
ComPtr<ID3DBlob> CompilePixelShaderCached(const std::string& fullSource, const std::string& name, const std::string& entry,
                                          std::string& diagnostics) {
    constexpr size_t kCapacity = 24;
    static std::map<std::string, ComPtr<ID3DBlob>, std::less<>> cache;
    const bool cacheable = fullSource.find("#include") == std::string::npos;
    const std::string key = entry + '\n' + fullSource;
    if (cacheable) {
        if (const auto it = cache.find(key); it != cache.end()) {
            diagnostics.clear();
            return it->second;
        }
    }
    ComPtr<ID3DBlob> code = RenderDevice::CompileShader(fullSource, name, entry.c_str(), "ps_5_0", diagnostics);
    if (code && cacheable) {
        if (cache.size() >= kCapacity) {
            cache.clear();
        }
        cache.emplace(key, code);
    }
    return code;
}

bool ReadTextFile(const std::filesystem::path& file, std::string& out) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF &&
        static_cast<unsigned char>(out[1]) == 0xBB && static_cast<unsigned char>(out[2]) == 0xBF) {
        out.erase(0, 3);  // BOM UTF-8
    }
    return !stream.bad();
}

std::string BuildPrelude(const std::vector<ShaderParamSpec>& params, bool glslCompatibility) {
    std::string prelude = kPreludeCore;
    if (glslCompatibility) {
        prelude += kPreludeGlslCompat;
    }
    for (const auto& param : params) {
        switch (param.desc.kind) {
        case ParamKind::Float:
        case ParamKind::Choice:
            prelude += std::format("#define {} (iParams[{}].x)\n", param.desc.name, param.slot);
            break;
        case ParamKind::Bool:
            prelude += std::format("#define {} (iParams[{}].x > 0.5)\n", param.desc.name, param.slot);
            break;
        case ParamKind::Color:
            prelude += std::format("#define {} (iParams[{}])\n", param.desc.name, param.slot);
            break;
        }
    }
    return prelude;
}

bool SameTargets(const ShaderLayout& a, const ShaderLayout& b) {
    for (size_t i = 0; i < kShaderBufferCount; ++i) {
        if (a.buffers[i].enabled != b.buffers[i].enabled || a.buffers[i].scale != b.buffers[i].scale) {
            return false;
        }
    }
    return true;
}

}  // namespace

bool ShaderBackend::Initialize(const BackendInitContext& context, std::wstring& error) {
    device_ = &context.device;
    width_ = std::max<uint32_t>(1, context.width);
    height_ = std::max<uint32_t>(1, context.height);
    sourcePath_ = context.desc.source;
    baseFolder_ = sourcePath_.parent_path();
    overrides_ = context.desc.params;

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = sizeof(ShaderConstants);
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    HRESULT hr = device_->Device()->CreateBuffer(&desc, nullptr, &constants_);
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (SUCCEEDED(hr)) {
        hr = device_->Device()->CreateSamplerState(&sampler, &clampSampler_);
    }
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    if (SUCCEEDED(hr)) {
        hr = device_->Device()->CreateSamplerState(&sampler, &wrapSampler_);
    }
    if (FAILED(hr)) {
        error = L"ressources du shader : " + HResultToString(hr);
        return false;
    }

    if (sourcePath_.empty()) {
        return Compile(kBuiltinFallback, "lwe_builtin_fallback", error);
    }
    if (!LoadAndCompile(error)) {
        return false;
    }
    WatchSourceFolder();
    return true;
}

void ShaderBackend::WatchSourceFolder() {
    if (editorMode_ || baseFolder_.empty()) {
        return;
    }
    if (!watcher_.Watch(baseFolder_)) {
        log::Warn(L"Surveillance de {} impossible : rechargement a chaud par sondage", baseFolder_.wstring());
    }
}

void ShaderBackend::Resize(uint32_t width, uint32_t height) {
    width_ = std::max<uint32_t>(1, width);
    height_ = std::max<uint32_t>(1, height);
    CreatePassTargets();
}

bool ShaderBackend::LoadAndCompile(std::wstring& error) {
    std::string source;
    if (!ReadTextFile(sourcePath_, source)) {
        error = std::format(L"lecture impossible de {}", sourcePath_.wstring());
        return false;
    }
    return Compile(source, PathToUtf8(sourcePath_), error);
}

bool ShaderBackend::CompileText(const std::string& text, const std::filesystem::path& virtualPath,
                                std::vector<CompileMessage>& messages) {
    editorMode_ = true;
    watcher_.Stop();
    sourcePath_ = virtualPath;
    baseFolder_ = virtualPath.parent_path();
    std::wstring error;
    return Compile(text, PathToUtf8(virtualPath), error, &messages);
}

bool ShaderBackend::Compile(const std::string& userSource, const std::string& displayName, std::wstring& error,
                            std::vector<CompileMessage>* messages) {
    std::vector<std::string> warnings;
    std::vector<ShaderParamSpec> parsed = ParseShaderParams(userSource, warnings);
    ShaderLayout layout = ParseShaderLayout(userSource, warnings);
    for (const auto& warning : warnings) {
        if (messages) {
            messages->push_back(CompileMessage{0, 0, false, warning});
        } else {
            log::Warn(L"{} : {}", Utf8ToWide(displayName), Utf8ToWide(warning));
        }
    }

    const bool glslCompat = userSource.find("LWE_NO_GLSL_COMPAT") == std::string::npos;
    std::string fullSource = BuildPrelude(parsed, glslCompat);
    fullSource += std::format("#line 1 \"{}\"\n", displayName);
    fullSource += userSource;
    fullSource += "\n#line 1 \"lwe_epilogue\"\n";
    fullSource += kImageEpilogue;
    for (size_t i = 0; i < kShaderBufferCount; ++i) {
        if (layout.buffers[i].enabled) {
            fullSource += std::format(kBufferEpilogue, static_cast<char>('A' + i));
        }
    }

    // Une passe par point d'entree ; toutes doivent compiler pour remplacer la version courante.
    std::array<ComPtr<ID3D11PixelShader>, kShaderBufferCount + 1> shaders;
    for (size_t i = 0; i <= kShaderBufferCount; ++i) {
        if (i < kShaderBufferCount && !layout.buffers[i].enabled) {
            continue;
        }
        const std::string entry = i == kImagePass ? std::string("LwePixelMain") : std::format("LweBuffer{}", static_cast<char>('A' + i));
        std::string diagnostics;
        ComPtr<ID3DBlob> code = CompilePixelShaderCached(fullSource, displayName, entry, diagnostics);
        if (messages && !diagnostics.empty()) {
            for (auto& message : ParseCompileMessages(diagnostics, displayName)) {
                const bool duplicate = std::any_of(messages->begin(), messages->end(), [&](const CompileMessage& m) {
                    return m.line == message.line && m.text == message.text;
                });
                if (!duplicate) {
                    messages->push_back(std::move(message));
                }
            }
        }
        if (!code) {
            error = Utf8ToWide(diagnostics);
            return false;
        }
        if (!diagnostics.empty() && !messages) {
            log::Warn(L"Avertissements de compilation :\n{}", Utf8ToWide(diagnostics));
        }
        const HRESULT hr =
            device_->Device()->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shaders[i]);
        if (FAILED(hr)) {
            error = L"CreatePixelShader : " + HResultToString(hr);
            return false;
        }
    }

    // Rechargement a chaud : les valeurs reglees par l'utilisateur survivent a la recompilation.
    params_ = std::move(parsed);
    const bool targetsChanged = !SameTargets(layout, layout_) || !passes_[kImagePass].shader;
    layout_ = std::move(layout);
    for (size_t i = 0; i <= kShaderBufferCount; ++i) {
        passes_[i].shader = std::move(shaders[i]);
        passes_[i].spec = i == kImagePass ? layout_.image : layout_.buffers[i];
    }
    if (targetsChanged) {
        CreatePassTargets();
    }
    LoadChannelImages();
    for (const auto& [name, value] : overrides_) {
        ApplyParameter(name, value);
    }
    return true;
}

void ShaderBackend::CreatePassTargets() {
    for (size_t i = 0; i < kShaderBufferCount; ++i) {
        Pass& pass = passes_[i];
        for (auto& target : pass.targets) {
            target.Reset();
        }
        pass.width = pass.height = 0;
        pass.latest = 0;
        if (!pass.spec.enabled || !device_) {
            continue;
        }
        pass.width = std::max<uint32_t>(1, static_cast<uint32_t>(static_cast<float>(width_) * pass.spec.scale));
        pass.height = std::max<uint32_t>(1, static_cast<uint32_t>(static_cast<float>(height_) * pass.spec.scale));
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (auto& target : pass.targets) {
            if (target.Create(device_->Device(), pass.width, pass.height, kBufferFormat)) {
                device_->Context()->ClearRenderTargetView(target.rtv.Get(), zero);
            } else {
                log::Error(L"Buffer {} : texture {}x{} impossible", static_cast<wchar_t>(L'A' + i), pass.width, pass.height);
            }
        }
    }
}

void ShaderBackend::LoadChannelImages() {
    std::vector<std::pair<std::filesystem::path, LoadedTexture>> images;
    const auto load = [&](const PassSpec& pass) {
        if (!pass.enabled) {
            return;
        }
        for (const auto& channel : pass.channels) {
            if (channel.kind != ChannelKind::Image ||
                std::any_of(images.begin(), images.end(), [&](const auto& e) { return e.first == channel.image; })) {
                continue;
            }
            const std::filesystem::path file = channel.image.is_absolute() ? channel.image : baseFolder_ / channel.image;
            LoadedTexture texture = LoadTextureFromFile(device_->Device(), file, kMaxChannelImage);
            if (!texture) {
                log::Warn(L"Canal image introuvable ou illisible : {}", file.wstring());
            }
            images.emplace_back(channel.image, std::move(texture));
        }
    };
    for (const auto& buffer : layout_.buffers) {
        load(buffer);
    }
    load(layout_.image);
    images_ = std::move(images);
}

void ShaderBackend::UpdateAudioTexture(const AudioSpectrum& audio) {
    if (!audioTexture_) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(kAudioBandCount);
        desc.Height = 2;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R32_FLOAT;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device_->Device()->CreateTexture2D(&desc, nullptr, &audioTexture_)) ||
            FAILED(device_->Device()->CreateShaderResourceView(audioTexture_.Get(), nullptr, &audioView_))) {
            audioTexture_.Reset();
            return;
        }
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(device_->Context()->Map(audioTexture_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        // Convention Shadertoy : ligne 0 (en bas, v = 0,25) = spectre, ligne 1 (v = 0,75) = forme d'onde.
        auto* wave = static_cast<float*>(mapped.pData);
        auto* spectrum = reinterpret_cast<float*>(static_cast<uint8_t*>(mapped.pData) + mapped.RowPitch);
        for (size_t i = 0; i < kAudioBandCount; ++i) {
            spectrum[i] = std::min(1.0f, audio.bands[i] * audioSensitivity_);
            wave[i] = audio.waveform[i];
        }
        device_->Context()->Unmap(audioTexture_.Get(), 0);
    }
}

void ShaderBackend::UpdateKeyboardTexture() {
    if (!keyboardTexture_) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = 256;
        desc.Height = 3;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device_->Device()->CreateTexture2D(&desc, nullptr, &keyboardTexture_)) ||
            FAILED(device_->Device()->CreateShaderResourceView(keyboardTexture_.Get(), nullptr, &keyboardView_))) {
            keyboardTexture_.Reset();
            return;
        }
    }
    // Vie privee : le clavier n'est lu que lorsque le bureau lui-meme a le focus (jamais pendant la saisie
    // dans une autre application), et seulement pour les touches de jeu courantes.
    std::array<uint8_t, 256> down{};
    HWND foreground = GetForegroundWindow();
    if (foreground && DesktopHost::IsShellDesktopWindow(GetAncestor(foreground, GA_ROOT))) {
        static constexpr uint8_t kKeys[] = {VK_SPACE, VK_SHIFT, VK_CONTROL, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN,
                                            'A', 'D', 'E', 'Q', 'R', 'S', 'W', 'Z', '1', '2', '3', '4', '5'};
        for (const uint8_t key : kKeys) {
            down[key] = (GetAsyncKeyState(key) & 0x8000) ? 255 : 0;
        }
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(device_->Context()->Map(keyboardTexture_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* rows = static_cast<uint8_t*>(mapped.pData);
        for (size_t key = 0; key < 256; ++key) {
            const bool pressed = down[key] && !keyDown_[key];
            if (pressed) {
                keyToggle_[key] = keyToggle_[key] ? 0 : 255;
            }
            // Lignes Shadertoy (0 = en bas) : 0 enfoncee, 1 appuyee a cette image, 2 bascule.
            rows[2 * mapped.RowPitch + key] = down[key];
            rows[mapped.RowPitch + key] = pressed ? 255 : 0;
            rows[key] = keyToggle_[key];
        }
        device_->Context()->Unmap(keyboardTexture_.Get(), 0);
    }
    keyDown_ = down;
}

bool ShaderBackend::ApplyParameter(std::string_view name, const ParamValue& value) {
    if (name == "speed") {
        return AssignFloat(value, speed_);
    }
    if (name == "hue") {
        return AssignFloat(value, hueShift_);
    }
    if (name == "brightness") {
        return AssignFloat(value, brightness_);
    }
    if (name == "audioSensitivity") {
        return AssignFloat(value, audioSensitivity_);
    }
    if (name == "parallax") {
        return AssignFloat(value, parallax_);
    }
    if (name == "tint") {
        if (const auto* color = std::get_if<Color>(&value)) {
            tint_ = *color;
            return true;
        }
        return false;
    }
    for (auto& param : params_) {
        if (param.desc.name != name) {
            continue;
        }
        switch (param.desc.kind) {
        case ParamKind::Float:
        case ParamKind::Choice: {
            float f = 0.0f;
            if (!AssignFloat(value, f)) {
                return false;
            }
            overrides_.insert_or_assign(param.desc.name, std::clamp(f, param.desc.minValue, param.desc.maxValue));
            return true;
        }
        case ParamKind::Bool: {
            float f = 0.0f;
            if (!AssignFloat(value, f)) {
                return false;
            }
            overrides_.insert_or_assign(param.desc.name, f > 0.5f);
            return true;
        }
        case ParamKind::Color:
            if (std::holds_alternative<Color>(value)) {
                overrides_.insert_or_assign(param.desc.name, value);
                return true;
            }
            return false;
        }
    }
    return false;
}

std::vector<ParamDescriptor> ShaderBackend::Parameters() const {
    std::vector<ParamDescriptor> result = EngineParameters();
    for (const auto& param : params_) {
        result.push_back(param.desc);
    }
    return result;
}

ParamMap ShaderBackend::ParameterValues() const {
    ParamMap values;
    values["speed"] = speed_;
    values["hue"] = hueShift_;
    values["tint"] = tint_;
    values["brightness"] = brightness_;
    values["audioSensitivity"] = audioSensitivity_;
    values["parallax"] = parallax_;
    for (const auto& param : params_) {
        const auto it = overrides_.find(param.desc.name);
        values[param.desc.name] = it != overrides_.end() ? it->second : param.desc.defaultValue;
    }
    return values;
}

void ShaderBackend::SetParameter(std::string_view name, const ParamValue& value) {
    if (!ApplyParameter(name, value)) {
        return;
    }
    // Les reglages du moteur sont aussi memorises (rechargement a chaud) ; ceux du shader l'ont ete par ApplyParameter.
    if (std::any_of(EngineParameters().begin(), EngineParameters().end(),
                    [&](const ParamDescriptor& p) { return p.name == name; })) {
        overrides_.insert_or_assign(std::string(name), value);
    }
}

void ShaderBackend::MaintenanceTick() {
    if (sourcePath_.empty() || editorMode_) {
        return;
    }
    bool reload = false;
    if (watcher_.IsWatching()) {
        // Le shader, un fichier inclus (.hlsl, .hlsli) ou une image de canal du meme dossier.
        const std::wstring name = ToLower(sourcePath_.filename().wstring());
        for (const auto& changed : watcher_.Poll()) {
            const std::wstring file = ToLower(changed.wstring());
            const std::wstring extension = ToLower(changed.extension().wstring());
            const bool image = std::any_of(images_.begin(), images_.end(), [&](const auto& entry) {
                return ToLower(entry.first.filename().wstring()) == ToLower(changed.filename().wstring());
            });
            reload = reload || file.empty() || file == name || extension == L".hlsl" || extension == L".hlsli" || image;
        }
    } else {
        // Repli : sondage de la date de modification.
        static thread_local std::map<std::wstring, std::filesystem::file_time_type> lastWrites;
        std::error_code ec;
        const auto writeTime = std::filesystem::last_write_time(sourcePath_, ec);
        auto& last = lastWrites[sourcePath_.wstring()];
        reload = !ec && last != std::filesystem::file_time_type{} && writeTime != last;
        last = ec ? last : writeTime;
    }
    if (!reload) {
        return;
    }
    std::wstring error;
    if (LoadAndCompile(error)) {
        log::Info(L"Shader recharge : {}", sourcePath_.wstring());
    } else {
        log::Error(L"Rechargement de {} : la version precedente reste active.\n{}", sourcePath_.wstring(), error);
    }
}

void ShaderBackend::BindChannels(const Pass& pass) {
    ID3D11ShaderResourceView* views[kShaderChannelCount] = {};
    ID3D11SamplerState* samplers[kShaderChannelCount] = {};
    for (size_t i = 0; i < kShaderChannelCount; ++i) {
        const ChannelSpec& channel = pass.spec.channels[i];
        samplers[i] = channel.repeat ? wrapSampler_.Get() : clampSampler_.Get();
        switch (channel.kind) {
        case ChannelKind::Buffer: {
            const Pass& source = passes_[channel.buffer];
            // `latest` : image courante si le buffer a deja ete rendu, sinon l'image precedente (feedback).
            // Une passe qui se lit elle-meme lit donc toujours l'image precedente (elle ecrit dans l'autre).
            views[i] = source.targets[source.latest].srv.Get();
            break;
        }
        case ChannelKind::Image:
            for (const auto& [path, texture] : images_) {
                if (path == channel.image) {
                    views[i] = texture.view.Get();
                }
            }
            break;
        case ChannelKind::Audio: views[i] = audioView_.Get(); break;
        case ChannelKind::Keyboard: views[i] = keyboardView_.Get(); break;
        case ChannelKind::None: break;
        }
    }
    device_->Context()->PSSetShaderResources(0, static_cast<UINT>(kShaderChannelCount), views);
    device_->Context()->PSSetSamplers(0, static_cast<UINT>(kShaderChannelCount), samplers);
}

bool ShaderBackend::Render(ID3D11RenderTargetView* target, const FrameContext& frame) {
    Pass& image = passes_[kImagePass];
    if (!image.shader || !target) {
        return false;
    }
    shaderTime_ += static_cast<double>(frame.deltaTime) * speed_;

    ShaderConstants c{};
    c.iTime = static_cast<float>(shaderTime_);
    const MouseState& mouse = frame.mouse;
    c.iMouse[0] = mouse.x;
    c.iMouse[1] = mouse.y;
    c.iMouse[2] = mouse.pressed ? mouse.clickX : -mouse.clickX;  // convention Shadertoy : signe = bouton
    c.iMouse[3] = mouse.pressed ? mouse.clickY : -mouse.clickY;
    c.iTimeDelta = frame.deltaTime * speed_;
    c.iFrame = static_cast<float>(localFrame_++);
    c.iFrameRate = frame.frameRate;

    SYSTEMTIME now{};
    GetLocalTime(&now);
    c.iDate[0] = static_cast<float>(now.wYear);
    c.iDate[1] = static_cast<float>(now.wMonth - 1);
    c.iDate[2] = static_cast<float>(now.wDay);
    c.iDate[3] = static_cast<float>(now.wHour * 3600 + now.wMinute * 60 + now.wSecond) + now.wMilliseconds / 1000.0f;

    c.iMouseNorm[0] = mouse.normX;
    c.iMouseNorm[1] = mouse.normY;
    c.iParallax[0] = mouse.parallaxX * parallax_;
    c.iParallax[1] = mouse.parallaxY * parallax_;
    std::copy(tint_.begin(), tint_.end(), c.iTint);
    c.iHueShift = hueShift_;
    c.iBrightness = brightness_;
    c.iAudioSensitivity = audioSensitivity_;
    c.iMouseInside = mouse.inside ? 1.0f : 0.0f;

    if (frame.audio) {
        const AudioSpectrum& audio = *frame.audio;
        c.iBass = std::min(1.0f, audio.bass * audioSensitivity_);
        c.iMid = std::min(1.0f, audio.mid * audioSensitivity_);
        c.iTreble = std::min(1.0f, audio.treble * audioSensitivity_);
        c.iBeat = audio.beat;
        c.iBpm = audio.bpm;
        c.iBeatTime = std::min(audio.beatTime, 1000.0f);
        if (beatCountBase_ == UINT32_MAX) {
            beatCountBase_ = audio.beatCount;
        }
        c.iBeatCount = static_cast<float>(audio.beatCount - beatCountBase_);
        c.iAudioLevel = std::min(1.0f, audio.level * audioSensitivity_);
        for (size_t i = 0; i < kAudioBandCount; ++i) {
            c.iAudioSpectrum[i] = std::min(1.0f, audio.bands[i] * audioSensitivity_);
        }
        if (layout_.UsesKind(ChannelKind::Audio)) {
            UpdateAudioTexture(audio);
        }
    } else if (layout_.UsesKind(ChannelKind::Audio)) {
        UpdateAudioTexture(AudioSpectrum{});
    }
    if (layout_.UsesKind(ChannelKind::Keyboard)) {
        UpdateKeyboardTexture();
    }

    for (const auto& param : params_) {
        float* slot = c.iParams[param.slot];
        const auto it = overrides_.find(param.desc.name);
        const ParamValue& value = it != overrides_.end() ? it->second : param.desc.defaultValue;
        std::visit(
            [slot](const auto& v) {
                using T = std::decay_t<decltype(v)>;
                if constexpr (std::is_same_v<T, Color>) {
                    std::copy(v.begin(), v.end(), slot);
                } else if constexpr (std::is_same_v<T, bool>) {
                    slot[0] = v ? 1.0f : 0.0f;
                } else {
                    slot[0] = v;
                }
            },
            value);
    }

    ID3D11DeviceContext* context = device_->Context();
    ID3D11Buffer* constantBuffer = constants_.Get();
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(device_->FullscreenVertexShader(), nullptr, 0);
    context->PSSetConstantBuffers(0, 1, &constantBuffer);
    ID3D11ShaderResourceView* noViews[kShaderChannelCount] = {};

    const auto drawPass = [&](Pass& pass, ID3D11RenderTargetView* output, uint32_t width, uint32_t height) {
        c.iResolution[0] = static_cast<float>(width);
        c.iResolution[1] = static_cast<float>(height);
        c.iResolution[2] = 1.0f;
        for (size_t i = 0; i < kShaderChannelCount; ++i) {
            const ChannelSpec& channel = pass.spec.channels[i];
            float w = 0.0f;
            float h = 0.0f;
            if (channel.kind == ChannelKind::Buffer) {
                w = static_cast<float>(passes_[channel.buffer].width);
                h = static_cast<float>(passes_[channel.buffer].height);
            } else if (channel.kind == ChannelKind::Image) {
                for (const auto& [path, texture] : images_) {
                    if (path == channel.image) {
                        w = static_cast<float>(texture.width);
                        h = static_cast<float>(texture.height);
                    }
                }
            } else if (channel.kind == ChannelKind::Audio) {
                w = static_cast<float>(kAudioBandCount);
                h = 2.0f;
            } else if (channel.kind == ChannelKind::Keyboard) {
                w = 256.0f;
                h = 3.0f;
            }
            c.iChannelResolution[i][0] = w;
            c.iChannelResolution[i][1] = h;
            c.iChannelResolution[i][2] = 1.0f;
            c.iChannelResolution[i][3] = 0.0f;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(context->Map(constants_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, &c, sizeof(c));
            context->Unmap(constants_.Get(), 0);
        }
        context->PSSetShaderResources(0, static_cast<UINT>(kShaderChannelCount), noViews);
        context->OMSetRenderTargets(1, &output, nullptr);
        const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
        context->RSSetViewports(1, &viewport);
        BindChannels(pass);
        context->PSSetShader(pass.shader.Get(), nullptr, 0);
        context->Draw(3, 0);
    };

    // Buffers A a D, dans l'ordre : chacun ecrit dans sa texture libre, puis devient la plus recente.
    for (size_t i = 0; i < kShaderBufferCount; ++i) {
        Pass& pass = passes_[i];
        if (!pass.spec.enabled || !pass.shader || !pass.targets[0].rtv || !pass.targets[1].rtv) {
            continue;
        }
        const uint32_t write = 1 - pass.latest;
        drawPass(pass, pass.targets[write].rtv.Get(), pass.width, pass.height);
        pass.latest = write;
    }
    drawPass(image, target, width_, height_);
    context->PSSetShaderResources(0, static_cast<UINT>(kShaderChannelCount), noViews);
    return true;
}

}  // namespace lwe
