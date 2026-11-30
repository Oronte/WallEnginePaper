#include "ui/ShaderEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <string_view>

#include <imgui.h>

#include "app/AppServices.h"
#include "config/ConfigManager.h"
#include "i18n/I18n.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "ui/Juice.h"
#include "library/Library.h"
#include "render/RenderDevice.h"
#include "ui/FileDialogs.h"
#include "wallpaper/shader/ShaderBackend.h"

namespace lwe {
namespace {

constexpr uint32_t kPreviewWidth = 640;
constexpr uint32_t kPreviewHeight = 360;
constexpr double kCompileDelay = 0.35;
constexpr int kTabSpaces = 4;

// Couleurs de la coloration syntaxique.
constexpr ImU32 kColText = IM_COL32(222, 222, 232, 255);
constexpr ImU32 kColComment = IM_COL32(110, 160, 110, 255);
constexpr ImU32 kColAnnotation = IM_COL32(150, 210, 150, 255);
constexpr ImU32 kColKeyword = IM_COL32(120, 160, 255, 255);
constexpr ImU32 kColType = IM_COL32(80, 210, 200, 255);
constexpr ImU32 kColBuiltin = IM_COL32(235, 205, 120, 255);
constexpr ImU32 kColUniform = IM_COL32(240, 130, 200, 255);
constexpr ImU32 kColNumber = IM_COL32(190, 230, 150, 255);
constexpr ImU32 kColString = IM_COL32(240, 170, 110, 255);
constexpr ImU32 kColPreprocessor = IM_COL32(190, 140, 255, 255);
constexpr ImU32 kColLineNumber = IM_COL32(110, 110, 135, 255);
constexpr ImU32 kColError = IM_COL32(255, 95, 95, 255);
constexpr ImU32 kColWarning = IM_COL32(255, 190, 80, 255);

constexpr std::string_view kKeywords[] = {"if", "else", "for", "while", "do", "return", "break", "continue", "in",
                                          "out", "inout", "static", "const", "uniform", "cbuffer", "struct",
                                          "discard", "true", "false", "unroll", "loop", "register", "typedef"};
constexpr std::string_view kTypes[] = {"void", "bool", "int", "uint", "float", "half", "float2", "float3", "float4",
                                       "int2", "int3", "int4", "uint2", "uint3", "uint4", "float2x2", "float3x3",
                                       "float4x4", "vec2", "vec3", "vec4", "mat2", "mat3", "mat4", "ivec2", "ivec3",
                                       "Texture2D", "SamplerState"};
constexpr std::string_view kBuiltins[] = {
    "abs",   "acos",    "asin",     "atan",  "atan2", "ceil",    "clamp",     "cos",      "cross",      "ddx",
    "ddy",   "degrees", "distance", "dot",   "exp",   "exp2",    "floor",     "fmod",     "frac",       "fract",
    "length", "lerp",   "log",      "log2",  "max",   "min",     "mix",       "mod",      "mul",        "normalize",
    "pow",   "radians", "reflect",  "refract", "round", "rsqrt", "saturate",  "sign",     "sin",        "smoothstep",
    "sqrt",  "step",    "tan",      "tanh",  "texture", "texelFetch", "Channel0", "Channel1", "Channel2", "Channel3",
    "ChannelFetch", "AudioBand", "AudioSample", "AudioRange", "AudioBass", "AudioMid", "AudioTreble", "mainImage",
    "mainBufferA", "mainBufferB", "mainBufferC", "mainBufferD"};

template <size_t N>
bool Contains(const std::string_view (&list)[N], std::string_view word) {
    return std::find(std::begin(list), std::end(list), word) != std::end(list);
}

bool IsIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool IsIdentChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// Nombre de caracteres affiches (points de code UTF-8) : la police est a chasse fixe.
int Columns(std::string_view text) {
    int count = 0;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

ImU32 ColorOf(std::string_view word) {
    if (Contains(kKeywords, word)) return kColKeyword;
    if (Contains(kTypes, word)) return kColType;
    if (Contains(kBuiltins, word)) return kColBuiltin;
    if (word.size() > 1 && word[0] == 'i' && std::isupper(static_cast<unsigned char>(word[1]))) return kColUniform;
    return kColText;
}

// Dessine une ligne coloree a partir de `origin` (police courante, chasse fixe `advance`).
void DrawColoredLine(ImDrawList* list, ImVec2 origin, float advance, std::string_view line) {
    int column = 0;
    const auto emit = [&](std::string_view token, ImU32 color) {
        list->AddText(ImVec2(origin.x + static_cast<float>(column) * advance, origin.y), color, token.data(),
                      token.data() + token.size());
        column += Columns(token);
    };
    size_t i = 0;
    const size_t firstNonSpace = line.find_first_not_of(' ');
    if (firstNonSpace != std::string_view::npos && line[firstNonSpace] == '#') {
        emit(line, kColPreprocessor);
        return;
    }
    while (i < line.size()) {
        const char c = line[i];
        if (c == '/' && i + 1 < line.size() && line[i + 1] == '/') {
            // Commentaire ; les annotations (@param, @buffer...) ressortent.
            const std::string_view comment = line.substr(i);
            const size_t at = comment.find('@');
            if (at != std::string_view::npos) {
                emit(comment.substr(0, at), kColComment);
                emit(comment.substr(at), kColAnnotation);
            } else {
                emit(comment, kColComment);
            }
            return;
        }
        size_t j = i + 1;
        if (c == '"') {
            while (j < line.size() && line[j] != '"') ++j;
            j = std::min(line.size(), j + 1);
            emit(line.substr(i, j - i), kColString);
        } else if (std::isdigit(static_cast<unsigned char>(c)) ||
                   (c == '.' && j < line.size() && std::isdigit(static_cast<unsigned char>(line[j])))) {
            while (j < line.size() && (std::isalnum(static_cast<unsigned char>(line[j])) || line[j] == '.')) ++j;
            emit(line.substr(i, j - i), kColNumber);
        } else if (IsIdentStart(c)) {
            while (j < line.size() && IsIdentChar(line[j])) ++j;
            const std::string_view word = line.substr(i, j - i);
            emit(word, ColorOf(word));
        } else {
            while (j < line.size() && !IsIdentStart(line[j]) && !std::isdigit(static_cast<unsigned char>(line[j])) &&
                   line[j] != '"' && line[j] != '/') {
                ++j;
            }
            emit(line.substr(i, j - i), kColText);
        }
        i = j;
    }
}

struct CallbackState {
    std::string* text;
    ShaderEditor* editor;
    int* cursor;
    int* pending;
};

int TextCallback(ImGuiInputTextCallbackData* data) {
    auto* state = static_cast<CallbackState*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        state->text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = state->text->data();
        return 0;
    }
    if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
        // Tabulations remplacees par des espaces (la coloration suppose une chasse fixe).
        for (int i = data->BufTextLen - 1; i >= 0; --i) {
            if (data->Buf[i] == '\t') {
                data->DeleteChars(i, 1);
                data->InsertChars(i, "    ");
            }
        }
        if (*state->pending >= 0) {
            data->CursorPos = data->SelectionStart = data->SelectionEnd = std::min(*state->pending, data->BufTextLen);
            *state->pending = -1;
        }
        *state->cursor = data->CursorPos;
    }
    return 0;
}

std::string ReadFileText(const std::filesystem::path& file, bool& ok) {
    std::ifstream stream(file, std::ios::binary);
    ok = static_cast<bool>(stream);
    std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    if (text.size() >= 3 && text.compare(0, 3, Tr("\xEF\xBB\xBF")) == 0) {
        text.erase(0, 3);
    }
    // Fins de ligne normalisees en \n (reecrites telles quelles a l'enregistrement) ; tabulations en espaces.
    std::string clean;
    clean.reserve(text.size());
    for (const char c : text) {
        if (c == '\r') continue;
        if (c == '\t') {
            clean.append(kTabSpaces, ' ');
        } else {
            clean += c;
        }
    }
    return clean;
}

}  // namespace

