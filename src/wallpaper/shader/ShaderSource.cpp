#include "wallpaper/shader/ShaderSource.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>

namespace lwe {
namespace {

// Reglages communs appliques par le moteur : noms reserves.
constexpr std::string_view kEngineParamNames[] = {"speed", "hue", "tint", "brightness", "audioSensitivity", "parallax"};

struct Token {
    std::string text;
    bool quoted = false;
};

std::vector<Token> Tokenize(std::string_view line) {
    std::vector<Token> tokens;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) {
            ++i;
        }
        if (i >= line.size()) {
            break;
        }
        Token token;
        if (line[i] == '"') {
            const size_t end = line.find('"', i + 1);
            token.text = std::string(line.substr(i + 1, end == std::string_view::npos ? std::string_view::npos : end - i - 1));
            token.quoted = true;
            i = end == std::string_view::npos ? line.size() : end + 1;
        } else {
            const size_t start = i;
            while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i]))) {
                ++i;
            }
            token.text = std::string(line.substr(start, i - start));
        }
        tokens.push_back(std::move(token));
    }
    return tokens;
}

bool ParseFloat(std::string_view text, float& out) {
    if (!text.empty() && text.front() == '+') {
        text.remove_prefix(1);
    }
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
    return ec == std::errc{} && end == text.data() + text.size();
}

bool ParseBool(std::string_view text, bool& out) {
    if (text == "true" || text == "1" || text == "on") {
        out = true;
        return true;
    }
    if (text == "false" || text == "0" || text == "off") {
        out = false;
        return true;
    }
    return false;
}

bool IsIdentifier(std::string_view name) {
    if (name.empty() || !(std::isalpha(static_cast<unsigned char>(name[0])) || name[0] == '_')) {
        return false;
    }
    return std::all_of(name.begin(), name.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
}

// Appelle `visit(line, tokens apres le mot-cle)` pour chaque ligne contenant `tag` (ex. "@param").
template <class Visitor>
void ForEachAnnotation(const std::string& source, std::string_view tag, Visitor&& visit) {
    size_t lineStart = 0;
    while (lineStart < source.size()) {
        size_t lineEnd = source.find('\n', lineStart);
        if (lineEnd == std::string::npos) {
            lineEnd = source.size();
        }
        std::string_view line(source.data() + lineStart, lineEnd - lineStart);
        lineStart = lineEnd + 1;
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        const size_t at = line.find(tag);
        if (at == std::string_view::npos) {
            continue;
        }
        const size_t after = at + tag.size();
        if (after < line.size() && !std::isspace(static_cast<unsigned char>(line[after]))) {
            continue;  // "@parameter" n'est pas "@param"
        }
        visit(line, Tokenize(line.substr(after)));
    }
}

// "A".."D" -> 0..3 ; "image" -> 4 ; sinon -1.
int PassIndex(std::string_view name) {
    if (name.size() == 1) {
        const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        if (c >= 'A' && c <= 'D') {
            return c - 'A';
        }
    }
    if (name == "image" || name == "Image") {
        return static_cast<int>(kShaderBufferCount);
    }
    return -1;
}

}  // namespace

bool ShaderLayout::UsesChannels() const noexcept {
    return UsesKind(ChannelKind::Buffer) || UsesKind(ChannelKind::Image) || UsesKind(ChannelKind::Audio) ||
           UsesKind(ChannelKind::Keyboard);
}

bool ShaderLayout::UsesKind(ChannelKind kind) const noexcept {
    const auto passUses = [kind](const PassSpec& pass) {
        return pass.enabled && std::any_of(pass.channels.begin(), pass.channels.end(),
                                           [kind](const ChannelSpec& c) { return c.kind == kind; });
    };
    return passUses(image) || std::any_of(buffers.begin(), buffers.end(), passUses);
}

bool ShaderLayout::MultiPass() const noexcept {
    return std::any_of(buffers.begin(), buffers.end(), [](const PassSpec& p) { return p.enabled; });
}

