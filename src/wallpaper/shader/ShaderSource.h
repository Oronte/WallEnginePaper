#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "wallpaper/IWallpaperBackend.h"

namespace lwe {

// Analyse du texte d'un shader (logique pure, testee) : reglages @param, passes @buffer, entrees @channel,
// et messages du compilateur HLSL ramenes a la ligne du fichier.
//
//   // @param float intensity 1.0 0.0 2.0 "Intensite"
//   // @buffer A                       -> passe "mainBufferA(out float4, in float2)", rendue avant l'image
//   // @buffer B half                  -> resolution / 2 (quarter : / 4)
//   // @channel A 0 A                  -> dans la passe A, iChannel0 = buffer A de l'image precedente (feedback)
//   // @channel image 0 B              -> dans la passe finale, iChannel0 = buffer B de cette image
//   // @channel image 1 image tex.png  -> image (chemin relatif au shader), repetee par defaut (clamp possible)
//   // @channel image 2 audio          -> texture 64x2 : ligne 0 spectre, ligne 1 forme d'onde
//   // @channel A 3 keyboard           -> texture 256x3 (enfoncee, appuyee a cette image, bascule)

inline constexpr size_t kShaderBufferCount = 4;   // A a D
inline constexpr size_t kShaderChannelCount = 4;  // iChannel0 a iChannel3
inline constexpr size_t kMaxShaderParams = 16;

struct ShaderParamSpec {
    ParamDescriptor desc;
    uint32_t slot = 0;  // indice dans iParams[]
};

enum class ChannelKind : uint8_t { None, Buffer, Image, Audio, Keyboard };

struct ChannelSpec {
    ChannelKind kind = ChannelKind::None;
    uint32_t buffer = 0;          // ChannelKind::Buffer : 0 = A ... 3 = D
    std::filesystem::path image;  // ChannelKind::Image : chemin tel qu'ecrit
    bool repeat = true;           // adressage (images : repetee par defaut ; buffers : bornee)
    bool operator==(const ChannelSpec&) const = default;
};

struct PassSpec {
    bool enabled = false;
    float scale = 1.0f;  // fraction de la resolution de la surface
    std::array<ChannelSpec, kShaderChannelCount> channels{};
};

struct ShaderLayout {
    std::array<PassSpec, kShaderBufferCount> buffers{};
    PassSpec image{true};
    bool UsesChannels() const noexcept;
    bool UsesKind(ChannelKind kind) const noexcept;
    bool MultiPass() const noexcept;
};

std::vector<ShaderParamSpec> ParseShaderParams(const std::string& source, std::vector<std::string>& warnings);
ShaderLayout ParseShaderLayout(const std::string& source, std::vector<std::string>& warnings);

struct CompileMessage {
    int line = 0;    // ligne du fichier du shader (1 = premiere), 0 si inconnue
    int column = 0;
    bool error = true;
    std::string text;
};

// "C:\...\mon.hlsl(12,5-9): error X3004: undeclared identifier 'foo'" -> {12, 5, true, "undeclared ..."}.
// Seuls les messages qui portent sur `sourceName` (le fichier de l'utilisateur) gardent leur numero de ligne.
std::vector<CompileMessage> ParseCompileMessages(std::string_view diagnostics, std::string_view sourceName);

// Shader commente genere par "Nouveau shader" dans l'editeur.
std::string NewShaderTemplate(std::string_view title);

}  // namespace lwe