ShaderEditor::ShaderEditor(IAppServices& services, HWND owner) : services_(services), owner_(owner) {
    NewShader();
}

ShaderEditor::~ShaderEditor() = default;

std::string ShaderEditor::TakeNotice() {
    return std::exchange(notice_, std::string());
}

void ShaderEditor::NewShader() {
    path_.clear();
    title_ = Tr("Nouveau shader");
    text_ = NewShaderTemplate(title_);
    dirty_ = true;
    needsCompile_ = true;
    sinceEdit_ = kCompileDelay;
    messages_.clear();
    changedOnDisk_ = false;
    watcher_.Stop();
    previewTime_ = 0.0;
}

bool ShaderEditor::Open(const std::filesystem::path& file) {
    bool ok = false;
    std::string text = ReadFileText(file, ok);
    if (!ok) {
        notice_ = Tr("Lecture impossible : ") + WideToUtf8(file.wstring());
        return false;
    }
    text_ = std::move(text);
    path_ = file;
    title_ = WideToUtf8(file.filename().wstring());
    dirty_ = false;
    needsCompile_ = true;
    sinceEdit_ = kCompileDelay;
    changedOnDisk_ = false;
    previewTime_ = 0.0;
    backend_.reset();  // nouveau fichier : reglages et buffers repartent de zero
    if (!watcher_.Watch(file.parent_path())) {
        log::Warn(L"Editeur : surveillance de {} impossible", file.parent_path().wstring());
    }
    return true;
}