std::vector<ShaderParamSpec> ParseShaderParams(const std::string& source, std::vector<std::string>& warnings) {
    std::vector<ShaderParamSpec> params;
    bool limitReached = false;
    ForEachAnnotation(source, "@param", [&](std::string_view line, const std::vector<Token>& tokens) {
        if (limitReached) {
            return;
        }
        if (tokens.size() < 2) {
            warnings.push_back(std::format("@param incomplet : {}", line));
            return;
        }
        const std::string& kind = tokens[0].text;
        const std::string& name = tokens[1].text;
        const bool reserved = std::find(std::begin(kEngineParamNames), std::end(kEngineParamNames), name) !=
                              std::end(kEngineParamNames);
        if (!IsIdentifier(name) || reserved) {
            warnings.push_back(std::format("@param : nom invalide ou reserve \"{}\"", name));
            return;
        }
        if (std::any_of(params.begin(), params.end(), [&](const ShaderParamSpec& p) { return p.desc.name == name; })) {
            warnings.push_back(std::format("@param : \"{}\" declare deux fois", name));
            return;
        }
        if (params.size() >= kMaxShaderParams) {
            warnings.push_back(std::format("@param : limite de {} parametres atteinte", kMaxShaderParams));
            limitReached = true;
            return;
        }
        // Valeurs numeriques jusqu'au libelle optionnel (entre guillemets).
        std::vector<std::string> values;
        std::string label = name;
        for (size_t i = 2; i < tokens.size(); ++i) {
            if (tokens[i].quoted) {
                label = tokens[i].text;
                break;
            }
            values.push_back(tokens[i].text);
        }
        ShaderParamSpec param;
        param.desc.name = name;
        param.desc.label = label;
        param.slot = static_cast<uint32_t>(params.size());
        bool ok = true;
        if (kind == "float") {
            float def = 0.0f;
            float lo = 0.0f;
            float hi = 1.0f;
            ok = !values.empty() && ParseFloat(values[0], def);
            if (ok && values.size() >= 3) {
                ok = ParseFloat(values[1], lo) && ParseFloat(values[2], hi);
            } else if (ok) {
                lo = std::min(0.0f, def);
                hi = std::max(1.0f, def * 2.0f);
            }
            param.desc.kind = ParamKind::Float;
            param.desc.defaultValue = def;
            param.desc.minValue = std::min(lo, hi);
            param.desc.maxValue = std::max(lo, hi);
        } else if (kind == "bool") {
            bool def = false;
            ok = !values.empty() && ParseBool(values[0], def);
            param.desc.kind = ParamKind::Bool;
            param.desc.defaultValue = def;
        } else if (kind == "color") {
            Color def{0.0f, 0.0f, 0.0f, 1.0f};
            ok = values.size() == 3 || values.size() == 4;
            for (size_t i = 0; ok && i < values.size(); ++i) {
                ok = ParseFloat(values[i], def[i]);
            }
            param.desc.kind = ParamKind::Color;
            param.desc.defaultValue = def;
        } else {
            ok = false;
        }
        if (!ok) {
            warnings.push_back(std::format("@param \"{}\" : syntaxe invalide (type float|bool|color)", name));
            return;
        }
        params.push_back(std::move(param));
    });
    return params;
}