std::filesystem::path ShaderEditor::VirtualPath() const {
    return path_.empty() ? UserLibraryDir() / L"nouveau_shader.hlsl" : path_;
}

void ShaderEditor::CompileNow() {
    needsCompile_ = false;
    RenderDevice& device = services_.Device();
    if (!target_ && !target_.Create(device.Device(), kPreviewWidth, kPreviewHeight)) {
        return;
    }
    if (!backend_) {
        auto backend = std::make_unique<ShaderBackend>();
        WallpaperDesc desc;  // shader de secours : la vraie source arrive par CompileText
        const BackendInitContext init{device, owner_, kPreviewWidth, kPreviewHeight, desc};
        std::wstring error;
        if (!backend->Initialize(init, error)) {
            return;
        }
        backend_ = std::move(backend);
    }
    messages_.clear();
    compiled_ = backend_->CompileText(text_, VirtualPath(), messages_);
    if (compiled_ && path_.empty() == false) {
        // Reglages enregistres du fond (memes valeurs que sur le bureau).
        const WallpaperDesc desc = services_.Config().Resolve(WallpaperRef{WallpaperType::Shader, path_});
        for (const auto& [name, value] : desc.params) {
            backend_->SetParameter(name, value);
        }
    }
}

bool ShaderEditor::Save() {
    if (path_.empty()) {
        // Nouveau shader : nom libre dans la bibliotheque de l'utilisateur.
        std::error_code ec;
        std::filesystem::create_directories(UserLibraryDir(), ec);
        for (int n = 1;; ++n) {
            const std::filesystem::path candidate = UserLibraryDir() / std::format(L"Mon shader {}.hlsl", n);
            if (!std::filesystem::exists(candidate, ec)) {
                path_ = candidate;
                break;
            }
        }
        title_ = WideToUtf8(path_.filename().wstring());
        watcher_.Watch(path_.parent_path());
    }
    std::ofstream stream(path_, std::ios::binary | std::ios::trunc);
    stream.write(text_.data(), static_cast<std::streamsize>(text_.size()));
    if (!stream) {
        notice_ = Tr("Enregistrement impossible");
        return false;
    }
    stream.close();
    dirty_ = false;
    changedOnDisk_ = false;
    services_.RescanLibrary();
    notice_ = Tr("Enregistré : ") + title_;
    return true;
}

void ShaderEditor::ApplyAsWallpaper() {
    if ((dirty_ || path_.empty()) && !Save()) {
        return;
    }
    const LibraryItem* item = services_.GetLibrary().FindBySource(path_);
    if (!item) {
        std::wstring error;
        if (!services_.ImportIntoLibrary(path_, error)) {
            notice_ = Tr("Import impossible : ") + WideToUtf8(error);
            return;
        }
        item = services_.GetLibrary().FindBySource(UserLibraryDir() / path_.filename());
        notice_ = Tr("Fichier hors bibliothèque : une copie a été importée");
    }
    if (item) {
        services_.ApplyWallpaper(*item, "");
        if (notice_.empty()) {
            notice_ = "« " + title_ + Tr(" » appliqué sur tous les écrans");
        }
    }
}

void ShaderEditor::CheckExternalChanges() {
    if (path_.empty() || !watcher_.IsWatching()) {
        return;
    }
    const std::wstring name = ToLower(path_.filename().wstring());
    bool touched = false;
    for (const auto& changed : watcher_.Poll()) {
        touched = touched || changed.empty() || ToLower(changed.wstring()) == name;
    }
    if (!touched) {
        return;
    }
    bool ok = false;
    std::string onDisk = ReadFileText(path_, ok);
    if (!ok || onDisk == text_) {
        return;  // notre propre enregistrement, ou fichier en cours d'ecriture
    }
    if (dirty_) {
        changedOnDisk_ = true;
        return;
    }
    text_ = std::move(onDisk);
    needsCompile_ = true;
    sinceEdit_ = kCompileDelay;
    notice_ = Tr("Rechargé : modifié dans un autre éditeur");
}

void ShaderEditor::JumpToLine(int line) {
    int offset = 0;
    for (int l = 1; l < line && offset < static_cast<int>(text_.size()); ++l) {
        const size_t next = text_.find('\n', static_cast<size_t>(offset));
        if (next == std::string::npos) break;
        offset = static_cast<int>(next) + 1;
    }
    pendingCursor_ = offset;
    focusRequest_ = true;
}

void ShaderEditor::DrawToolbar(float s) {
    if (ui::juice::Button(Tr("Nouveau"))) {
        NewShader();
    }
    ImGui::SameLine();
    if (ui::juice::Button(Tr("Ouvrir…"))) {
        if (const auto file = PickWallpaperFile(owner_)) {
            if (ToLower(file->extension().wstring()) == L".hlsl" || ToLower(file->extension().wstring()) == L".fx") {
                Open(*file);
            } else {
                notice_ = Tr("Choisissez un fichier .hlsl");
            }
        }
    }
    ImGui::SameLine();
    if (ui::juice::Button(dirty_ ? Tr("Enregistrer*") : Tr("Enregistrer")) || (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))) {
        Save();
    }
    ImGui::SameLine();
    if (ui::juice::Button(Tr("Appliquer comme fond"))) {
        ApplyAsWallpaper();
    }
    ImGui::SameLine(0, 18 * s);
    ImGui::AlignTextToFramePadding();
    // Emplacement court (relatif a l'application ou a la bibliotheque) ; le chemin complet en info-bulle.
    std::string location = std::string(Tr("non enregistré (bibliothèque à l'enregistrement)"));
    if (!path_.empty()) {
        const std::filesystem::path portable = MakePortablePath(path_);
        const std::filesystem::path inLibrary = path_.lexically_normal().lexically_relative(UserLibraryDir());
        if (!portable.is_absolute()) {
            location = WideToUtf8(portable.wstring());
        } else if (!inLibrary.empty() && !inLibrary.native().starts_with(L"..")) {
            location = std::string(Tr("Bibliothèque")) + " › " + WideToUtf8(inLibrary.wstring());
        } else {
            location = "…\\" + WideToUtf8((path_.parent_path().filename() / path_.filename()).wstring());
        }
    }
    ImGui::TextDisabled("%s%s  ·  %s", title_.c_str(), dirty_ ? Tr(" (modifié)") : "", location.c_str());
    if (!path_.empty()) {
        ImGui::SetItemTooltip("%s", WideToUtf8(path_.wstring()).c_str());
    }
    if (changedOnDisk_) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kColWarning));
        ImGui::TextUnformatted(Tr("Ce fichier a été modifié dans un autre éditeur."));
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Recharger"))) {
            dirty_ = false;
            Open(path_);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Garder ma version"))) {
            changedOnDisk_ = false;
        }
    }
}