ShaderLayout ParseShaderLayout(const std::string& source, std::vector<std::string>& warnings) {
    ShaderLayout layout;
    ForEachAnnotation(source, "@buffer", [&](std::string_view line, const std::vector<Token>& tokens) {
        const int index = tokens.empty() ? -1 : PassIndex(tokens[0].text);
        if (index < 0 || index >= static_cast<int>(kShaderBufferCount)) {
            warnings.push_back(std::format("@buffer : passe inconnue (A a D attendu) : {}", line));
            return;
        }
        PassSpec& pass = layout.buffers[static_cast<size_t>(index)];
        pass.enabled = true;
        if (tokens.size() >= 2) {
            if (tokens[1].text == "half") {
                pass.scale = 0.5f;
            } else if (tokens[1].text == "quarter") {
                pass.scale = 0.25f;
            } else if (float scale = 1.0f; ParseFloat(tokens[1].text, scale) && scale > 0.0f) {
                pass.scale = std::clamp(scale, 0.0625f, 1.0f);
            } else {
                warnings.push_back(std::format("@buffer : taille inconnue \"{}\" (half, quarter ou 0,1 a 1)", tokens[1].text));
            }
        }
    });
    ForEachAnnotation(source, "@channel", [&](std::string_view line, const std::vector<Token>& tokens) {
        const auto fail = [&](const char* why) { warnings.push_back(std::format("@channel : {} : {}", why, line)); };
        if (tokens.size() < 3) {
            return fail("syntaxe <passe> <0-3> <source>");
        }
        const int pass = PassIndex(tokens[0].text);
        int slot = -1;
        if (tokens[1].text.size() == 1 && tokens[1].text[0] >= '0' && tokens[1].text[0] <= '3') {
            slot = tokens[1].text[0] - '0';
        }
        if (pass < 0 || slot < 0) {
            return fail("passe (A-D, image) ou numero de canal (0-3) invalide");
        }
        ChannelSpec channel;
        std::string kind = tokens[2].text;
        size_t next = 3;
        if (PassIndex(kind) >= 0 && PassIndex(kind) < static_cast<int>(kShaderBufferCount)) {
            channel.kind = ChannelKind::Buffer;  // forme courte : "@channel image 0 A"
            channel.buffer = static_cast<uint32_t>(PassIndex(kind));
            channel.repeat = false;
        } else if (kind == "buffer" && tokens.size() >= 4 && PassIndex(tokens[3].text) >= 0 &&
                   PassIndex(tokens[3].text) < static_cast<int>(kShaderBufferCount)) {
            channel.kind = ChannelKind::Buffer;
            channel.buffer = static_cast<uint32_t>(PassIndex(tokens[3].text));
            channel.repeat = false;
            next = 4;
        } else if (kind == "image" && tokens.size() >= 4) {
            channel.kind = ChannelKind::Image;
            channel.image = std::filesystem::path(std::u8string(tokens[3].text.begin(), tokens[3].text.end()));
            next = 4;
        } else if (kind == "audio") {
            channel.kind = ChannelKind::Audio;
            channel.repeat = false;
        } else if (kind == "keyboard" || kind == "clavier") {
            channel.kind = ChannelKind::Keyboard;
            channel.repeat = false;
        } else {
            return fail("source inconnue (A-D, buffer X, image <fichier>, audio, keyboard)");
        }
        for (size_t i = next; i < tokens.size(); ++i) {
            if (tokens[i].text == "repeat") {
                channel.repeat = true;
            } else if (tokens[i].text == "clamp") {
                channel.repeat = false;
            }
        }
        PassSpec& target = pass == static_cast<int>(kShaderBufferCount) ? layout.image : layout.buffers[static_cast<size_t>(pass)];
        target.channels[static_cast<size_t>(slot)] = channel;
    });
    // Un buffer lu mais jamais declare : signale (il resterait noir).
    const auto check = [&](const PassSpec& pass, const char* name) {
        for (const auto& channel : pass.channels) {
            if (channel.kind == ChannelKind::Buffer && !layout.buffers[channel.buffer].enabled) {
                warnings.push_back(std::format("@channel ({}) : le buffer {} n'est pas declare par @buffer", name,
                                               static_cast<char>('A' + channel.buffer)));
            }
        }
    };
    for (size_t i = 0; i < kShaderBufferCount; ++i) {
        if (layout.buffers[i].enabled) {
            const char name[2] = {static_cast<char>('A' + i), '\0'};
            check(layout.buffers[i], name);
        }
    }
    check(layout.image, "image");
    return layout;
}