void ShaderEditor::DrawCode(const ui::Fonts& fonts, float s, ImVec2 size) {
    ImGui::PushFont(fonts.mono ? fonts.mono : fonts.body);
    const float lineHeight = ImGui::GetTextLineHeight();
    // Chasse exacte (CalcTextSize arrondit au pixel superieur : l'ecart s'accumulerait sur la ligne).
    const float advance = ImGui::CalcTextSize(std::string(100, 'M').c_str()).x / 100.0f;
    const ImVec2 padding = ImGui::GetStyle().FramePadding;

    // Lignes et colonne la plus large (pour dimensionner la zone : pas de defilement interne).
    std::vector<std::string_view> lines;
    size_t start = 0;
    int widest = 0;
    while (true) {
        const size_t end = text_.find('\n', start);
        const std::string_view line(text_.data() + start, (end == std::string::npos ? text_.size() : end) - start);
        lines.push_back(line);
        widest = std::max(widest, Columns(line));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    const float gutter = advance * 5.0f + 10.0f * s;

    ImGui::BeginChild("##code_scroll", size, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImDrawList* list = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float textWidth = std::max(ImGui::GetContentRegionAvail().x - gutter,
                                     static_cast<float>(widest + 4) * advance + padding.x * 2.0f);
    const float textHeight = std::max(ImGui::GetContentRegionAvail().y,
                                      static_cast<float>(lines.size() + 2) * lineHeight + padding.y * 2.0f);
    const ImVec2 textOrigin(origin.x + gutter + padding.x, origin.y + padding.y);

    // Lignes en erreur / avertissement : fond colore et message en fin de ligne.
    const ImVec2 clipMin = ImGui::GetWindowPos();
    const ImVec2 clipMax(clipMin.x + ImGui::GetWindowWidth(), clipMin.y + ImGui::GetWindowHeight());
    for (const auto& message : messages_) {
        if (message.line <= 0 || message.line > static_cast<int>(lines.size())) continue;
        const float y = textOrigin.y + static_cast<float>(message.line - 1) * lineHeight;
        if (y + lineHeight < clipMin.y || y > clipMax.y) continue;
        const ImU32 color = message.error ? kColError : kColWarning;
        list->AddRectFilled(ImVec2(origin.x, y), ImVec2(origin.x + gutter + textWidth, y + lineHeight),
                            (color & 0x00FFFFFF) | 0x30000000);
        const float x = textOrigin.x + static_cast<float>(Columns(lines[static_cast<size_t>(message.line - 1)]) + 3) * advance;
        list->AddText(ImVec2(x, y), (color & 0x00FFFFFF) | 0xB0000000, message.text.c_str());
    }
    // Numeros de ligne et texte colore (seulement les lignes visibles).
    const int first = std::max(0, static_cast<int>((clipMin.y - textOrigin.y) / lineHeight) - 1);
    const int last = std::min(static_cast<int>(lines.size()), static_cast<int>((clipMax.y - textOrigin.y) / lineHeight) + 2);
    for (int i = first; i < last; ++i) {
        const float y = textOrigin.y + static_cast<float>(i) * lineHeight;
        const std::string number = std::to_string(i + 1);
        bool errorLine = false;
        for (const auto& message : messages_) {
            errorLine = errorLine || (message.line == i + 1 && message.error);
        }
        list->AddText(ImVec2(origin.x + gutter - 8.0f * s - ImGui::CalcTextSize(number.c_str()).x, y),
                      errorLine ? kColError : kColLineNumber, number.c_str());
        DrawColoredLine(list, ImVec2(textOrigin.x, y), advance, lines[static_cast<size_t>(i)]);
    }

    // Zone de saisie native d'ImGui, texte transparent (le texte colore est dessine dessous).
    ImGui::SetCursorScreenPos(ImVec2(origin.x + gutter, origin.y));
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, IM_COL32(120, 110, 255, 90));
    if (focusRequest_) {
        ImGui::SetKeyboardFocusHere();
        focusRequest_ = false;
    }
    CallbackState state{&text_, this, &cursor_, &pendingCursor_};
    const bool edited = ImGui::InputTextMultiline(
        "##code", text_.data(), text_.capacity() + 1, ImVec2(textWidth, textHeight),
        ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways |
            ImGuiInputTextFlags_NoHorizontalScroll,
        TextCallback, &state);
    active_ = ImGui::IsItemActive();
    ImGui::PopStyleColor(3);
    if (edited) {
        dirty_ = true;
        needsCompile_ = true;
        sinceEdit_ = 0.0;
    }

    // Curseur (le texte natif etant transparent, son curseur l'est aussi) et suivi du defilement.
    if (active_) {
        const std::string_view before(text_.data(), std::min<size_t>(static_cast<size_t>(cursor_), text_.size()));
        const size_t lineStart = before.rfind('\n');
        const int line = static_cast<int>(std::count(before.begin(), before.end(), '\n'));
        const int column = Columns(lineStart == std::string_view::npos ? before : before.substr(lineStart + 1));
        const float x = textOrigin.x + static_cast<float>(column) * advance;
        const float y = textOrigin.y + static_cast<float>(line) * lineHeight;
        if (std::fmod(ImGui::GetTime(), 1.0) < 0.6) {
            list->AddLine(ImVec2(x, y), ImVec2(x, y + lineHeight), kColText, 1.5f * s);
        }
        if (cursor_ != lastCursor_) {
            lastCursor_ = cursor_;
            const float top = ImGui::GetScrollY();
            const float localY = y - origin.y;
            if (localY < top) {
                ImGui::SetScrollY(localY);
            } else if (localY + lineHeight * 2.0f > top + ImGui::GetWindowHeight()) {
                ImGui::SetScrollY(localY + lineHeight * 2.0f - ImGui::GetWindowHeight());
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopFont();
}

void ShaderEditor::DrawPreview(float deltaSeconds, float s, float width) {
    const float height = std::floor(width * 9.0f / 16.0f);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##editor_preview", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        const ImVec2 local(ImGui::GetIO().MousePos.x - p0.x, ImGui::GetIO().MousePos.y - p0.y);
        const float u = std::clamp(local.x / width, 0.0f, 1.0f);
        const float v = std::clamp(local.y / height, 0.0f, 1.0f);
        previewMouse_.inside = true;
        previewMouse_.x = u * kPreviewWidth;
        previewMouse_.y = (1.0f - v) * kPreviewHeight;
        previewMouse_.normX = u * 2.0f - 1.0f;
        previewMouse_.normY = 1.0f - v * 2.0f;
        const bool down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        if (down && !previewMouse_.pressed) {
            previewMouse_.clickX = previewMouse_.x;
            previewMouse_.clickY = previewMouse_.y;
        }
        previewMouse_.pressed = down;
    } else {
        previewMouse_.inside = false;
        previewMouse_.pressed = false;
    }
    const float blend = 1.0f - std::exp(-deltaSeconds * 6.0f);
    previewMouse_.parallaxX += ((previewMouse_.inside ? previewMouse_.normX : 0.0f) - previewMouse_.parallaxX) * blend;
    previewMouse_.parallaxY += ((previewMouse_.inside ? previewMouse_.normY : 0.0f) - previewMouse_.parallaxY) * blend;

    if (backend_ && target_) {
        previewTime_ += deltaSeconds;
        FrameContext frame;
        frame.time = previewTime_;
        frame.deltaTime = deltaSeconds;
        frame.frameIndex = previewFrame_++;
        frame.width = kPreviewWidth;
        frame.height = kPreviewHeight;
        frame.mouse = previewMouse_;
        services_.CurrentAudio(audio_);
        frame.audio = &audio_;
        backend_->Render(target_.rtv.Get(), frame);
        ImGui::GetWindowDrawList()->AddImageRounded((ImTextureID)(intptr_t)target_.srv.Get(), p0,
                                                    ImVec2(p0.x + width, p0.y + height), ImVec2(0, 0), ImVec2(1, 1),
                                                    IM_COL32_WHITE, 8.0f * s);
    }
}

void ShaderEditor::DrawMessages(float s) {
    const int errors = static_cast<int>(std::count_if(messages_.begin(), messages_.end(), [](const auto& m) { return m.error; }));
    if (needsCompile_) {
        ImGui::TextDisabled(Tr("Compilation…"));
    } else if (errors > 0) {
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kColError), "%d erreur(s) : l'aperçu garde la dernière version valide",
                           errors);
    } else {
        ImGui::TextColored(ImVec4(0.29f, 0.85f, 0.58f, 1.0f), Tr("Compilé"));
    }
    ImGui::BeginChild("##messages", ImVec2(0, 0), ImGuiChildFlags_Borders);
    for (size_t i = 0; i < messages_.size(); ++i) {
        const CompileMessage& message = messages_[i];
        ImGui::PushID(static_cast<int>(i));
        const std::string label = message.line > 0 ? TrFormat("Ligne {} : {}", message.line, message.text) : message.text;
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(message.error ? kColError : kColWarning));
        if (ImGui::Selectable(label.c_str(), false) && message.line > 0) {
            JumpToLine(message.line);
        }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    if (messages_.empty()) {
        ImGui::TextDisabled(Tr("Aucun message. Sauvegarder applique le shader à chaud sur le bureau s'il y est affiché."));
    }
    ImGui::EndChild();
    (void)s;
}

void ShaderEditor::Draw(float deltaSeconds, const ui::Fonts& fonts, float s) {
    CheckExternalChanges();
    sinceEdit_ += deltaSeconds;
    if (needsCompile_ && sinceEdit_ >= kCompileDelay) {
        CompileNow();
    }
    DrawToolbar(s);
    ImGui::Spacing();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float rightWidth = std::clamp(avail.x * 0.38f, 280.0f * s, 560.0f * s);
    DrawCode(fonts, s, ImVec2(avail.x - rightWidth - 12.0f * s, avail.y));
    ImGui::SameLine(0, 12.0f * s);
    ImGui::BeginGroup();
    DrawPreview(deltaSeconds, s, rightWidth);
    ImGui::Spacing();
    ImGui::BeginChild("##editor_side", ImVec2(rightWidth, 0));
    DrawMessages(s);
    ImGui::EndChild();
    ImGui::EndGroup();
}

}  // namespace lwe