std::vector<CompileMessage> ParseCompileMessages(std::string_view diagnostics, std::string_view sourceName) {
    std::vector<CompileMessage> messages;
    const auto lower = [](std::string_view text) {
        std::string out(text);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::replace(out.begin(), out.end(), '\\', '/');
        return out;
    };
    const std::string wanted = lower(sourceName);
    size_t start = 0;
    while (start < diagnostics.size()) {
        size_t end = diagnostics.find('\n', start);
        if (end == std::string_view::npos) {
            end = diagnostics.size();
        }
        std::string_view line = diagnostics.substr(start, end - start);
        start = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.remove_suffix(1);
        }
        if (line.empty()) {
            continue;
        }
        CompileMessage message;
        message.text = std::string(line);
        // Repere "(ligne,colonne...):"
        const size_t open = line.find('(');
        const size_t close = open == std::string_view::npos ? std::string_view::npos : line.find(')', open);
        if (open != std::string_view::npos && close != std::string_view::npos && close + 1 < line.size() &&
            line[close + 1] == ':') {
            const std::string_view file = line.substr(0, open);
            const std::string_view position = line.substr(open + 1, close - open - 1);
            int lineNumber = 0;
            int column = 0;
            const auto [p1, e1] = std::from_chars(position.data(), position.data() + position.size(), lineNumber);
            if (e1 == std::errc{} && p1 < position.data() + position.size() && *p1 == ',') {
                std::from_chars(p1 + 1, position.data() + position.size(), column);
            }
            std::string_view rest = line.substr(close + 2);
            while (!rest.empty() && rest.front() == ' ') {
                rest.remove_prefix(1);
            }
            message.error = !rest.starts_with("warning");
            // "error X3004: texte" -> "texte (X3004)"
            if (const size_t colon = rest.find(": "); colon != std::string_view::npos) {
                const std::string_view head = rest.substr(0, colon);
                const size_t space = head.find(' ');
                const std::string code = space == std::string_view::npos ? std::string() : std::string(head.substr(space + 1));
                message.text = std::string(rest.substr(colon + 2)) + (code.empty() ? "" : " (" + code + ")");
            } else {
                message.text = std::string(rest);
            }
            const std::string fileLower = lower(file);
            if (!wanted.empty() && (fileLower == wanted || fileLower.ends_with("/" + wanted) || wanted.ends_with(fileLower))) {
                message.line = lineNumber;
                message.column = column;
            }
        } else {
            message.error = line.find("warning") == std::string_view::npos;
        }
        messages.push_back(std::move(message));
    }
    return messages;
}

std::string NewShaderTemplate(std::string_view title) {
    return std::format(R"(// @title {}
// @description Mon fond d'ecran anime (modifiez-moi : chaque sauvegarde recharge le fond).
// @author Moi
//
// Uniformes : iResolution, iTime, iTimeDelta, iFrame, iDate, iMouse (pixels, origine en bas a gauche),
// iParallax (souris lissee, -1..1), audio : iBass, iMid, iTreble, iBeat (1 au beat), iBpm, AudioBand(0..63).
// Chaque ligne de reglage ci-dessous devient un curseur dans l'interface et une constante du code.
//
// @param color couleurA 0.10 0.30 0.90 "Couleur 1"
// @param color couleurB 0.95 0.35 0.60 "Couleur 2"
// @param float vitesse  1.0  0.0  3.0  "Vitesse des vagues"
// @param float pulsation 0.5 0.0  1.5  "Pulsation au beat"
//
// Multi-passes (facultatif) : buffers A a D avec feedback et entrees iChannel0 a 3 (voir le README,
// section "Ecrire un shader", et les exemples reaction_diffusion.hlsl et encre.hlsl).

void mainImage(out float4 fragColor, in float2 fragCoord)
{{
    float2 uv = fragCoord / iResolution.xy;
    float2 p = (fragCoord - 0.5 * iResolution.xy) / iResolution.y + iParallax * 0.03;

    float t = iTime * vitesse;
    float wave = sin(p.x * 6.0 + t) * 0.5 + sin(p.y * 4.0 - t * 1.3) * 0.5;
    float3 color = lerp(couleurA.rgb, couleurB.rgb, saturate(uv.y + wave * 0.25));

    // Halo central qui respire avec les graves et pulse a chaque beat.
    float glow = exp(-length(p) * (3.0 - 1.5 * iBass)) * (0.3 + pulsation * iBeat);
    color += glow;

    fragColor = float4(color, 1.0);
}}
)",
                       title);
}

}  // namespace lwe
