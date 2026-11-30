#define IMGUI_DEFINE_MATH_OPERATORS
#include "ui/ControlPanelViews.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>

#include <imgui.h>

#include "config/ConfigManager.h"
#include "control/Scheduler.h"
#include "i18n/I18n.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "library/Library.h"
#include "lwe_version.h"
#include "render/RenderDevice.h"
#include "resource.h"
#include "library/Package.h"
#include "render/TextureWriter.h"
#include "ui/FileDialogs.h"
#include "ui/Juice.h"
#include "system/LockScreen.h"
#include "wallpaper/WallpaperFactory.h"
#include "wallpaper/video/VideoThumbnail.h"

namespace lwe {
namespace {

using namespace ui;

constexpr uint32_t kThumbWidth = 384;
constexpr uint32_t kThumbHeight = 216;
constexpr uint32_t kPreviewWidth = 768;
constexpr uint32_t kPreviewHeight = 432;
constexpr float kToastDuration = 3.0f;

std::string U8(const std::wstring& text) {
    return WideToUtf8(text);
}

std::string WithIcon(const char* glyph, const char* label) {
    return std::string(glyph) + "  " + label;
}

ImTextureID ToTextureId(ID3D11ShaderResourceView* view) {
    return (ImTextureID)(intptr_t)view;
}

bool HasTexture(ImTextureID id) {
    return id != ImTextureID{};
}

const char* TypeLabel(WallpaperType type) {
    switch (type) {
    case WallpaperType::Shader: return Tr("Shader");
    case WallpaperType::Video: return Tr("Vidéo");
    case WallpaperType::Web: return Tr("Web");
    case WallpaperType::Scene: return Tr("Image");
    }
    return "";
}

const char* TypeIcon(WallpaperType type) {
    switch (type) {
    case WallpaperType::Shader: return icon::kCode;
    case WallpaperType::Video: return icon::kVideo;
    case WallpaperType::Web: return icon::kGlobe;
    case WallpaperType::Scene: return icon::kPicture;
    }
    return icon::kPicture;
}

ImVec4 TypeColor(WallpaperType type) {
    switch (type) {
    case WallpaperType::Shader: return color::kAccentHover;
    case WallpaperType::Video: return color::kAccent2;
    case WallpaperType::Web: return color::kSuccess;
    case WallpaperType::Scene: return color::kWarning;
    }
    return color::kTextDim;
}

size_t Utf8Length(unsigned char lead) {
    if ((lead & 0x80) == 0) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    return 4;
}

// Tronque proprement (sans couper un caractere UTF-8) et ajoute des points de suspension.
std::string Ellipsize(const std::string& text, float maxWidth) {
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) {
        return text;
    }
    const char* ellipsis = "…";
    const float ellipsisWidth = ImGui::CalcTextSize(ellipsis).x;
    std::string result;
    for (size_t i = 0; i < text.size();) {
        const size_t length = std::min(Utf8Length(static_cast<unsigned char>(text[i])), text.size() - i);
        const std::string candidate = result + text.substr(i, length);
        if (ImGui::CalcTextSize(candidate.c_str()).x + ellipsisWidth > maxWidth) {
            break;
        }
        result = candidate;
        i += length;
    }
    return result + ellipsis;
}

// Identifiant d'animation d'une carte, independant de la pile d'identifiants ImGui (flash apres application).
ImGuiID CardId(const std::string& id) {
    return static_cast<ImGuiID>(std::hash<std::string>{}(id) & 0xFFFFFFFFu);
}

std::string PathKey(const std::filesystem::path& path) {
    return WideToUtf8(ToLower(path.lexically_normal().wstring()));
}

bool PillButton(const char* label, bool active, ImVec2 size = ImVec2(0, 0)) {
    ImGui::PushStyleColor(ImGuiCol_Button, active ? color::kAccent : color::kFrame);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? color::kAccentHover : color::kFrameHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, color::kAccentActive);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 999.0f);
    const bool pressed = ImGui::Button(label, size);
    juice::ItemFx(ImGui::GetFrameHeight() * 0.5f);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    return pressed;
}

bool AccentButton(const char* label, ImVec2 size = ImVec2(0, 0)) {
    return juice::PrimaryButton(label, size);
}

void DimText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, color::kTextDim);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

void DrawPill(ImDrawList* drawList, ImVec2 position, const char* text, ImU32 background, ImU32 foreground,
              float padX, float padY) {
    const ImVec2 size = ImGui::CalcTextSize(text) + ImVec2(padX * 2, padY * 2);
    drawList->AddRectFilled(position, position + size, background, size.y * 0.5f);
    drawList->AddText(position + ImVec2(padX, padY), foreground, text);
}

}  // namespace

ControlPanelViews::ControlPanelViews(IAppServices& services, HWND owner) : services_(services), owner_(owner) {
    logo_ = LoadTextureFromResource(services_.Device().Device(), IDR_LOGO_PNG, 256);
}

ControlPanelViews::~ControlPanelViews() {
    if (capturingHotkey_ >= 0) {
        services_.SuspendHotkeys(false);  // fenetre fermee pendant une saisie
    }
}

void ControlPanelViews::SetStyle(const ui::Fonts& fonts, float scale) {
    fonts_ = fonts;
    scale_ = scale;
}

void ControlPanelViews::Toast(std::string message, ToastKind kind) {
    toast_ = std::move(message);
    toastTime_ = kToastDuration;
    toastKind_ = kind;
    if (kind == ToastKind::Error) {
        juice::Play(juice::Sound::Error);
    }
}

// --------------------------------------------------------------------------------------------- //
//  Cadre general
// --------------------------------------------------------------------------------------------- //

void ControlPanelViews::Draw(float deltaSeconds) {
    // Les listes de dessin ImGui referencent des textures jusqu'a ImGui_ImplDX11_RenderDrawData, apres ce
    // Draw(). Une texture ne doit donc jamais etre liberee pendant la construction de l'image : celles qui
    // ont ete remplacees ou videes a l'image precedente ne sont relachees qu'ici, une fois cette image soumise.
    retiredThumbnails_.clear();
    retiredImages_.clear();
    GeneratePendingThumbnail();  // avant tout dessin : aucune reference vers une texture remplacee

    const AppConfig& config = services_.Config().Data();
    juice::BeginFrame(deltaSeconds, config.ui.animations && !services_.Effective().reducedMotion, config.ui.particles,
                      config.ui.sounds, config.ui.soundVolume);

    surfaces_ = services_.Surfaces();
    monitors_ = services_.Monitors();
    if (selectedId_.empty() || !SelectedItem()) {
        // Par defaut : le fond affiche sur le premier ecran, sinon le premier de la bibliotheque.
        const Library& library = services_.GetLibrary();
        const LibraryItem* current = surfaces_.empty() ? nullptr : library.FindBySource(surfaces_.front().source);
        if (!current && !library.Items().empty()) {
            current = &library.Items().front();
        }
        selectedId_ = current ? current->id : std::string();
    }
    if (tab_ != shownTab_) {
        shownTab_ = tab_;
        tabChangedAt_ = juice::Time();
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);

    const float sidebarWidth = 236.0f * scale_;
    DrawSidebar(sidebarWidth);
    ImGui::SameLine(0, 0);
    ImGui::BeginGroup();
    ImGui::BeginChild("##main", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    DrawTopBar();

    // Contenu : fondu et glissement vers le haut a chaque changement d'onglet.
    const float appear = juice::EaseOutCubic(static_cast<float>((juice::Time() - tabChangedAt_) / 0.3));
    const float padding = 22.0f * scale_;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding * 0.6f));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.15f + 0.85f * appear);
    ImGui::BeginChild("##body", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding,
                      tab_ == Tab::Library || tab_ == Tab::Editor
                          ? ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
                          : ImGuiWindowFlags_None);
    ImGui::PopStyleVar();
    if (appear < 1.0f) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.0f - appear) * 18.0f * scale_);
    }
    switch (tab_) {
    case Tab::Library: DrawLibrary(deltaSeconds); break;
    case Tab::Screens: DrawScreens(); break;
    case Tab::LockScreen: DrawLockScreen(); break;
    case Tab::Playlist: DrawPlaylist(); break;
    case Tab::Automation: DrawAutomation(); break;
    case Tab::Editor: DrawEditor(deltaSeconds); break;
    case Tab::Settings: DrawSettings(); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::EndGroup();
    ImGui::End();

    DrawToast(deltaSeconds);
    juice::EndFrame();
}

void ControlPanelViews::RetireAllThumbnails() {
    for (auto& [id, thumbnail] : thumbnails_) {
        retiredThumbnails_.push_back(std::move(thumbnail));
    }
    thumbnails_.clear();
    pendingThumbnails_.clear();
}

namespace {

struct NavItem {
    int tab;  // ControlPanelViews::Tab (prive) converti en entier
    const char* glyph;
    const char* label;
    const char* group;  // titre de groupe affiche avant l'element (ou nullptr)
};

}  // namespace

void ControlPanelViews::DrawSidebar(float width) {
    const float s = scale_;
    const float height = ImGui::GetContentRegionAvail().y;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(origin, origin + ImVec2(width, height), ToU32(color::kPanel));
    drawList->AddRectFilledMultiColor(origin + ImVec2(width - 1.5f * s, 0), origin + ImVec2(width, height),
                                      ToU32(color::kAccent, 0.5f), ToU32(color::kAccent, 0.5f),
                                      ToU32(color::kAccent2, 0.0f), ToU32(color::kAccent2, 0.0f));
    ImGui::BeginChild("##sidebar", ImVec2(width, height), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);

    // Logo (qui flotte doucement) et nom.
    const float logoSize = 42.0f * s;
    const float bob = juice::Enabled() ? std::sin(static_cast<float>(juice::Time()) * 1.6f) * 2.0f * s : 0.0f;
    const ImVec2 logoPos(origin.x + 18 * s, origin.y + 20 * s + bob);
    if (logo_) {
        drawList->AddImageRounded(ToTextureId(logo_.view.Get()), logoPos, logoPos + ImVec2(logoSize, logoSize),
                                  ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 10 * s);
    }
    ImGui::PushFont(fonts_.heading);
    drawList->AddText(ImVec2(logoPos.x + logoSize + 11 * s, origin.y + 22 * s), ToU32(color::kText), "WallEnginePaper");
    ImGui::PopFont();
    ImGui::PushFont(fonts_.caption);
    drawList->AddText(ImVec2(logoPos.x + logoSize + 11 * s, origin.y + 46 * s), ToU32(color::kTextDim),
                      TrFormat("Version {}", LWE_VERSION_STRING).c_str());
    ImGui::PopFont();

    static constexpr NavItem kItems[] = {
        {static_cast<int>(Tab::Library), icon::kLibrary, "Bibliothèque", "Fonds d'écran"},
        {static_cast<int>(Tab::Playlist), icon::kPlaylist, "Playlist", nullptr},
        {static_cast<int>(Tab::Editor), icon::kCode, "Éditeur", nullptr},
        {static_cast<int>(Tab::Screens), icon::kMonitor, "Écrans", "Affichage"},
        {static_cast<int>(Tab::LockScreen), icon::kLock, "Écran de verrouillage", nullptr},
        {static_cast<int>(Tab::Automation), icon::kTimer, "Automatisation", "Réglages"},
        {static_cast<int>(Tab::Settings), icon::kSettings, "Paramètres", nullptr},
    };
    const float itemHeight = 40.0f * s;
    const float margin = 12.0f * s;
    const float groupGap = 30.0f * s;
    float y = origin.y + 84 * s;
    float positions[std::size(kItems)] = {};
    float selectedY = y;
    for (size_t i = 0; i < std::size(kItems); ++i) {
        if (kItems[i].group) {
            y += groupGap;
        }
        positions[i] = y;
        if (kItems[i].tab == static_cast<int>(tab_)) {
            selectedY = y;
        }
        y += itemHeight + 4 * s;
    }

    // Indicateur de selection : glisse d'un element a l'autre avec un leger rebond.
    const float indicatorY = juice::Spring(ImGui::GetID("##nav_indicator"), selectedY - origin.y, 340.0f, 26.0f) + origin.y;
    const ImVec2 pillMin(origin.x + margin, indicatorY);
    const ImVec2 pillMax(origin.x + width - margin, indicatorY + itemHeight);
    drawList->AddRectFilled(pillMin, pillMax, ToU32(color::kAccent, 0.20f), 10 * s);
    drawList->AddRectFilled(ImVec2(pillMin.x, pillMin.y + 9 * s), ImVec2(pillMin.x + 3.5f * s, pillMax.y - 9 * s),
                            ToU32(color::kAccent), 2 * s);

    for (size_t i = 0; i < std::size(kItems); ++i) {
        const NavItem& item = kItems[i];
        if (item.group) {
            ImGui::PushFont(fonts_.caption);
            drawList->AddText(ImVec2(origin.x + margin + 10 * s, positions[i] - 22 * s), ToU32(color::kTextDim, 0.8f),
                              Tr(item.group));
            ImGui::PopFont();
        }
        ImGui::SetCursorScreenPos(ImVec2(origin.x + margin, positions[i]));
        ImGui::PushID(item.tab);
        const bool clicked = ImGui::InvisibleButton("##nav", ImVec2(width - margin * 2, itemHeight));
        const bool hovered = ImGui::IsItemHovered();
        const bool active = item.tab == static_cast<int>(tab_);
        const float hover = juice::Smooth(ImGui::GetItemID(), hovered ? 1.0f : 0.0f, 18.0f);
        if (hover > 0.01f && !active) {
            drawList->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ToU32(color::kFrameHover, 0.55f * hover), 10 * s);
        }
        const float nudge = 4.0f * s * hover;
        const ImVec4 textColor = active ? color::kText : ImVec4(color::kTextDim.x + 0.25f * hover, color::kTextDim.y + 0.25f * hover,
                                                                 color::kTextDim.z + 0.2f * hover, 1.0f);
        const float textY = positions[i] + (itemHeight - ImGui::GetTextLineHeight()) * 0.5f;
        drawList->AddText(ImVec2(origin.x + margin + 16 * s + nudge, textY), ToU32(active ? color::kAccentHover : textColor), item.glyph);
        drawList->AddText(ImVec2(origin.x + margin + 44 * s + nudge, textY), ToU32(textColor), Tr(item.label));
        if (clicked && !active) {
            tab_ = static_cast<Tab>(item.tab);
            juice::Play(juice::Sound::Click);
        }
        ImGui::PopID();
    }

    // Bas de la barre : don, puis etat du rendu.
    const float donateHeight = 44.0f * s;
    ImGui::SetCursorScreenPos(ImVec2(origin.x + margin, origin.y + height - donateHeight - 44 * s));
    DrawDonateButton(ImVec2(width - margin * 2, donateHeight));
    ImGui::PushFont(fonts_.caption);
    std::string status = U8(services_.StatusText());
    if (services_.IsRendering()) {
        status += TrFormat(" · {:.0f} FPS", services_.MeasuredFps());
    }
    status = Ellipsize(status, width - margin * 2 - 22 * s);
    const ImVec2 dot(origin.x + margin + 8 * s, origin.y + height - 20 * s);
    const bool rendering = services_.IsRendering();
    const float pulse = rendering && juice::Enabled() ? 0.5f + 0.5f * std::sin(static_cast<float>(juice::Time()) * 3.0f) : 0.0f;
    drawList->AddCircleFilled(dot, (4.0f + 3.0f * pulse) * s, ToU32(rendering ? color::kSuccess : color::kWarning, 0.25f));
    drawList->AddCircleFilled(dot, 4.0f * s, ToU32(rendering ? color::kSuccess : color::kWarning));
    drawList->AddText(ImVec2(dot.x + 12 * s, dot.y - ImGui::GetTextLineHeight() * 0.5f), ToU32(color::kTextDim), status.c_str());
    ImGui::PopFont();
    ImGui::EndChild();
}

void ControlPanelViews::DrawDonateButton(const ImVec2& size) {
    const float s = scale_;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1 = p0 + size;
    const bool clicked = ImGui::InvisibleButton("##donate", size);
    const ImGuiID id = ImGui::GetItemID();
    const bool hovered = ImGui::IsItemHovered();
    const float hover = juice::Smooth(id, hovered ? 1.0f : 0.0f, 14.0f);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec4 pink(1.0f, 0.36f, 0.58f, 1.0f);
    const ImVec4 pinkDark(0.78f, 0.22f, 0.52f, 1.0f);
    // Fond rose qui s'illumine au survol, halo, coeur qui bat (deux pulsations rapprochees par seconde).
    drawList->AddRectFilled(p0, p1, ToU32(ImVec4(pinkDark.x, pinkDark.y, pinkDark.z, 0.22f + 0.5f * hover)), size.y * 0.5f);
    drawList->AddRect(p0, p1, ToU32(pink, 0.55f + 0.45f * hover), size.y * 0.5f, 0, 1.5f * s);
    if (hover > 0.01f) {
        for (int i = 1; i <= 3; ++i) {
            const float grow = static_cast<float>(i) * 2.5f * s;
            drawList->AddRect(p0 - ImVec2(grow, grow), p1 + ImVec2(grow, grow), ToU32(pink, 0.12f * hover / i),
                              size.y * 0.5f + grow, 0, 2.0f * s);
        }
    }
    float beat = 0.0f;
    if (juice::Enabled()) {
        const float phase = std::fmod(static_cast<float>(juice::Time()) * (hovered ? 1.6f : 1.0f), 1.0f);
        beat = std::exp(-std::pow((phase - 0.08f) / 0.05f, 2.0f)) + 0.6f * std::exp(-std::pow((phase - 0.26f) / 0.05f, 2.0f));
    }
    const float kick = juice::Impulse(id, 0.6f);
    const float heartSize = ImGui::GetFontSize() * (1.15f + 0.18f * beat + 0.6f * kick);
    const ImVec2 heartExtent = ImGui::GetFont()->CalcTextSizeA(heartSize, FLT_MAX, 0.0f, icon::kHeart);
    const ImVec2 heartCenter(p0.x + 26 * s, (p0.y + p1.y) * 0.5f);
    drawList->AddText(ImGui::GetFont(), heartSize, heartCenter - heartExtent * 0.5f + ImVec2(0, heartSize * 0.07f),
                      ToU32(ImVec4(1.0f, 0.55f + 0.25f * hover, 0.72f, 1.0f)), icon::kHeart);
    const char* label = Tr("Faire un don");
    const ImVec2 labelSize = ImGui::CalcTextSize(label);
    drawList->AddText(ImVec2(p0.x + 48 * s, (p0.y + p1.y - labelSize.y) * 0.5f), ToU32(color::kText), label);
    ImGui::SetItemTooltip("%s", Tr("Soutenir WallEnginePaper sur PayPal (ouvre le navigateur)"));
    if (clicked) {
        juice::Kick(id);
        juice::Burst(heartCenter, juice::BurstKind::Hearts, 14);
        juice::Burst(heartCenter, juice::BurstKind::Sparks, 10);
        juice::Play(juice::Sound::Heart);
        services_.OpenUrl(L"https://www.paypal.me/orontesol");
        Toast(Tr("Merci pour votre soutien ! La page PayPal s'ouvre dans votre navigateur."), ToastKind::Success);
    }
}

void ControlPanelViews::DrawTopBar() {
    const float s = scale_;
    const float height = 72.0f * s;
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;

    // Titre et phrase d'aide de la page.
    struct PageText {
        Tab tab;
        const char* title;
        const char* hint;
    };
    static constexpr PageText kPages[] = {
        {Tab::Library, "Bibliothèque", "Survolez un fond et cliquez sur lecture pour l'appliquer ; un simple clic le sélectionne pour le régler."},
        {Tab::Screens, "Écrans", "Un fond par écran, ou un seul fond étendu sur tous."},
        {Tab::LockScreen, "Écran de verrouillage", "L'image affichée par Windows quand la session est verrouillée."},
        {Tab::Playlist, "Playlist", "Changer de fond automatiquement, à intervalle régulier."},
        {Tab::Automation, "Automatisation", "Changer de fond selon l'heure, le soleil ou le thème ; profils de performance."},
        {Tab::Editor, "Éditeur de shader", "Écrivez un fond en HLSL, l'aperçu se met à jour pendant la frappe."},
        {Tab::Settings, "Paramètres", "Tout le reste, rangé par catégorie."},
    };
    const PageText* page = &kPages[0];
    for (const auto& candidate : kPages) {
        if (candidate.tab == tab_) {
            page = &candidate;
        }
    }
    ImGui::PushFont(fonts_.display);
    const float titleHeight = ImGui::GetTextLineHeight();
    drawList->AddText(ImVec2(origin.x + 24 * s, origin.y + 12 * s), ToU32(color::kText), Tr(page->title));
    ImGui::PopFont();
    ImGui::PushFont(fonts_.caption);
    drawList->AddText(ImVec2(origin.x + 25 * s, origin.y + 14 * s + titleHeight), ToU32(color::kTextDim), Tr(page->hint));
    ImGui::PopFont();

    // Commandes rapides, alignees a droite.
    const bool manualPause = services_.IsManuallyPaused();
    const bool muted = services_.Config().Data().audio.muted;
    const std::string pauseLabel = manualPause ? WithIcon(icon::kPlay, Tr("Reprendre")) : WithIcon(icon::kPause, Tr("Pause"));
    const std::string nextLabel = WithIcon(icon::kNext, Tr("Fond suivant"));
    const std::string muteLabel = std::string(muted ? icon::kMute : icon::kVolume) + "##mute";
    const ImGuiStyle& style = ImGui::GetStyle();
    const float pauseWidth = ImGui::CalcTextSize(pauseLabel.c_str()).x + style.FramePadding.x * 2;
    const float nextWidth = ImGui::CalcTextSize(nextLabel.c_str()).x + style.FramePadding.x * 2;
    const float muteWidth = ImGui::GetFrameHeight();
    float right = origin.x + width - 22 * s;
    const float buttonY = origin.y + (height - ImGui::GetFrameHeight()) * 0.5f;
    right -= pauseWidth;
    ImGui::SetCursorScreenPos(ImVec2(right, buttonY));
    if (manualPause ? juice::PrimaryButton(pauseLabel.c_str()) : juice::Button(pauseLabel.c_str())) {
        services_.SetManualPause(!manualPause);
        Toast(manualPause ? Tr("Fonds relancés") : Tr("Fonds en pause"));
    }
    right -= nextWidth + 8 * s;
    ImGui::SetCursorScreenPos(ImVec2(right, buttonY));
    if (juice::Button(nextLabel.c_str())) {
        services_.NextWallpaper();
        juice::Play(juice::Sound::Whoosh);
        juice::Burst(ImGui::GetIO().MousePos, juice::BurstKind::Sparks, 12);
        Toast(Tr("Fond suivant"));
    }
    right -= muteWidth + 8 * s;
    ImGui::SetCursorScreenPos(ImVec2(right, buttonY));
    if (muted ? juice::PrimaryButton(muteLabel.c_str(), ImVec2(muteWidth, 0))
              : juice::Button(muteLabel.c_str(), ImVec2(muteWidth, 0))) {
        services_.SetMuted(!muted);
        Toast(muted ? Tr("Son réactivé") : Tr("Son coupé"));
    }
    ImGui::SetItemTooltip("%s", muted ? Tr("Réactiver le son des fonds") : Tr("Couper le son des fonds"));

    drawList->AddLine(ImVec2(origin.x, origin.y + height - 1), ImVec2(origin.x + width, origin.y + height - 1),
                      ToU32(color::kBorder, 0.6f));
    ImGui::SetCursorScreenPos(origin + ImVec2(0, height));
}

void ControlPanelViews::DrawToast(float deltaSeconds) {
    if (toastTime_ <= 0.0f) {
        return;
    }
    toastTime_ -= deltaSeconds;
    const float age = kToastDuration - toastTime_;
    const float enter = juice::Enabled() ? juice::EaseOutBack(age / 0.4f) : 1.0f;
    const float alpha = std::clamp(toastTime_ / 0.35f, 0.0f, 1.0f) * std::clamp(age / 0.12f, 0.0f, 1.0f);
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    const float s = scale_;
    const char* glyph = toastKind_ == ToastKind::Success ? icon::kCheck : (toastKind_ == ToastKind::Error ? icon::kWarning : icon::kInfo);
    const ImVec4 tone = toastKind_ == ToastKind::Success ? color::kSuccess : (toastKind_ == ToastKind::Error ? color::kWarning : color::kAccent);
    const ImVec2 padding(16 * s, 11 * s);
    const float iconWidth = 26 * s;
    const ImVec2 textSize = ImGui::CalcTextSize(toast_.c_str());
    const ImVec2 size(textSize.x + iconWidth + padding.x * 2, textSize.y + padding.y * 2);
    const float sidebar = 236.0f * s;
    const ImVec2 position(viewport->Pos.x + sidebar + (viewport->Size.x - sidebar - size.x) * 0.5f,
                          viewport->Pos.y + viewport->Size.y - size.y - 28 * s + (1.0f - enter) * 60 * s);
    drawList->AddRectFilled(position + ImVec2(0, 6 * s), position + size + ImVec2(0, 6 * s), IM_COL32(0, 0, 0, static_cast<int>(90 * alpha)), 12 * s);
    drawList->AddRectFilled(position, position + size, ToU32(color::kPanelRaised, alpha), 12 * s);
    drawList->AddRect(position, position + size, ToU32(tone, 0.8f * alpha), 12 * s, 0, 1.5f * s);
    drawList->AddText(position + padding, ToU32(tone, alpha), glyph);
    drawList->AddText(position + padding + ImVec2(iconWidth, 0), ToU32(color::kText, alpha), toast_.c_str());
    // Temps restant : fine barre qui se vide.
    const float remaining = std::clamp(toastTime_ / kToastDuration, 0.0f, 1.0f);
    drawList->AddRectFilled(ImVec2(position.x + 12 * s, position.y + size.y - 3 * s),
                            ImVec2(position.x + 12 * s + (size.x - 24 * s) * remaining, position.y + size.y - 1.5f * s),
                            ToU32(tone, 0.7f * alpha), 1.5f * s);
}

// --------------------------------------------------------------------------------------------- //
//  Bibliotheque
// --------------------------------------------------------------------------------------------- //

std::vector<const LibraryItem*> ControlPanelViews::FilteredItems() const {
    const std::wstring query = ToLower(Utf8ToWide(search_));
    std::vector<const LibraryItem*> result;
    for (const auto& item : services_.GetLibrary().Items()) {
        const bool typeMatches = filter_ == Filter::All ||
                                 (filter_ == Filter::Shader && item.type == WallpaperType::Shader) ||
                                 (filter_ == Filter::Video && item.type == WallpaperType::Video) ||
                                 (filter_ == Filter::Web && item.type == WallpaperType::Web) ||
                                 (filter_ == Filter::Scene && item.type == WallpaperType::Scene);
        if (!typeMatches) {
            continue;
        }
        if (!query.empty() && ToLower(item.title).find(query) == std::wstring::npos &&
            ToLower(item.description).find(query) == std::wstring::npos) {
            continue;
        }
        result.push_back(&item);
    }
    return result;
}

const LibraryItem* ControlPanelViews::SelectedItem() const {
    return selectedId_.empty() ? nullptr : services_.GetLibrary().FindById(selectedId_);
}

std::string ControlPanelViews::MonitorLabel(const std::string& monitorId) const {
    if (monitorId.empty() || monitorId == kSpanMonitorId) {
        return Tr("tous les écrans");
    }
    for (const auto& monitor : monitors_) {
        if (monitor.info.id == monitorId) {
            return TrFormat("l'écran {}", monitor.number);
        }
    }
    return Tr("l'écran");
}

std::vector<std::string> ControlPanelViews::ScreensShowing(const LibraryItem& item) const {
    std::vector<std::string> labels;
    const std::string key = PathKey(item.source);
    for (const auto& surface : surfaces_) {
        if (surface.source.empty() || PathKey(surface.source) != key) {
            continue;
        }
        if (surface.monitorId == kSpanMonitorId) {
            labels.emplace_back(Tr("Tous"));
            continue;
        }
        for (const auto& monitor : monitors_) {
            if (monitor.info.id == surface.monitorId) {
                labels.push_back(std::to_string(monitor.number));
            }
        }
    }
    return labels;
}

void ControlPanelViews::Apply(const LibraryItem& item, const std::string& monitorId) {
    services_.ApplyWallpaper(item, monitorId);
    juice::Kick(CardId(item.id));
    Celebrate(ImGui::GetIO().MousePos);
    Toast(TrFormat("« {} » appliqué à {}", U8(item.title), MonitorLabel(monitorId)), ToastKind::Success);
}

void ControlPanelViews::Celebrate(ImVec2 at) {
    juice::Burst(at, juice::BurstKind::Confetti, 40);
    juice::Burst(at, juice::BurstKind::Sparks, 16);
    juice::Play(juice::Sound::Apply);
}

void ControlPanelViews::DrawLibrary(float deltaSeconds) {
    const float s = scale_;
    const float detailsWidth = 380.0f * s;
    const float spacing = 18.0f * s;
    const ImVec2 available = ImGui::GetContentRegionAvail();

    ImGui::BeginChild("##library_main", ImVec2(available.x - detailsWidth - spacing, available.y));
    DrawLibraryToolbar();
    const std::vector<const LibraryItem*> items = FilteredItems();
    ImGui::BeginChild("##library_grid");
    if (services_.GetLibrary().Items().empty()) {
        DimText(Tr("La bibliothèque est vide. Importez un fond (.hlsl, vidéo, page web, image) ou ajoutez un dossier "
                "dans les Paramètres."));
    } else if (items.empty()) {
        DimText(Tr("Aucun fond ne correspond à la recherche."));
    } else {
        DrawLibraryGrid(items);
    }
    ImGui::EndChild();
    ImGui::EndChild();

    ImGui::SameLine(0, spacing);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18 * s, 18 * s));
    ImGui::BeginChild("##library_details", ImVec2(detailsWidth, available.y), ImGuiChildFlags_AlwaysUseWindowPadding);
    DrawDetails(deltaSeconds);
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void ControlPanelViews::DrawLibraryToolbar() {
    const float s = scale_;
    const Library& library = services_.GetLibrary();
    const auto countOf = [&](WallpaperType type) {
        return std::count_if(library.Items().begin(), library.Items().end(),
                             [&](const LibraryItem& item) { return item.type == type; });
    };

    const float rightEdge = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    const std::string hint = WithIcon(icon::kSearch, Tr("Rechercher un fond…"));
    ImGui::SetNextItemWidth(std::min(240.0f * s, ImGui::GetContentRegionAvail().x * 0.26f));
    ImGui::InputTextWithHint("##search", hint.c_str(), search_, sizeof(search_));

    struct FilterDef {
        Filter filter;
        const char* glyph;
        const char* label;
        long long count;
    };
    const FilterDef filters[] = {
        {Filter::All, icon::kLibrary, Tr("Tous"), static_cast<long long>(library.Items().size())},
        {Filter::Shader, icon::kCode, Tr("Shaders"), countOf(WallpaperType::Shader)},
        {Filter::Video, icon::kVideo, Tr("Vidéos"), countOf(WallpaperType::Video)},
        {Filter::Web, icon::kGlobe, Tr("Web"), countOf(WallpaperType::Web)},
        {Filter::Scene, icon::kPicture, Tr("Images"), countOf(WallpaperType::Scene)},
    };
    // Fenetre etroite : pastilles reduites a l'icone (le nom reste en info-bulle), tout tient sur une ligne.
    const ImGuiStyle& toolbarStyle = ImGui::GetStyle();
    float fullWidth = ImGui::GetItemRectSize().x;
    for (const auto& def : filters) {
        fullWidth += ImGui::CalcTextSize(std::format("{}  {}", def.label, def.count).c_str()).x + toolbarStyle.FramePadding.x * 2 + 8 * s;
    }
    fullWidth += ImGui::CalcTextSize(Tr("Importer…")).x + ImGui::GetFrameHeight() * 2 + toolbarStyle.FramePadding.x * 2 + 40 * s;
    const bool compact = fullWidth > rightEdge - ImGui::GetItemRectMin().x + ImGui::GetWindowPos().x - ImGui::GetScrollX();
    for (const auto& def : filters) {
        ImGui::SameLine(0, 8 * s);
        const std::string label = compact ? std::format("{} {}##filter{}", def.glyph, def.count, def.label)
                                          : std::format("{}  {}##filter", def.label, def.count);
        if (PillButton(label.c_str(), filter_ == def.filter)) {
            filter_ = def.filter;
        }
        if (compact) {
            ImGui::SetItemTooltip("%s", def.label);
        }
    }

    const std::string importLabel = WithIcon(icon::kImport, Tr("Importer…"));
    const std::string refreshLabel = std::string(icon::kRefresh) + "##refresh";
    const ImGuiStyle& style = ImGui::GetStyle();
    const float buttonsWidth = ImGui::CalcTextSize(importLabel.c_str()).x + ImGui::GetFrameHeight() +
                               style.FramePadding.x * 2 + style.ItemSpacing.x;
    ImGui::SameLine();
    if (ImGui::GetCursorPosX() + buttonsWidth < rightEdge) {
        ImGui::SetCursorPosX(rightEdge - buttonsWidth);
    } else {
        ImGui::NewLine();
    }
    if (AccentButton(importLabel.c_str())) {
        if (const auto file = PickWallpaperFile(owner_)) {
            std::wstring error;
            if (services_.ImportIntoLibrary(*file, error)) {
                Toast(Tr("Fond importé dans la bibliothèque"));
            } else {
                Toast(Tr("Import impossible : ") + U8(error));
            }
        }
    }
    ImGui::SameLine();
    if (juice::Button(refreshLabel.c_str(), ImVec2(ImGui::GetFrameHeight(), 0))) {
        services_.RescanLibrary();
        RetireAllThumbnails();
        previewId_.clear();
        Toast(Tr("Bibliothèque actualisée"));
    }
    ImGui::SetItemTooltip(Tr("Actualiser la bibliothèque"));
    ImGui::Dummy(ImVec2(0, 4 * s));
}

void ControlPanelViews::DrawCardContextMenu(const LibraryItem& item) {
    if (!ImGui::BeginPopupContextItem("##card_menu")) {
        return;
    }
    ImGui::BeginDisabled(!item.supported);
    if (services_.Config().Data().layout == LayoutMode::Span) {
        if (ImGui::MenuItem(Tr("Appliquer (étendu sur tous les écrans)"))) {
            Apply(item, "");
        }
    } else {
        if (ImGui::MenuItem(Tr("Appliquer à tous les écrans"))) {
            Apply(item, "");
        }
        for (const auto& monitor : monitors_) {
            const std::string label = Tr("Appliquer à ") + U8(monitor.label);
            if (ImGui::MenuItem(label.c_str())) {
                Apply(item, monitor.info.id);
            }
        }
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    if (item.type == WallpaperType::Shader && ImGui::MenuItem(Tr("Modifier dans l'éditeur"))) {
        OpenInEditor(item);
    }
    if (ImGui::MenuItem(Tr("Exporter en paquet .wep…"))) {
        ExportItem(item);
    }
    if (ImGui::MenuItem(Tr("Ouvrir l'emplacement du fichier"))) {
        OpenInShell(item.source.parent_path());
    }
    ImGui::EndPopup();
}

void ControlPanelViews::DrawLibraryGrid(const std::vector<const LibraryItem*>& items) {
    const float s = scale_;
    const float spacing = 16.0f * s;
    const float minCardWidth = 212.0f * s;
    const float rounding = 12.0f * s;
    const float availableWidth = ImGui::GetContentRegionAvail().x;
    const int columns = std::max(1, static_cast<int>((availableWidth + spacing) / (minCardWidth + spacing)));
    const float cardWidth = std::floor((availableWidth - spacing * (columns - 1)) / columns);
    const float imageHeight = std::floor(cardWidth * 9.0f / 16.0f);
    const float cardHeight = imageHeight + 60.0f * s;
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const std::string spanOrTarget =
        services_.Config().Data().layout == LayoutMode::Span ? std::string() : targetMonitor_;

    for (size_t i = 0; i < items.size(); ++i) {
        const LibraryItem& item = *items[i];
        if (i % columns != 0) {
            ImGui::SameLine(0, spacing);
        } else if (i > 0) {
            ImGui::Dummy(ImVec2(0, spacing - ImGui::GetStyle().ItemSpacing.y));
        }
        ImGui::PushID(item.id.c_str());
        const ImVec2 slot = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##card", ImVec2(cardWidth, cardHeight));
        const ImGuiID cardId = CardId(item.id);
        const bool hovered = ImGui::IsItemHovered();
        const bool visible = ImGui::IsItemVisible();

        // Animations : apparition en cascade, soulevement au survol, flash apres application.
        const float appear = juice::EaseOutCubic(
            static_cast<float>((juice::Time() - tabChangedAt_ - 0.03 * static_cast<double>(std::min<size_t>(i, 24))) / 0.35));
        const float lift = juice::Smooth(cardId ^ 0xA11CEu, hovered ? 1.0f : 0.0f, 14.0f);
        const float flash = juice::Impulse(cardId, 0.8f);
        const ImVec2 offset(0.0f, -5.0f * s * lift + (1.0f - appear) * 24.0f * s);
        const ImVec2 p0 = slot + offset;
        const ImVec2 p1 = p0 + ImVec2(cardWidth, cardHeight);
        const ImVec2 imageMax(p1.x, p0.y + imageHeight);
        const auto col = [&](const ImVec4& c, float a = 1.0f) { return ToU32(c, a * appear); };

        // Bouton rond « appliquer » au centre de la vignette, visible au survol.
        const ImVec2 playCenter((p0.x + imageMax.x) * 0.5f, (p0.y + imageMax.y) * 0.5f);
        const float playRadius = 24.0f * s * juice::EaseOutBack(lift);
        const bool overPlay = hovered && item.supported && [&] { const ImVec2 d = ImGui::GetIO().MousePos - playCenter; return d.x * d.x + d.y * d.y; }() <= (28.0f * s) * (28.0f * s);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            selectedId_ = item.id;
            if (overPlay) {
                Apply(item, spanOrTarget);
            } else {
                juice::Play(juice::Sound::Click);
            }
        }
        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && item.supported && !overPlay) {
            Apply(item, spanOrTarget);
        }
        if (!overPlay && !item.description.empty() && ImGui::BeginItemTooltip()) {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
            ImGui::TextUnformatted(U8(item.description).c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        } else if (overPlay) {
            ImGui::SetItemTooltip("%s", Tr("Appliquer ce fond"));
        }
        DrawCardContextMenu(item);

        if (visible) {
            const bool selected = item.id == selectedId_;
            // Ombre portee qui s'etend quand la carte se souleve.
            drawList->AddRectFilled(p0 + ImVec2(0, 4 * s + 6 * s * lift), p1 + ImVec2(0, 4 * s + 6 * s * lift),
                                    IM_COL32(0, 0, 0, static_cast<int>((40 + 70 * lift) * appear)), rounding);
            drawList->AddRectFilled(p0, p1, col(hovered || selected ? color::kPanelRaised : color::kPanel), rounding);
            const ImTextureID texture = ThumbnailFor(item);
            if (HasTexture(texture)) {
                // Leger zoom de l'image au survol (la vignette « respire »).
                const float zoom = 1.0f + 0.06f * lift;
                const ImVec2 uv0(0.5f - 0.5f / zoom, 0.5f - 0.5f / zoom);
                const ImVec2 uv1(0.5f + 0.5f / zoom, 0.5f + 0.5f / zoom);
                drawList->AddImageRounded(texture, p0, imageMax, uv0, uv1, IM_COL32(255, 255, 255, static_cast<int>(255 * appear)),
                                          rounding, ImDrawFlags_RoundCornersTop);
            } else {
                DrawPlaceholder(drawList, p0, imageMax, item.type, rounding, ImDrawFlags_RoundCornersTop);
            }
            if (lift > 0.01f && item.supported) {
                drawList->AddRectFilled(p0, imageMax, IM_COL32(8, 6, 20, static_cast<int>(70 * lift)), rounding, ImDrawFlags_RoundCornersTop);
                const float pulse = overPlay && juice::Enabled() ? 0.5f + 0.5f * std::sin(static_cast<float>(juice::Time()) * 6.0f) : 0.0f;
                drawList->AddCircleFilled(playCenter, playRadius + 6.0f * s * pulse, ToU32(color::kAccent, 0.25f * lift));
                drawList->AddCircleFilled(playCenter, playRadius, ToU32(overPlay ? color::kAccentHover : color::kAccent, 0.95f * lift));
                // Triangle « lecture » dessine (pas de glyphe : net a toutes les tailles).
                const float r = playRadius * 0.42f;
                drawList->AddTriangleFilled(playCenter + ImVec2(-r * 0.6f, -r), playCenter + ImVec2(-r * 0.6f, r),
                                            playCenter + ImVec2(r * 1.05f, 0.0f), IM_COL32(255, 255, 255, static_cast<int>(255 * lift)));
            }

            ImGui::PushFont(fonts_.caption);
            if (!item.supported) {
                drawList->AddRectFilled(p0, imageMax, IM_COL32(0, 0, 0, 120), rounding, ImDrawFlags_RoundCornersTop);
                const char* soon = Tr("Bientôt");
                const float soonWidth = ImGui::CalcTextSize(soon).x + 16 * s;
                DrawPill(drawList, ImVec2(imageMax.x - soonWidth - 8 * s, p0.y + 8 * s), soon,
                         ToU32(color::kWarning, 0.9f), IM_COL32(20, 16, 8, 255), 8 * s, 3 * s);
            }
            float badgeX = p0.x + 8 * s;
            for (const auto& screen : ScreensShowing(item)) {
                const std::string text = std::string(icon::kMonitor) + " " + screen;
                DrawPill(drawList, ImVec2(badgeX, p0.y + 8 * s), text.c_str(), ToU32(color::kAccent, 0.92f),
                         IM_COL32_WHITE, 8 * s, 3 * s);
                badgeX += ImGui::CalcTextSize(text.c_str()).x + 22 * s;
            }
            ImGui::PopFont();

            const std::string title = Ellipsize(U8(item.title), cardWidth - 24 * s);
            drawList->AddText(ImVec2(p0.x + 12 * s, imageMax.y + 9 * s), col(color::kText), title.c_str());
            ImGui::PushFont(fonts_.caption);
            const std::string typeText = std::string(TypeIcon(item.type)) + "  " + TypeLabel(item.type);
            drawList->AddText(ImVec2(p0.x + 12 * s, imageMax.y + 33 * s), col(TypeColor(item.type), 0.9f), typeText.c_str());
            if (item.userImported) {
                const char* imported = Tr("Importé");
                drawList->AddText(ImVec2(p1.x - ImGui::CalcTextSize(imported).x - 12 * s, imageMax.y + 33 * s),
                                  col(color::kTextDim), imported);
            }
            ImGui::PopFont();

            if (flash > 0.0f) {
                drawList->AddRectFilled(p0, p1, IM_COL32(255, 255, 255, static_cast<int>(110 * flash)), rounding);
                const float grow = (1.0f - flash) * 14.0f * s;
                drawList->AddRect(p0 - ImVec2(grow, grow), p1 + ImVec2(grow, grow), ToU32(color::kAccentHover, flash),
                                  rounding + grow, 0, 3.0f * s);
            }
            if (selected) {
                const float glow = juice::Enabled() ? 0.55f + 0.45f * std::sin(static_cast<float>(juice::Time()) * 2.5f) : 1.0f;
                drawList->AddRect(p0 - ImVec2(2 * s, 2 * s), p1 + ImVec2(2 * s, 2 * s), ToU32(color::kAccent, 0.3f * glow), rounding + 2 * s, 0, 4.0f * s);
                drawList->AddRect(p0, p1, ToU32(color::kAccent), rounding, 0, 2.0f * s);
            } else if (hovered) {
                drawList->AddRect(p0, p1, ToU32(color::kBorder, lift), rounding, 0, 1.0f * s);
            }
        }
        ImGui::PopID();
    }
}

void ControlPanelViews::DrawPlaceholder(ImDrawList* drawList, ImVec2 min, ImVec2 max, WallpaperType type,
                                        float rounding, ImDrawFlags flags) const {
    drawList->AddRectFilled(min, max, ToU32(color::kFrame), rounding, flags);
    const char* glyph = TypeIcon(type);
    const float size = std::min(fonts_.glyphs->FontSize, (max.y - min.y) * 0.45f);
    const ImVec2 textSize = fonts_.glyphs->CalcTextSizeA(size, FLT_MAX, 0.0f, glyph);
    const ImVec2 center = (min + max) * 0.5f;
    drawList->AddText(fonts_.glyphs, size, center - textSize * 0.5f, ToU32(TypeColor(type), 0.55f), glyph);
}

// --------------------------------------------------------------------------------------------- //
//  Panneau de details : apercu en direct, application, reglages
// --------------------------------------------------------------------------------------------- //

void ControlPanelViews::EnsurePreview(const LibraryItem& item) {
    if (previewId_ == item.id) {
        return;
    }
    previewId_ = item.id;
    previewBackend_.reset();
    previewError_.clear();
    previewTime_ = 0.0;
    previewFrame_ = 0;
    // Un fond web a besoin d'une vraie fenetre (WebView2) : pas d'apercu hors ecran.
    if (!item.supported || item.type == WallpaperType::Web) {
        return;
    }
    RenderDevice& device = services_.Device();
    if (!previewTarget_ && !previewTarget_.Create(device.Device(), kPreviewWidth, kPreviewHeight)) {
        previewError_ = L"texture d'aperçu indisponible";
        return;
    }
    std::wstring error;
    auto backend = CreateWallpaperBackend(item.type, error);
    const WallpaperDesc desc = services_.Config().Resolve(item.Ref());
    const AudioSettings& audio = services_.Config().Data().audio;
    const BackendInitContext init{device, owner_, kPreviewWidth, kPreviewHeight, desc, audio.volume, audio.muted};
    if (backend && backend->Initialize(init, error)) {
        previewBackend_ = std::move(backend);
    } else {
        previewError_ = error;
    }
}

void ControlPanelViews::RenderPreview(float deltaSeconds, const MouseState& mouse) {
    if (!previewBackend_ || !previewTarget_) {
        return;
    }
    previewTime_ += deltaSeconds;
    FrameContext frame;
    frame.time = previewTime_;
    frame.deltaTime = deltaSeconds;
    frame.frameIndex = previewFrame_++;
    frame.frameRate = 60.0f;
    frame.width = kPreviewWidth;
    frame.height = kPreviewHeight;
    frame.mouse = mouse;
    services_.CurrentAudio(previewAudio_);  // l'apercu reagit a la musique comme le vrai fond
    frame.audio = &previewAudio_;

    const auto& effectsMap = services_.Config().Data().effects;
    const auto it = effectsMap.find(previewId_);
    std::wstring error;
    if (it == effectsMap.end() || !it->second.Active() ||
        !previewEffects_.Prepare(services_.Device(), kPreviewWidth, kPreviewHeight, error)) {
        previewEffects_.Release();
        previewBackend_->Invalidate();  // (l'apercu redessine toujours : rien a perdre)
        previewBackend_->Render(previewTarget_.rtv.Get(), frame);
        return;
    }
    previewBackend_->Invalidate();
    previewBackend_->Render(previewEffects_.SceneTarget(), frame);
    previewRipples_.Advance(deltaSeconds);
    previewEffectsTime_ += deltaSeconds;
    EffectFrame effectFrame;
    effectFrame.time = previewEffectsTime_;
    effectFrame.bass = previewAudio_.bass;
    effectFrame.beat = previewAudio_.beat;
    effectFrame.mouseX = mouse.x;
    effectFrame.mouseY = static_cast<float>(kPreviewHeight) - mouse.y;
    effectFrame.mouseInside = mouse.inside;
    effectFrame.ripples = &previewRipples_;
    effectFrame.trail = &previewTrail_;
    previewEffects_.Apply(previewTarget_.rtv.Get(), it->second, effectFrame);
}

bool ControlPanelViews::DrawParameter(const ParamDescriptor& desc, ParamValue& value) {
    if (desc.kind == ParamKind::Bool) {
        bool enabled = false;
        if (const auto* b = std::get_if<bool>(&value)) {
            enabled = *b;
        } else if (const auto* f = std::get_if<float>(&value)) {
            enabled = *f > 0.5f;
        }
        if (juice::Switch(Tr(desc.label.c_str()), &enabled)) {
            value = enabled;
            return true;
        }
        return false;
    }

    ImGui::PushFont(fonts_.caption);
    ImGui::PushStyleColor(ImGuiCol_Text, color::kTextDim);
    ImGui::TextUnformatted(Tr(desc.label.c_str()));
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::SetNextItemWidth(-FLT_MIN);

    if (desc.kind == ParamKind::Choice) {
        int index = 0;
        if (const auto* f = std::get_if<float>(&value)) {
            index = static_cast<int>(*f + 0.5f);
        }
        index = std::clamp(index, 0, std::max(0, static_cast<int>(desc.options.size()) - 1));
        bool changed = false;
        const char* current = desc.options.empty() ? "" : Tr(desc.options[static_cast<size_t>(index)].c_str());
        if (ImGui::BeginCombo("##choice", current)) {
            for (size_t i = 0; i < desc.options.size(); ++i) {
                if (ImGui::Selectable(Tr(desc.options[i].c_str()), static_cast<int>(i) == index)) {
                    value = static_cast<float>(i);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        return changed;
    }

    if (desc.kind == ParamKind::Color) {
        Color colorValue = std::get_if<Color>(&value) ? std::get<Color>(value) : std::get<Color>(desc.defaultValue);
        if (ImGui::ColorEdit3("##color", colorValue.data(),
                              ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_PickerHueWheel)) {
            colorValue[3] = 1.0f;
            value = colorValue;
            return true;
        }
        return false;
    }

    float number = 0.0f;
    if (const auto* f = std::get_if<float>(&value)) {
        number = *f;
    } else if (const auto* fd = std::get_if<float>(&desc.defaultValue)) {
        number = *fd;
    }
    const char* format = (desc.maxValue - desc.minValue) >= 20.0f ? "%.0f" : "%.2f";
    if (juice::SliderFloat("##value", &number, desc.minValue, desc.maxValue, format)) {
        value = number;
        return true;
    }
    return false;
}

void ControlPanelViews::DrawEditor(float deltaSeconds) {
    if (!editor_) {
        editor_ = std::make_unique<ShaderEditor>(services_, owner_);
    }
    editor_->Draw(deltaSeconds, fonts_, scale_);
    if (std::string notice = editor_->TakeNotice(); !notice.empty()) {
        Toast(std::move(notice));
    }
}

void ControlPanelViews::SelectTab(std::wstring_view tab) {
    static constexpr std::pair<std::wstring_view, Tab> kNames[] = {
        {L"bibliotheque", Tab::Library}, {L"ecrans", Tab::Screens},      {L"playlist", Tab::Playlist},
        {L"verrouillage", Tab::LockScreen},
        {L"automatisation", Tab::Automation}, {L"editeur", Tab::Editor}, {L"parametres", Tab::Settings}};
    for (const auto& [name, value] : kNames) {
        if (tab == name) {
            tab_ = value;
        }
    }
}

void ControlPanelViews::EditShader(const std::filesystem::path& file) {
    if (!editor_) {
        editor_ = std::make_unique<ShaderEditor>(services_, owner_);
    }
    if (editor_->Open(file)) {
        tab_ = Tab::Editor;
    }
}

void ControlPanelViews::ImportFiles(const std::vector<std::filesystem::path>& files) {
    int imported = 0;
    std::wstring lastError;
    for (const auto& file : files) {
        std::wstring error;
        // Un dossier depose : son project.json (ou index.html) est importe.
        std::filesystem::path source = file;
        std::error_code ec;
        if (std::filesystem::is_directory(file, ec)) {
            source = std::filesystem::exists(file / L"project.json", ec) ? file / L"project.json" : file / L"index.html";
        }
        if (services_.ImportIntoLibrary(source, error)) {
            ++imported;
        } else {
            lastError = file.filename().wstring() + L" : " + error;
        }
    }
    tab_ = Tab::Library;
    Toast(lastError.empty() ? TrFormat("{} fond(s) importé(s)", imported)
                            : TrFormat("{} fond(s) importé(s) · {}", imported, U8(lastError)));
}

std::filesystem::path ControlPanelViews::WritePreview(const LibraryItem& item) {
    std::error_code ec;
    if (!item.previewImage.empty() && std::filesystem::exists(item.previewImage, ec)) {
        return item.previewImage;
    }
    // Miniature rendue par le moteur (shaders) : enregistree dans un fichier temporaire.
    const auto it = thumbnails_.find(item.id);
    if (it == thumbnails_.end() || !it->second.rendered.texture) {
        return {};
    }
    wchar_t folder[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, folder);
    const std::filesystem::path file = std::filesystem::path(folder) / L"wallenginepaper-preview.png";
    std::wstring error;
    return SaveTextureToPng(services_.Device(), it->second.rendered.texture.Get(), file, 960, error) ? file
                                                                                                    : std::filesystem::path();
}

void ControlPanelViews::ExportItem(const LibraryItem& item) {
    const std::wstring name = SafeFolderName(item.title) + L".wep";
    const auto destination = PickPackageDestination(owner_, name);
    if (!destination) {
        return;
    }
    std::wstring error;
    if (services_.ExportPackage(item, *destination, WritePreview(item), error)) {
        Toast(Tr("Paquet exporté : ") + U8(destination->filename().wstring()));
    } else {
        Toast(Tr("Export impossible : ") + U8(error));
    }
}

void ControlPanelViews::OpenInEditor(const LibraryItem& item) {
    if (!editor_) {
        editor_ = std::make_unique<ShaderEditor>(services_, owner_);
    }
    if (editor_->Open(item.source)) {
        tab_ = Tab::Editor;
    }
}

void ControlPanelViews::DrawEffects(const LibraryItem& item) {
    const float s = scale_;
    ImGui::Spacing();
    if (!ImGui::CollapsingHeader(Tr("Effets et interaction"))) {
        return;
    }
    if (item.type == WallpaperType::Web) {
        DimText(Tr("Les fonds web s'affichent eux-mêmes (WebView2) : effets, particules et interaction ne s'y appliquent pas."));
        return;
    }
    AppConfig& config = services_.Config().Data();
    EffectSettings effects;
    if (const auto it = config.effects.find(item.id); it != config.effects.end()) {
        effects = it->second;
    }
    bool changed = false;
    bool committed = false;  // fin d'un glisser : moment d'enregistrer
    const auto track = [&](bool edited) {
        changed |= edited;
        committed |= ImGui::IsItemDeactivatedAfterEdit() || (edited && !ImGui::IsItemActive());
    };

    static constexpr const char* kEffectLabels[kEffectCount] = {"Aberration chromatique", "Flou", "Bloom",
                                                                "Vignettage", "Grain film", "Lignes de balayage"};
    ImGui::SeparatorText(Tr("Post-effets (dans l'ordre d'application)"));
    int moveFrom = -1;
    int moveTo = -1;
    for (size_t i = 0; i < kEffectCount; ++i) {
        const EffectId id = effects.order[i];
        const size_t index = static_cast<size_t>(id);
        ImGui::PushID(static_cast<int>(index));
        ImGui::BeginDisabled(i == 0);
        if (ImGui::ArrowButton("##up", ImGuiDir_Up)) {
            moveFrom = static_cast<int>(i);
            moveTo = static_cast<int>(i) - 1;
        }
        ImGui::EndDisabled();
        ImGui::SameLine(0, 2 * s);
        ImGui::BeginDisabled(i + 1 == kEffectCount);
        if (ImGui::ArrowButton("##down", ImGuiDir_Down)) {
            moveFrom = static_cast<int>(i);
            moveTo = static_cast<int>(i) + 1;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        float value = effects.strength[index] * 100.0f;
        const std::string format = std::string(Tr(kEffectLabels[index])) + (value <= 0.0f ? Tr(" : désactivé") : " : %.0f %%");
        if (juice::SliderFloat("##strength", &value, 0.0f, 100.0f, format.c_str())) {
            effects.strength[index] = std::clamp(value / 100.0f, 0.0f, 1.0f);
            changed = true;
        }
        committed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::PopID();
    }
    if (moveFrom >= 0) {
        std::swap(effects.order[static_cast<size_t>(moveFrom)], effects.order[static_cast<size_t>(moveTo)]);
        changed = committed = true;
    }

    ImGui::SeparatorText(Tr("Particules"));
    static constexpr const char* kOverlayLabels[kOverlayCount] = {"Aucune", "Pluie sur vitre", "Neige", "Lucioles",
                                                                  "Poussière"};
    int overlay = static_cast<int>(effects.overlay);
    ImGui::SetNextItemWidth(-FLT_MIN);
    const char* overlayItems[kOverlayCount];
    for (size_t i = 0; i < kOverlayCount; ++i) {
        overlayItems[i] = Tr(kOverlayLabels[i]);
    }
    if (ImGui::Combo("##overlay", &overlay, overlayItems, static_cast<int>(kOverlayCount))) {
        effects.overlay = static_cast<OverlayType>(overlay);
        changed = committed = true;
    }
    if (effects.overlay != OverlayType::None) {
        const auto percent = [&](const char* label, float& v) {
            float shown = v * 100.0f;
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (juice::SliderFloat(label, &shown, 0.0f, 100.0f, (std::string(label + 2) + " : %.0f %%").c_str())) {
                v = std::clamp(shown / 100.0f, 0.0f, 1.0f);
                changed = true;
            }
            committed |= ImGui::IsItemDeactivatedAfterEdit();
        };
        percent("##Intensité", effects.overlayIntensity);
        percent("##Réaction au son", effects.overlayAudio);
        percent("##Réaction à la souris", effects.overlayMouse);
    }

    ImGui::SeparatorText(Tr("Souris"));
    if (juice::Switch(Tr("Ondulations au clic sur le bureau"), &effects.ripples)) {
        changed = committed = true;
    }
    if (effects.ripples) {
        float strength = effects.rippleStrength * 100.0f;
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (juice::SliderFloat("##ripple_strength", &strength, 0.0f, 100.0f, Tr("Amplitude : %.0f %%"))) {
            effects.rippleStrength = std::clamp(strength / 100.0f, 0.0f, 1.0f);
            changed = true;
        }
        committed |= ImGui::IsItemDeactivatedAfterEdit();
    }
    if (juice::Switch(Tr("Traînée derrière le curseur"), &effects.trail)) {
        changed = committed = true;
    }
    if (effects.trail) {
        ImGui::SameLine();
        if (ImGui::ColorEdit3("##trail_color", effects.trailColor.data(), ImGuiColorEditFlags_NoInputs)) {
            changed = true;
        }
        committed |= ImGui::IsItemDeactivatedAfterEdit();
    }
    DimText(Tr("Sans aucun effet, le fond est dessiné directement : aucun coût. Cliquez dans l'aperçu pour essayer."));

    if (changed) {
        // L'apercu suit en direct ; l'ecran et config.json a la fin du geste (pas a chaque pixel de glisser).
        config.effects[item.id] = effects;
        if (effects == EffectSettings{}) {
            config.effects.erase(item.id);
        }
    }
    if (committed) {
        services_.SetWallpaperEffects(item, effects);
    }
    ImGui::Spacing();
    if (juice::Button(WithIcon(icon::kReset, Tr("Réinitialiser les effets")).c_str(), ImVec2(-FLT_MIN, 0))) {
        services_.ResetWallpaperEffects(item);
        previewRipples_.Clear();
        previewTrail_.Clear();
        Toast(Tr("Effets réinitialisés"));
    }
}

void ControlPanelViews::DrawParameters(const LibraryItem& item) {
    // Source des reglages : l'apercu, ou a defaut le fond affiche (fonds web, sans apercu hors ecran).
    IWallpaperBackend* backend = previewBackend_ ? previewBackend_.get() : services_.LiveBackendFor(item);
    if (!backend) {
        if (!previewError_.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, color::kWarning);
            ImGui::TextWrapped("%s  %s", icon::kWarning, U8(previewError_).c_str());
            ImGui::PopStyleColor();
        } else if (item.type == WallpaperType::Web && item.supported) {
            DimText(Tr("Les réglages de ce fond web apparaissent ici une fois qu'il est affiché sur un écran."));
        }
        return;
    }
    const std::vector<ParamDescriptor> descriptors = backend->Parameters();
    if (descriptors.empty()) {
        return;
    }
    ImGui::SeparatorText(Tr("Réglages"));
    const ParamMap values = backend->ParameterValues();
    for (const auto& desc : descriptors) {
        ImGui::PushID(desc.name.c_str());
        ParamValue value = desc.defaultValue;
        if (const auto it = values.find(desc.name); it != values.end()) {
            value = it->second;
        }
        if (DrawParameter(desc, value)) {
            if (previewBackend_) {
                previewBackend_->SetParameter(desc.name, value);
            }
            services_.SetWallpaperParameter(item, desc.name, value);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            InvalidateThumbnail(item.id);
        }
        ImGui::PopID();
    }
    ImGui::Spacing();
    const std::string resetLabel = WithIcon(icon::kReset, Tr("Réinitialiser les réglages"));
    if (juice::Button(resetLabel.c_str(), ImVec2(-FLT_MIN, 0))) {
        services_.ResetWallpaperParameters(item);
        previewId_.clear();
        InvalidateThumbnail(item.id);
        Toast(Tr("Réglages réinitialisés"));
    }
}

void ControlPanelViews::DrawDetails(float deltaSeconds) {
    const float s = scale_;
    const LibraryItem* item = SelectedItem();
    if (!item) {
        DimText(Tr("Sélectionnez un fond pour voir son aperçu en direct et ses réglages."));
        return;
    }
    EnsurePreview(*item);

    // Apercu interactif : la souris au-dessus de l'apercu pilote iMouse / la parallaxe.
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = std::floor(width * 9.0f / 16.0f);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1 = p0 + ImVec2(width, height);
    ImGui::InvisibleButton("##preview", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        const ImVec2 local = ImGui::GetIO().MousePos - p0;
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
            previewRipples_.Add(u * kPreviewWidth, v * kPreviewHeight);
        }
        previewTrail_.Update(u * kPreviewWidth, v * kPreviewHeight, true, deltaSeconds);
        previewMouse_.pressed = down;
    } else {
        previewMouse_.inside = false;
        previewMouse_.pressed = false;
        previewTrail_.Update(0.0f, 0.0f, false, deltaSeconds);
        previewMouse_.normX *= 0.9f;
        previewMouse_.normY *= 0.9f;
    }
    const float blend = 1.0f - std::exp(-deltaSeconds * 6.0f);
    previewMouse_.parallaxX += (previewMouse_.normX - previewMouse_.parallaxX) * blend;
    previewMouse_.parallaxY += (previewMouse_.normY - previewMouse_.parallaxY) * blend;
    RenderPreview(deltaSeconds, previewMouse_);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float rounding = 10 * s;
    if (previewBackend_) {
        drawList->AddImageRounded(ToTextureId(previewTarget_.srv.Get()), p0, p1, ImVec2(0, 0), ImVec2(1, 1),
                                  IM_COL32_WHITE, rounding);
        ImGui::PushFont(fonts_.caption);
        DrawPill(drawList, p0 + ImVec2(8 * s, height - 26 * s), Tr("●  Aperçu en direct"), IM_COL32(0, 0, 0, 150),
                 ToU32(color::kSuccess), 8 * s, 3 * s);
        ImGui::PopFont();
    } else if (const ImTextureID texture = ThumbnailFor(*item); HasTexture(texture)) {
        drawList->AddImageRounded(texture, p0, p1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, rounding);
    } else {
        DrawPlaceholder(drawList, p0, p1, item->type, rounding, ImDrawFlags_RoundCornersAll);
    }

    ImGui::Spacing();
    ImGui::PushFont(fonts_.heading);
    ImGui::TextWrapped("%s", U8(item->title).c_str());
    ImGui::PopFont();
    ImGui::PushFont(fonts_.caption);
    ImGui::PushStyleColor(ImGuiCol_Text, TypeColor(item->type));
    ImGui::Text("%s  %s", TypeIcon(item->type), TypeLabel(item->type));
    ImGui::PopStyleColor();
    if (!item->author.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("·  %s", U8(item->author).c_str());
    }
    ImGui::PopFont();
    if (!item->description.empty()) {
        DimText(U8(item->description).c_str());
    }
    ImGui::Spacing();

    if (!item->supported) {
        ImGui::PushStyleColor(ImGuiCol_Text, color::kWarning);
        if (item->type == WallpaperType::Web) {
            ImGui::TextWrapped("%s  Les fonds web nécessitent le runtime Microsoft Edge WebView2, introuvable sur ce PC.",
                               icon::kWarning);
        } else {
            ImGui::TextWrapped("%s  Ce type de fond n'est pas disponible dans cette version.", icon::kWarning);
        }
        ImGui::PopStyleColor();
        ImGui::Spacing();
    }

    // Ecran cible
    const bool span = services_.Config().Data().layout == LayoutMode::Span;
    if (span) {
        targetMonitor_.clear();
        DimText(Tr("Mode étendu : le fond couvre tous les écrans."));
    } else {
        ImGui::PushFont(fonts_.caption);
        ImGui::TextDisabled(Tr("Afficher sur"));
        ImGui::PopFont();
        std::string current = Tr("Tous les écrans");
        for (const auto& monitor : monitors_) {
            if (monitor.info.id == targetMonitor_) {
                current = U8(monitor.label);
            }
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##target", current.c_str())) {
            if (ImGui::Selectable(Tr("Tous les écrans"), targetMonitor_.empty())) {
                targetMonitor_.clear();
            }
            for (const auto& monitor : monitors_) {
                if (ImGui::Selectable(U8(monitor.label).c_str(), monitor.info.id == targetMonitor_)) {
                    targetMonitor_ = monitor.info.id;
                }
            }
            ImGui::EndCombo();
        }
    }

    ImGui::BeginDisabled(!item->supported);
    const std::string applyLabel = WithIcon(icon::kCheck, Tr("Appliquer le fond"));
    if (AccentButton(applyLabel.c_str(), ImVec2(-FLT_MIN, 40 * s))) {
        Apply(*item, targetMonitor_);
    }
    ImGui::EndDisabled();

    const std::vector<std::string> screens = ScreensShowing(*item);
    if (!screens.empty()) {
        std::string shown;
        for (const auto& screen : screens) {
            shown += (shown.empty() ? "" : ", ") + (screen == Tr("Tous") ? std::string(Tr("tous les écrans")) : Tr("écran ") + screen);
        }
        ImGui::PushFont(fonts_.caption);
        ImGui::PushStyleColor(ImGuiCol_Text, color::kSuccess);
        ImGui::TextWrapped("%s  %s", icon::kCheck, TrFormat("Affiché sur : {}", shown).c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    // Actions secondaires : ecran de verrouillage, editeur.
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    const bool editable = item->type == WallpaperType::Shader;
    if (juice::Button(WithIcon(icon::kLock, Tr("Écran de verrouillage")).c_str(), ImVec2(editable ? half : -FLT_MIN, 0))) {
        std::wstring error;
        if (services_.UseOnLockScreen(*item, error)) {
            juice::Burst(ImGui::GetIO().MousePos, juice::BurstKind::Sparks, 14);
            juice::Play(juice::Sound::Success);
            Toast(Tr("Image envoyée à l'écran de verrouillage"), ToastKind::Success);
        } else {
            Toast(Tr("Écran de verrouillage : ") + U8(error), ToastKind::Error);
        }
    }
    ImGui::SetItemTooltip("%s", Tr("Mettre ce fond sur l'écran de verrouillage de Windows (image fixe)"));
    if (editable) {
        ImGui::SameLine();
        if (juice::Button(WithIcon(icon::kCode, Tr("Modifier")).c_str(), ImVec2(-FLT_MIN, 0))) {
            OpenInEditor(*item);
        }
        ImGui::SetItemTooltip("%s", Tr("Ouvrir dans l'éditeur de shader"));
    }
    ImGui::Spacing();
    DrawParameters(*item);
    DrawEffects(*item);
}

// --------------------------------------------------------------------------------------------- //
//  Miniatures
// --------------------------------------------------------------------------------------------- //

ImTextureID ControlPanelViews::ThumbnailFor(const LibraryItem& item) {
    Thumbnail& thumbnail = thumbnails_[item.id];
    if (!thumbnail.attempted &&
        std::find(pendingThumbnails_.begin(), pendingThumbnails_.end(), item.id) == pendingThumbnails_.end()) {
        pendingThumbnails_.push_back(item.id);
    }
    if (thumbnail.rendered) {
        return ToTextureId(thumbnail.rendered.srv.Get());
    }
    if (thumbnail.image) {
        return ToTextureId(thumbnail.image.view.Get());
    }
    return ImTextureID{};
}

void ControlPanelViews::InvalidateThumbnail(const std::string& id) {
    if (const auto it = thumbnails_.find(id); it != thumbnails_.end()) {
        it->second.attempted = false;
    }
}

// Une miniature par image au plus : la compilation d'un shader inconnu prend quelques centaines de ms,
// on etale donc ce cout plutot que de figer l'interface a l'ouverture.
void ControlPanelViews::GeneratePendingThumbnail() {
    while (!pendingThumbnails_.empty()) {
        const std::string id = pendingThumbnails_.front();
        pendingThumbnails_.erase(pendingThumbnails_.begin());
        const LibraryItem* item = services_.GetLibrary().FindById(id);
        if (!item) {
            continue;
        }
        Thumbnail& slot = thumbnails_[id];
        if (slot.attempted) {
            continue;
        }
        // Nouvelle miniature construite a part ; l'ancienne est mise de cote (et non detruite) car
        // l'image precedente a pu la referencer.
        Thumbnail fresh = BuildThumbnail(*item);
        fresh.attempted = true;
        retiredThumbnails_.push_back(std::move(slot));
        slot = std::move(fresh);
        return;
    }
}

ControlPanelViews::Thumbnail ControlPanelViews::BuildThumbnail(const LibraryItem& item) {
    Thumbnail thumbnail;
    RenderDevice& device = services_.Device();
    if (!item.previewImage.empty()) {
        thumbnail.image = LoadTextureFromFile(device.Device(), item.previewImage, 512);
        if (thumbnail.image) {
            return thumbnail;
        }
    }
    if (item.type == WallpaperType::Scene) {
        thumbnail.image = LoadTextureFromFile(device.Device(), item.source, 512);
        return thumbnail;
    }
    if (item.type == WallpaperType::Video) {
        thumbnail.image = LoadVideoThumbnail(device.Device(), item.source, 512);
        return thumbnail;
    }
    if (!item.supported || item.type != WallpaperType::Shader ||
        !thumbnail.rendered.Create(device.Device(), kThumbWidth, kThumbHeight)) {
        return thumbnail;
    }
    std::wstring error;
    auto backend = CreateWallpaperBackend(item.type, error);
    const WallpaperDesc desc = services_.Config().Resolve(item.Ref());
    const BackendInitContext init{device, owner_, kThumbWidth, kThumbHeight, desc};
    if (!backend || !backend->Initialize(init, error)) {
        thumbnail.rendered.Reset();
        return thumbnail;
    }
    FrameContext frame;
    frame.time = 4.0;
    frame.deltaTime = 4.0f;  // instantane a t = 4 s : les animations ont eu le temps de demarrer
    frame.frameRate = 60.0f;
    frame.width = kThumbWidth;
    frame.height = kThumbHeight;
    frame.mouse.x = kThumbWidth * 0.5f;
    frame.mouse.y = kThumbHeight * 0.5f;
    frame.audio = &silence_;
    backend->Render(thumbnail.rendered.rtv.Get(), frame);
    return thumbnail;
}

// --------------------------------------------------------------------------------------------- //
//  Ecrans
// --------------------------------------------------------------------------------------------- //

void ControlPanelViews::DrawScreens() {
    const float s = scale_;
    const AppConfig& config = services_.Config().Data();
    const bool span = config.layout == LayoutMode::Span;

    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(Tr("Disposition des écrans"));
    ImGui::PopFont();
    DimText(Tr("Choisissez un fond différent pour chaque écran, ou un seul fond étendu sur l'ensemble de vos écrans."));
    ImGui::Spacing();
    if (PillButton(WithIcon(icon::kMonitor, Tr("Un fond par écran")).c_str(), !span)) {
        services_.SetLayout(LayoutMode::PerMonitor);
    }
    ImGui::SameLine();
    if (PillButton(WithIcon(icon::kSpan, Tr("Étendre sur tous les écrans")).c_str(), span)) {
        services_.SetLayout(LayoutMode::Span);
    }
    ImGui::Spacing();
    ImGui::Spacing();

    if (monitors_.empty()) {
        DimText(Tr("Aucun écran détecté."));
        return;
    }
    if (selectedMonitor_.empty() ||
        std::none_of(monitors_.begin(), monitors_.end(),
                     [&](const MonitorEntry& m) { return m.info.id == selectedMonitor_; })) {
        selectedMonitor_ = monitors_.front().info.id;
    }

    // Schema des ecrans, a l'echelle, avec le fond de chacun.
    RECT unionRect = monitors_.front().info.bounds;
    for (const auto& monitor : monitors_) {
        UnionRect(&unionRect, &unionRect, &monitor.info.bounds);
    }
    const float unionWidth = static_cast<float>(unionRect.right - unionRect.left);
    const float unionHeight = static_cast<float>(unionRect.bottom - unionRect.top);
    const float canvasWidth = ImGui::GetContentRegionAvail().x;
    const float canvasHeight = 320.0f * s;
    const float margin = 28.0f * s;
    const float scale = std::min((canvasWidth - margin * 2) / unionWidth, (canvasHeight - margin * 2) / unionHeight);
    const ImVec2 canvas = ImGui::GetCursorScreenPos();
    const ImVec2 offset(canvas.x + (canvasWidth - unionWidth * scale) * 0.5f,
                        canvas.y + (canvasHeight - unionHeight * scale) * 0.5f);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(canvas, canvas + ImVec2(canvasWidth, canvasHeight), ToU32(color::kPanel), 12 * s);

    const Library& library = services_.GetLibrary();
    for (const auto& monitor : monitors_) {
        const RECT& b = monitor.info.bounds;
        const float gap = 4.0f * s;
        const ImVec2 a(offset.x + (b.left - unionRect.left) * scale + gap, offset.y + (b.top - unionRect.top) * scale + gap);
        const ImVec2 z(offset.x + (b.right - unionRect.left) * scale - gap,
                       offset.y + (b.bottom - unionRect.top) * scale - gap);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(monitor.info.id.c_str());
        ImGui::InvisibleButton("##monitor", z - a);
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked()) {
            selectedMonitor_ = monitor.info.id;
        }
        ImGui::PopID();

        const SurfaceStatusInfo* surface = nullptr;
        for (const auto& candidate : surfaces_) {
            if (candidate.monitorId == monitor.info.id || (span && candidate.monitorId == kSpanMonitorId)) {
                surface = &candidate;
            }
        }
        ImVec2 uv0(0, 0);
        ImVec2 uv1(1, 1);
        if (span) {
            uv0 = ImVec2((b.left - unionRect.left) / unionWidth, (b.top - unionRect.top) / unionHeight);
            uv1 = ImVec2((b.right - unionRect.left) / unionWidth, (b.bottom - unionRect.top) / unionHeight);
        }
        const LibraryItem* item = surface ? library.FindBySource(surface->source) : nullptr;
        const ImTextureID texture = item ? ThumbnailFor(*item) : ImTextureID{};
        if (HasTexture(texture)) {
            drawList->AddImageRounded(texture, a, z, uv0, uv1, IM_COL32_WHITE, 8 * s);
        } else {
            drawList->AddRectFilled(a, z, ToU32(color::kFrame), 8 * s);
        }
        drawList->AddRectFilled(a, ImVec2(z.x, a.y + 36 * s), IM_COL32(0, 0, 0, 130), 8 * s, ImDrawFlags_RoundCornersTop);
        ImGui::PushFont(fonts_.heading);
        drawList->AddText(a + ImVec2(10 * s, 5 * s), IM_COL32_WHITE, std::to_string(monitor.number).c_str());
        ImGui::PopFont();
        ImGui::PushFont(fonts_.caption);
        const std::string name = Ellipsize(U8(monitor.info.friendlyName), z.x - a.x - 48 * s);
        drawList->AddText(a + ImVec2(34 * s, 10 * s), ToU32(color::kText, 0.85f), name.c_str());
        if (surface && surface->paused) {
            DrawPill(drawList, ImVec2(a.x + 10 * s, z.y - 28 * s), surface->autoPaused ? Tr("En pause (plein écran)") : Tr("En pause"),
                     ToU32(color::kWarning, 0.9f), IM_COL32(20, 16, 8, 255), 8 * s, 3 * s);
        }
        ImGui::PopFont();
        const bool selected = monitor.info.id == selectedMonitor_;
        drawList->AddRect(a, z, selected ? ToU32(color::kAccent) : ToU32(hovered ? color::kAccent2 : color::kBorder, hovered ? 0.8f : 1.0f),
                          8 * s, 0, (selected ? 3.0f : 1.5f) * s);
    }
    ImGui::SetCursorScreenPos(canvas + ImVec2(0, canvasHeight + 16 * s));
    ImGui::Dummy(ImVec2(canvasWidth, 0));

    // Details de l'ecran selectionne
    const MonitorEntry* selected = nullptr;
    for (const auto& monitor : monitors_) {
        if (monitor.info.id == selectedMonitor_) {
            selected = &monitor;
        }
    }
    if (!selected) {
        return;
    }
    const SurfaceStatusInfo* surface = nullptr;
    for (const auto& candidate : surfaces_) {
        if (candidate.monitorId == selected->info.id || (span && candidate.monitorId == kSpanMonitorId)) {
            surface = &candidate;
        }
    }
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18 * s, 16 * s));
    ImGui::BeginChild("##monitor_details", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(U8(selected->label).c_str());
    ImGui::PopFont();
    const MonitorInfo& info = selected->info;
    ImGui::TextDisabled("%d × %d px  ·  %u %s (%.0f %%)  ·  position (%ld, %ld)%s", info.Width(), info.Height(),
                        info.dpi, Tr("ppp"), info.dpi / 96.0f * 100.0f, info.bounds.left, info.bounds.top,
                        info.primary ? Tr("  ·  écran principal") : "");
    const LibraryItem* item = surface ? library.FindBySource(surface->source) : nullptr;
    const std::string current = item ? U8(item->title) : (surface ? std::string(Tr("Shader de secours")) : std::string("—"));
    ImGui::Text(Tr("Fond actuel : %s"), current.c_str());
    if (surface && surface->paused) {
        ImGui::PushStyleColor(ImGuiCol_Text, color::kWarning);
        ImGui::TextUnformatted(surface->autoPaused ? Tr("En pause : une application plein écran recouvre cet écran.")
                                                   : Tr("En pause"));
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    const std::string changeLabel = WithIcon(icon::kLibrary, span ? Tr("Changer le fond étendu") : Tr("Changer le fond de cet écran"));
    if (AccentButton(changeLabel.c_str())) {
        targetMonitor_ = span ? std::string() : selected->info.id;
        tab_ = Tab::Library;
        Toast(span ? std::string(Tr("Choisissez le fond à étendre sur tous les écrans"))
                   : TrFormat("Choisissez un fond pour l'écran {}", selected->number));
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

// --------------------------------------------------------------------------------------------- //
//  Playlist
// --------------------------------------------------------------------------------------------- //

void ControlPanelViews::DrawPlaylist() {
    const float s = scale_;
    AppConfig& config = services_.Config().Data();
    PlaylistSettings& playlist = config.playlist;
    bool changed = false;
    bool timingChanged = false;

    ImGui::BeginChild("##playlist", ImVec2(std::min(820.0f * s, ImGui::GetContentRegionAvail().x), 0));
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(Tr("Playlist"));
    ImGui::PopFont();
    DimText(Tr("Fait défiler automatiquement vos fonds d'écran préférés, sur chaque écran."));
    ImGui::Spacing();

    if (juice::Switch(Tr("Activer la rotation automatique"), &playlist.enabled)) {
        changed = timingChanged = true;
    }
    ImGui::BeginDisabled(!playlist.enabled);
    int interval = static_cast<int>(playlist.intervalMinutes);
    ImGui::SetNextItemWidth(340 * s);
    if (juice::SliderInt(Tr("Intervalle"), &interval, 1, 240, "%d min")) {
        playlist.intervalMinutes = static_cast<uint32_t>(interval);
        changed = timingChanged = true;
    }
    changed |= juice::Switch(WithIcon(icon::kShuffle, Tr("Ordre aléatoire")).c_str(), &playlist.shuffle);
    changed |= juice::Switch(Tr("Changer de fond à chaque démarrage"), &playlist.advanceOnStartup);
    changed |= juice::Switch(Tr("Transition propre à la playlist"), &playlist.customTransition);
    if (playlist.customTransition) {
        ImGui::Indent();
        changed |= DrawTransitionSettings(playlist.transition, "playlist");
        ImGui::Unindent();
    } else {
        DimText(Tr("La transition réglée dans Paramètres est utilisée."));
    }
    if (playlist.enabled) {
        const double minutes = services_.MinutesUntilPlaylistChange();
        ImGui::PushStyleColor(ImGuiCol_Text, color::kAccent2);
        ImGui::Text("%s  %s", icon::kTimer, TrFormat("Prochain changement dans {:.0f} min", std::ceil(std::max(0.0, minutes))).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndDisabled();
    ImGui::Spacing();
    if (juice::Button(WithIcon(icon::kNext, Tr("Fond suivant maintenant")).c_str())) {
        services_.NextWallpaper();
        services_.RestartPlaylistTimer();
        Toast(Tr("Fond suivant"));
    }

    ImGui::Spacing();
    ImGui::SeparatorText(Tr("Fonds inclus"));
    DimText(Tr("Aucune sélection = toute la bibliothèque est utilisée."));
    std::vector<std::string> selectedKeys;
    for (const auto& path : playlist.items) {
        selectedKeys.push_back(WallpaperSettingsKey(path));
    }
    if (ImGui::SmallButton(Tr("Tout sélectionner"))) {
        playlist.items.clear();
        for (const auto& item : services_.GetLibrary().Items()) {
            if (item.supported) {
                playlist.items.push_back(item.Ref().source);
            }
        }
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(Tr("Tout désélectionner"))) {
        playlist.items.clear();
        changed = true;
    }
    for (const auto& item : services_.GetLibrary().Items()) {
        if (!item.supported) {
            continue;
        }
        bool included = std::find(selectedKeys.begin(), selectedKeys.end(), item.id) != selectedKeys.end();
        const std::string label = U8(item.title) + "##" + item.id;
        if (juice::Switch(label.c_str(), &included)) {
            if (included) {
                playlist.items.push_back(item.Ref().source);
            } else {
                std::erase_if(playlist.items,
                              [&](const std::filesystem::path& path) { return WallpaperSettingsKey(path) == item.id; });
            }
            changed = true;
        }
    }
    ImGui::EndChild();

    if (changed) {
        services_.Config().MarkDirty();
    }
    if (timingChanged) {
        services_.RestartPlaylistTimer();
    }
}

// --------------------------------------------------------------------------------------------- //
//  Raccourcis clavier
// --------------------------------------------------------------------------------------------- //

bool ControlPanelViews::OnKeyDown(unsigned int virtualKey) {
    if (capturingHotkey_ < 0) {
        return false;
    }
    switch (virtualKey) {
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU:
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
    case VK_LWIN: case VK_RWIN:
        return true;  // on attend la touche principale
    default:
        break;
    }
    HotkeySettings& hotkeys = services_.Config().Data().hotkeys;
    const size_t action = static_cast<size_t>(capturingHotkey_);
    if (virtualKey == VK_ESCAPE) {
        capturingHotkey_ = -1;
        services_.SuspendHotkeys(false);
        return true;
    }
    if (virtualKey == VK_BACK) {
        hotkeys.keys[action] = Hotkey{};
    } else {
        Hotkey hotkey;
        hotkey.key = virtualKey;
        if (GetKeyState(VK_CONTROL) < 0) hotkey.modifiers |= MOD_CONTROL;
        if (GetKeyState(VK_MENU) < 0) hotkey.modifiers |= MOD_ALT;
        if (GetKeyState(VK_SHIFT) < 0) hotkey.modifiers |= MOD_SHIFT;
        if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) hotkey.modifiers |= MOD_WIN;
        // Sans modificateur, seules les touches qui ne servent pas a taper du texte sont acceptees.
        const bool standalone = (virtualKey >= VK_F13 && virtualKey <= VK_F24) || virtualKey == VK_PAUSE ||
                                (virtualKey >= VK_VOLUME_MUTE && virtualKey <= VK_MEDIA_PLAY_PAUSE);
        if (hotkey.modifiers == 0 && !standalone) {
            Toast(Tr("Ajoutez Ctrl, Alt, Maj ou Win à la combinaison"));
            return true;
        }
        hotkeys.keys[action] = hotkey;
    }
    capturingHotkey_ = -1;
    services_.ApplyHotkeys();  // reenregistre tout (fin de la suspension)
    return true;
}

void ControlPanelViews::DrawHotkeys() {
    const float s = scale_;
    HotkeySettings& hotkeys = services_.Config().Data().hotkeys;
    static constexpr const char* kNames[kHotkeyActionCount] = {"Fond suivant", "Fond précédent", "Pause / reprise",
                                                               "Muet", "Afficher / masquer la fenêtre"};
    if (juice::Switch(Tr("Raccourcis clavier globaux"), &hotkeys.enabled)) {
        services_.ApplyHotkeys();
    }
    ImGui::BeginDisabled(!hotkeys.enabled);
    for (size_t i = 0; i < kHotkeyActionCount; ++i) {
        ImGui::PushID(static_cast<int>(i));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(Tr(kNames[i]));
        ImGui::SameLine(250 * s);
        const bool capturing = capturingHotkey_ == static_cast<int>(i);
        const std::string label = capturing ? std::string(Tr("Appuyez sur une combinaison…"))
                                            : FormatHotkey(hotkeys.keys[i], true);
        if (capturing) {
            ImGui::PushStyleColor(ImGuiCol_Button, ToU32(color::kAccent, 0.45f));
        }
        if (juice::Button(label.c_str(), ImVec2(290 * s, 0))) {
            if (capturingHotkey_ < 0) {
                capturingHotkey_ = static_cast<int>(i);
                services_.SuspendHotkeys(true);  // sinon la combinaison deja prise n'arriverait jamais ici
            }
        }
        if (capturing) {
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(Tr("Effacer")) && !hotkeys.keys[i].Empty()) {
            hotkeys.keys[i] = Hotkey{};
            services_.ApplyHotkeys();
        }
        // Etat : doublon interne, combinaison prise par une autre application, actif.
        ImGui::SameLine();
        std::string duplicateOf;
        for (size_t j = 0; j < kHotkeyActionCount; ++j) {
            if (j != i && !hotkeys.keys[i].Empty() && hotkeys.keys[j] == hotkeys.keys[i]) {
                duplicateOf = Tr(kNames[j]);
            }
        }
        if (!capturing && !duplicateOf.empty()) {
            ImGui::TextColored(color::kWarning, "%s  même raccourci que « %s »", icon::kWarning, duplicateOf.c_str());
        } else if (!capturing && services_.HotkeyState(static_cast<HotkeyAction>(i)) == HotkeyStatus::Conflict) {
            ImGui::TextColored(color::kWarning, "%s  déjà utilisé par une autre application", icon::kWarning);
        } else if (!capturing && services_.HotkeyState(static_cast<HotkeyAction>(i)) == HotkeyStatus::Registered) {
            ImGui::TextDisabled("%s", icon::kCheck);
        }
        ImGui::PopID();
    }
    if (ImGui::SmallButton(Tr("Raccourcis par défaut"))) {
        hotkeys.keys = HotkeySettings::DefaultHotkeys();
        services_.ApplyHotkeys();
    }
    ImGui::EndDisabled();
    DimText(capturingHotkey_ >= 0 ? Tr("Échap : annuler · Retour arrière : aucun raccourci")
                                  : Tr("Cliquez sur un raccourci pour le modifier. Ils fonctionnent même fenêtre fermée."));
}

// --------------------------------------------------------------------------------------------- //
//  Automatisation : planification et profils
// --------------------------------------------------------------------------------------------- //

bool ControlPanelViews::WallpaperCombo(const char* id, WallpaperRef& ref) {
    const std::string key = ref.Empty() ? std::string() : WallpaperSettingsKey(ref.source);
    std::string preview = ref.Empty() ? Tr("Aucun") : U8(ref.source.filename().wstring());
    for (const auto& item : services_.GetLibrary().Items()) {
        if (item.id == key) {
            preview = U8(item.title);
        }
    }
    bool changed = false;
    ImGui::SetNextItemWidth(300 * scale_);
    if (ImGui::BeginCombo(id, preview.c_str())) {
        if (ImGui::Selectable(Tr("Aucun"), ref.Empty())) {
            ref = WallpaperRef{};
            changed = true;
        }
        for (const auto& item : services_.GetLibrary().Items()) {
            if (!item.supported) {
                continue;
            }
            const std::string label = U8(item.title) + "##" + item.id;
            if (ImGui::Selectable(label.c_str(), item.id == key)) {
                ref = item.Ref();
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

void ControlPanelViews::DrawAutomation() {
    ImGui::BeginChild("##automation", ImVec2(std::min(880.0f * scale_, ImGui::GetContentRegionAvail().x), 0));
    DrawSchedule();
    ImGui::Spacing();
    ImGui::Spacing();
    DrawProfiles();
    ImGui::EndChild();
}

void ControlPanelViews::DrawSchedule() {
    const float s = scale_;
    ScheduleSettings& schedule = services_.Config().Data().schedule;
    bool changed = false;
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(Tr("Planification"));
    ImGui::PopFont();
    DimText(Tr("Change de fond selon l'heure, le soleil ou le thème de Windows (prioritaire sur la playlist)."));
    ImGui::Spacing();
    changed |= juice::Switch(Tr("Activer la planification"), &schedule.enabled);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", U8(services_.ScheduleStatus()).c_str());
    ImGui::BeginDisabled(!schedule.enabled);
    int mode = static_cast<int>(schedule.mode);
    changed |= ImGui::RadioButton(Tr("Plages horaires"), &mode, 0);
    ImGui::SameLine();
    changed |= ImGui::RadioButton(Tr("Lever et coucher du soleil"), &mode, 1);
    ImGui::SameLine();
    changed |= ImGui::RadioButton(Tr("Thème clair / sombre de Windows"), &mode, 2);
    schedule.mode = static_cast<ScheduleMode>(mode);
    ImGui::Spacing();

    switch (schedule.mode) {
    case ScheduleMode::TimeSlots: {
        int removed = -1;
        for (size_t i = 0; i < schedule.slots.size(); ++i) {
            TimeSlot& slot = schedule.slots[i];
            ImGui::PushID(static_cast<int>(i));
            // Pas de 15 minutes ; la fin peut valoir 24:00.
            int start = static_cast<int>(slot.startMinutes / 15);
            int end = static_cast<int>(slot.endMinutes / 15);
            ImGui::SetNextItemWidth(120 * s);
            if (juice::SliderInt("##start", &start, 0, 95, FormatMinutes(start * 15.0).c_str())) {
                slot.startMinutes = static_cast<uint32_t>(start * 15);
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            ImGui::SameLine();
            ImGui::TextUnformatted("→");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120 * s);
            if (juice::SliderInt("##end", &end, 0, 96, FormatMinutes(end * 15.0).c_str())) {
                slot.endMinutes = static_cast<uint32_t>(end * 15);
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            ImGui::SameLine();
            changed |= WallpaperCombo("##slot_wallpaper", slot.wallpaper);
            ImGui::SameLine();
            if (ImGui::SmallButton(icon::kDelete)) {
                removed = static_cast<int>(i);
            }
            ImGui::PopID();
        }
        if (removed >= 0) {
            schedule.slots.erase(schedule.slots.begin() + removed);
            changed = true;
        }
        if (juice::Button(WithIcon(icon::kAdd, Tr("Ajouter une plage")).c_str())) {
            TimeSlot slot;
            if (!schedule.slots.empty()) {
                slot.startMinutes = schedule.slots.back().endMinutes % 1440;
                slot.endMinutes = (slot.startMinutes + 12 * 60) % 1440;
            }
            schedule.slots.push_back(slot);
            changed = true;
        }
        DimText(Tr("Une plage dont la fin précède le début passe minuit (ex. 22:00 → 06:00). Hors de toute plage, "
                "le fond reste celui choisi."));
        break;
    }
    case ScheduleMode::Sun:
        ImGui::SetNextItemWidth(160 * s);
        ImGui::InputDouble(Tr("Latitude"), &schedule.latitude, 0.0, 0.0, "%.4f");
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160 * s);
        ImGui::InputDouble(Tr("Longitude"), &schedule.longitude, 0.0, 0.0, "%.4f");
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        DimText(Tr("En degrés décimaux, nord et est positifs (ex. Paris 48.8566 / 2.3522). Calcul local (NOAA), "
                "aucune géolocalisation."));
        ImGui::SetNextItemWidth(200 * s);
        juice::SliderInt(Tr("Décalage du lever"), &schedule.sunriseOffsetMinutes, -120, 120, "%d min");
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::SetNextItemWidth(200 * s);
        juice::SliderInt(Tr("Décalage du coucher"), &schedule.sunsetOffsetMinutes, -120, 120, "%d min");
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(Tr("Fond de jour"));
        ImGui::SameLine(150 * s);
        changed |= WallpaperCombo("##day", schedule.dayWallpaper);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(Tr("Fond de nuit"));
        ImGui::SameLine(150 * s);
        changed |= WallpaperCombo("##night", schedule.nightWallpaper);
        break;
    case ScheduleMode::Theme:
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(Tr("Thème clair"));
        ImGui::SameLine(150 * s);
        changed |= WallpaperCombo("##light", schedule.lightWallpaper);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(Tr("Thème sombre"));
        ImGui::SameLine(150 * s);
        changed |= WallpaperCombo("##dark", schedule.darkWallpaper);
        DimText(Tr("Suit Paramètres Windows › Personnalisation › Couleurs › Mode des applications, en direct."));
        break;
    }
    ImGui::EndDisabled();
    if (changed) {
        services_.RefreshAutomation();
    }
}

void ControlPanelViews::DrawProfiles() {
    const float s = scale_;
    ProfileSettings& settings = services_.Config().Data().profiles;
    bool changed = false;
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(Tr("Profils"));
    ImGui::PopFont();
    DimText(Tr("Un profil regroupe images par seconde, qualité, règles de pause et volume."));
    ImGui::Spacing();

    const auto profileCombo = [&](const char* id, std::string& name, const char* none) {
        bool picked = false;
        ImGui::SetNextItemWidth(220 * s);
        if (ImGui::BeginCombo(id, name.empty() ? none : name.c_str())) {
            if (ImGui::Selectable(none, name.empty())) {
                name.clear();
                picked = true;
            }
            for (const auto& profile : settings.profiles) {
                if (ImGui::Selectable(profile.name.c_str(), profile.name == name)) {
                    name = profile.name;
                    picked = true;
                }
            }
            ImGui::EndCombo();
        }
        return picked;
    };

    changed |= profileCombo(Tr("Profil choisi##active_profile"), settings.active, Tr("Aucun (réglages de base)"));
    const std::string& applied = services_.Effective().profile;
    ImGui::SameLine();
    ImGui::TextDisabled(Tr("Appliqué : %s"), applied.empty() ? Tr("aucun") : applied.c_str());
    changed |= profileCombo(Tr("Sur batterie##battery_profile"), settings.batteryProfile, Tr("Aucun"));

    ImGui::Spacing();
    changed |= juice::Switch(Tr("Bascule automatique selon l'application au premier plan"), &settings.autoSwitch);
    ImGui::BeginDisabled(!settings.autoSwitch);
    int removedRule = -1;
    for (size_t i = 0; i < settings.rules.size(); ++i) {
        ProfileRule& rule = settings.rules[i];
        ImGui::PushID(static_cast<int>(i) + 1000);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", rule.executable.c_str());
        ImGui::SameLine(260 * s);
        ImGui::TextDisabled("→");
        ImGui::SameLine();
        changed |= profileCombo("##rule_profile", rule.profile, Tr("Aucun"));
        ImGui::SameLine();
        if (ImGui::SmallButton(icon::kDelete)) {
            removedRule = static_cast<int>(i);
        }
        ImGui::PopID();
    }
    if (removedRule >= 0) {
        settings.rules.erase(settings.rules.begin() + removedRule);
        changed = true;
    }
    ImGui::SetNextItemWidth(220 * s);
    ImGui::InputTextWithHint("##rule_exe", Tr("jeu.exe"), ruleExecutable_, sizeof(ruleExecutable_));
    ImGui::SameLine();
    if (juice::Button(WithIcon(icon::kAdd, Tr("Ajouter")).c_str()) && ruleExecutable_[0] != '\0') {
        settings.rules.push_back(ProfileRule{ruleExecutable_, settings.profiles.empty() ? "" : settings.profiles.front().name});
        ruleExecutable_[0] = '\0';
        changed = true;
    }
    ImGui::SameLine();
    if (juice::Button(WithIcon(icon::kFolderOpen, Tr("Choisir un .exe…")).c_str())) {
        if (const auto exe = PickExecutable(owner_)) {
            settings.rules.push_back(
                ProfileRule{U8(exe->filename().wstring()), settings.profiles.empty() ? "" : settings.profiles.front().name});
            changed = true;
        }
    }
    ImGui::EndDisabled();
    DimText(Tr("Priorité : application au premier plan, puis batterie, puis profil choisi. Bascule après ~1 s."));

    ImGui::Spacing();
    int removedProfile = -1;
    for (size_t i = 0; i < settings.profiles.size(); ++i) {
        Profile& profile = settings.profiles[i];
        ImGui::PushID(static_cast<int>(i) + 2000);
        const std::string header = profile.name + "###profile";
        if (ImGui::CollapsingHeader(header.c_str())) {
            ImGui::Indent();
            char name[64] = {};
            profile.name.copy(name, sizeof(name) - 1);
            ImGui::SetNextItemWidth(220 * s);
            if (ImGui::InputText(Tr("Nom"), name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue) && name[0] != '\0') {
                const std::string oldName = profile.name;
                profile.name = name;
                // Les references au profil suivent le renommage.
                for (auto& rule : settings.rules) {
                    if (rule.profile == oldName) rule.profile = profile.name;
                }
                if (settings.active == oldName) settings.active = profile.name;
                if (settings.batteryProfile == oldName) settings.batteryProfile = profile.name;
                changed = true;
            }
            int fps = static_cast<int>(profile.fpsLimit);
            ImGui::SetNextItemWidth(220 * s);
            if (juice::SliderInt(Tr("Images par seconde"), &fps, 5, 144)) {
                profile.fpsLimit = static_cast<uint32_t>(fps);
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            float quality = profile.renderScale * 100.0f;
            ImGui::SetNextItemWidth(220 * s);
            if (juice::SliderFloat(Tr("Qualité de rendu"), &quality, 25.0f, 100.0f, "%.0f %%")) {
                profile.renderScale = quality / 100.0f;
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            changed |= juice::Switch(Tr("Pause en plein écran"), &profile.pauseOnFullscreen);
            ImGui::SameLine();
            changed |= juice::Switch(Tr("Pause si fenêtre maximisée"), &profile.pauseOnMaximized);
            ImGui::SameLine();
            changed |= juice::Switch(Tr("Pause sur batterie"), &profile.pauseOnBattery);
            float volume = profile.volume * 100.0f;
            ImGui::SetNextItemWidth(220 * s);
            if (juice::SliderFloat(Tr("Volume"), &volume, 0.0f, 100.0f, "%.0f %%")) {
                profile.volume = volume / 100.0f;
            }
            changed |= ImGui::IsItemDeactivatedAfterEdit();
            ImGui::SameLine();
            changed |= juice::Switch(Tr("Muet"), &profile.muted);
            if (ImGui::SmallButton(WithIcon(icon::kDelete, Tr("Supprimer ce profil")).c_str())) {
                removedProfile = static_cast<int>(i);
            }
            ImGui::Unindent();
        }
        ImGui::PopID();
    }
    if (removedProfile >= 0) {
        settings.profiles.erase(settings.profiles.begin() + removedProfile);
        changed = true;
    }
    if (juice::Button(WithIcon(icon::kAdd, Tr("Nouveau profil")).c_str())) {
        Profile profile;
        for (int n = 1;; ++n) {
            profile.name = TrFormat("Profil {}", n);
            if (!FindProfile(settings, profile.name)) {
                break;
            }
        }
        settings.profiles.push_back(profile);
        changed = true;
    }
    ImGui::SameLine();
    if (juice::Button(WithIcon(icon::kReset, Tr("Restaurer Gaming, Travail, Batterie")).c_str())) {
        for (const auto& builtin : ProfileSettings::DefaultProfiles()) {
            if (const auto it = std::find_if(settings.profiles.begin(), settings.profiles.end(),
                                             [&](const Profile& p) { return p.name == builtin.name; });
                it != settings.profiles.end()) {
                *it = builtin;
            } else {
                settings.profiles.push_back(builtin);
            }
        }
        changed = true;
    }
    if (changed) {
        services_.RefreshAutomation();
    }
}

// --------------------------------------------------------------------------------------------- //
//  Parametres
// --------------------------------------------------------------------------------------------- //

bool ControlPanelViews::DrawTransitionSettings(TransitionSettings& transition, const char* id) {
    static constexpr const char* kNames[kTransitionTypeCount] = {"Fondu", "Dissolve", "Balayage", "Zoom et fondu",
                                                                 "Aléatoire"};
    const float s = scale_;
    bool changed = false;
    int type = static_cast<int>(transition.type);
    ImGui::SetNextItemWidth(200 * s);
    const char* typeItems[kTransitionTypeCount];
    for (int i = 0; i < kTransitionTypeCount; ++i) {
        typeItems[i] = Tr(kNames[i]);
    }
    if (ImGui::Combo(TrFormat("Effet##transition_type_{}", id).c_str(), &type, typeItems, kTransitionTypeCount)) {
        transition.type = static_cast<TransitionType>(std::clamp(type, 0, kTransitionTypeCount - 1));
        changed = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220 * s);
    const char* format = transition.seconds <= 0.0f ? Tr("Coupe nette") : "%.1f s";
    if (juice::SliderFloat(TrFormat("Durée##transition_seconds_{}", id).c_str(), &transition.seconds, 0.0f, 3.0f,
                           format)) {
        transition.seconds = std::clamp(std::round(transition.seconds * 10.0f) / 10.0f, 0.0f, 3.0f);
        changed = true;
    }
    return changed;
}

// --------------------------------------------------------------------------------------------- //
//  Ecran de verrouillage
// --------------------------------------------------------------------------------------------- //

const LoadedTexture& ControlPanelViews::CachedImage(const std::filesystem::path& file, uint32_t maxDimension) {
    std::error_code ec;
    const auto stamp = std::filesystem::last_write_time(file, ec);
    const std::wstring key = ToLower(file.lexically_normal().wstring()) + L"|" +
                             std::to_wstring(ec ? 0 : stamp.time_since_epoch().count()) + L"|" + std::to_wstring(maxDimension);
    if (const auto it = imageCache_.find(key); it != imageCache_.end()) {
        return it->second;
    }
    // Petit cache : les anciennes images sont rendues a la fin de l'image en cours (jamais pendant le dessin).
    if (imageCache_.size() >= 6) {
        for (auto& [name, texture] : imageCache_) {
            retiredImages_.push_back(std::move(texture));
        }
        imageCache_.clear();
    }
    return imageCache_[key] = LoadTextureFromFile(services_.Device().Device(), file, maxDimension);
}

void ControlPanelViews::DrawLockScreen() {
    const float s = scale_;
    AppConfig& config = services_.Config().Data();
    const LockScreenSettings& lock = config.lockScreen;
    const LockScreenStatus status = services_.LockScreenState();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float contentWidth = std::min(980.0f * s, ImGui::GetContentRegionAvail().x);

    ImGui::BeginChild("##lock_page", ImVec2(contentWidth, 0));
    DimText(Tr("Windows n'affiche que des images fixes sur l'écran de verrouillage : aucune application ne peut y "
               "animer quoi que ce soit. WallEnginePaper peut y placer une image de votre choix, ou une capture du fond "
               "animé du bureau, mise à jour à chaque changement."));
    ImGui::Dummy(ImVec2(0, 10 * s));

    // Trois choix en grandes cartes : le mode actif est surligne par un cadre qui glisse.
    struct ModeCard {
        LockScreenMode mode;
        const char* glyph;
        const char* title;
        const char* text;
    };
    static constexpr ModeCard kModes[] = {
        {LockScreenMode::Off, icon::kLock, "Ne rien changer", "Windows garde son image (ou « Windows à la une »)."},
        {LockScreenMode::Image, icon::kPicture, "Une image de mon choix", "Une photo, ou un fond de la bibliothèque figé."},
        {LockScreenMode::Follow, icon::kRefresh, "Suivre le fond du bureau", "Capture du fond de l'écran principal, à chaque changement."},
    };
    const float gap = 14.0f * s;
    const float cardWidth = (contentWidth - gap * 2) / 3.0f;
    const float cardHeight = 96.0f * s;
    const ImVec2 row = ImGui::GetCursorScreenPos();
    int activeIndex = 0;
    for (int i = 0; i < 3; ++i) {
        if (kModes[i].mode == lock.mode) activeIndex = i;
    }
    const float frameX = juice::Spring(ImGui::GetID("##lock_mode_frame"), static_cast<float>(activeIndex) * (cardWidth + gap), 300.0f, 24.0f);
    for (int i = 0; i < 3; ++i) {
        const ModeCard& card = kModes[i];
        const ImVec2 p0(row.x + static_cast<float>(i) * (cardWidth + gap), row.y);
        const ImVec2 p1 = p0 + ImVec2(cardWidth, cardHeight);
        ImGui::SetCursorScreenPos(p0);
        ImGui::PushID(i);
        const bool clicked = ImGui::InvisibleButton("##mode", ImVec2(cardWidth, cardHeight));
        const bool hovered = ImGui::IsItemHovered();
        const float hover = juice::Smooth(ImGui::GetItemID(), hovered ? 1.0f : 0.0f, 16.0f);
        const bool active = i == activeIndex;
        const ImVec2 lift(0, -3.0f * s * hover);
        drawList->AddRectFilled(p0 + lift, p1 + lift, ToU32(active ? color::kPanelRaised : color::kPanel), 14 * s);
        drawList->AddRect(p0 + lift, p1 + lift, ToU32(color::kBorder, 0.4f + 0.6f * hover), 14 * s, 0, 1.0f * s);
        ImGui::PushFont(fonts_.heading);
        drawList->AddText(p0 + lift + ImVec2(18 * s, 16 * s), ToU32(active ? color::kAccentHover : color::kTextDim), card.glyph);
        drawList->AddText(p0 + lift + ImVec2(50 * s, 14 * s), ToU32(color::kText), Tr(card.title));
        ImGui::PopFont();
        ImGui::PushFont(fonts_.caption);
        drawList->AddText(nullptr, 0.0f, p0 + lift + ImVec2(18 * s, 52 * s), ToU32(color::kTextDim), Tr(card.text), nullptr,
                          cardWidth - 36 * s);
        ImGui::PopFont();
        if (clicked && !active) {
            services_.SetLockScreenMode(card.mode);
            juice::Play(juice::Sound::Toggle);
            juice::Burst(ImGui::GetIO().MousePos, juice::BurstKind::Sparks, 10);
            if (card.mode == LockScreenMode::Image && lock.image.empty()) {
                Toast(Tr("Choisissez maintenant une image ci-dessous."));
            } else if (card.mode == LockScreenMode::Follow) {
                Toast(Tr("L'écran de verrouillage suivra le fond du bureau."), ToastKind::Success);
            }
        }
        ImGui::PopID();
    }
    const ImVec2 f0(row.x + frameX, row.y - 3.0f * s);
    drawList->AddRect(f0 - ImVec2(2 * s, 2 * s), f0 + ImVec2(cardWidth + 2 * s, cardHeight + 2 * s), ToU32(color::kAccent), 15 * s, 0, 2.5f * s);
    ImGui::SetCursorScreenPos(ImVec2(row.x, row.y + cardHeight + 18 * s));

    // Apercu : derniere image posee (ou l'image choisie), avec etat de l'envoi.
    const float previewWidth = std::min(420.0f * s, contentWidth * 0.45f);
    const float previewHeight = std::floor(previewWidth * 9.0f / 16.0f);
    std::filesystem::path shown = status.lastImage;
    if (shown.empty() && lock.mode == LockScreenMode::Image) {
        shown = lock.image;
    }
    const ImVec2 q0 = ImGui::GetCursorScreenPos();
    const ImVec2 q1 = q0 + ImVec2(previewWidth, previewHeight);
    std::error_code ec;
    const LoadedTexture* image = !shown.empty() && std::filesystem::exists(shown, ec) ? &CachedImage(shown, 640) : nullptr;
    if (image && *image) {
        // Recadrage « remplir » comme Windows.
        const float sourceRatio = static_cast<float>(image->width) / static_cast<float>(std::max(1u, image->height));
        const float targetRatio = previewWidth / previewHeight;
        ImVec2 uv0(0, 0);
        ImVec2 uv1(1, 1);
        if (sourceRatio > targetRatio) {
            const float k = targetRatio / sourceRatio;
            uv0.x = 0.5f - k * 0.5f;
            uv1.x = 0.5f + k * 0.5f;
        } else {
            const float k = sourceRatio / targetRatio;
            uv0.y = 0.5f - k * 0.5f;
            uv1.y = 0.5f + k * 0.5f;
        }
        drawList->AddImageRounded(ToTextureId(image->view.Get()), q0, q1, uv0, uv1, IM_COL32_WHITE, 12 * s);
        // Heure factice facon ecran de verrouillage, pour se projeter.
        ImGui::PushFont(fonts_.display);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        const std::string clock = std::format("{:02}:{:02}", now.wHour, now.wMinute);
        const ImVec2 clockSize = ImGui::CalcTextSize(clock.c_str());
        drawList->AddText(ImVec2((q0.x + q1.x - clockSize.x) * 0.5f + 1, q0.y + previewHeight * 0.18f + 1), IM_COL32(0, 0, 0, 90), clock.c_str());
        drawList->AddText(ImVec2((q0.x + q1.x - clockSize.x) * 0.5f, q0.y + previewHeight * 0.18f), IM_COL32(255, 255, 255, 235), clock.c_str());
        ImGui::PopFont();
    } else {
        drawList->AddRectFilled(q0, q1, ToU32(color::kFrame), 12 * s);
        const char* empty = Tr("Aucune image envoyée pour l'instant");
        const ImVec2 size = ImGui::CalcTextSize(empty);
        drawList->AddText((q0 + q1 - size) * 0.5f, ToU32(color::kTextDim), empty);
    }
    if (status.busy) {
        // Anneau de chargement.
        drawList->AddRectFilled(q0, q1, IM_COL32(0, 0, 0, 110), 12 * s);
        const ImVec2 center = (q0 + q1) * 0.5f;
        const float a = static_cast<float>(juice::Time()) * 5.0f;
        drawList->PathArcTo(center, 20 * s, a, a + 4.2f, 32);
        drawList->PathStroke(ToU32(color::kAccentHover), 0, 3.5f * s);
    }
    drawList->AddRect(q0, q1, ToU32(color::kBorder), 12 * s, 0, 1.0f * s);
    ImGui::Dummy(ImVec2(previewWidth, previewHeight));

    // Colonne de droite : actions selon le mode.
    ImGui::SameLine(0, 24 * s);
    ImGui::BeginGroup();
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(status.busy ? Tr("Envoi en cours…") : Tr("Actions"));
    ImGui::PopFont();
    ImGui::Spacing();
    if (lock.mode == LockScreenMode::Image || lock.mode == LockScreenMode::Off) {
        if (juice::PrimaryButton(WithIcon(icon::kPicture, Tr("Choisir une image…")).c_str(), ImVec2(300 * s, 38 * s))) {
            if (const auto file = PickImageFile(owner_)) {
                services_.SetLockScreenImage(*file);
                Celebrate(ImGui::GetIO().MousePos);
                Toast(Tr("Image envoyée à l'écran de verrouillage"), ToastKind::Success);
            }
        }
        const LibraryItem* selected = SelectedItem();
        ImGui::BeginDisabled(!selected);
        const std::string useLabel = selected ? TrFormat("Utiliser « {} »", Ellipsize(U8(selected->title), 200 * s))
                                              : std::string(Tr("Utiliser le fond sélectionné"));
        if (juice::Button((WithIcon(icon::kLibrary, useLabel.c_str()) + "##use_selected").c_str(), ImVec2(300 * s, 0))) {
            std::wstring error;
            if (services_.UseOnLockScreen(*selected, error)) {
                Celebrate(ImGui::GetIO().MousePos);
                Toast(Tr("Image envoyée à l'écran de verrouillage"), ToastKind::Success);
            } else {
                Toast(Tr("Écran de verrouillage : ") + U8(error), ToastKind::Error);
            }
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", Tr("Le fond sélectionné dans la Bibliothèque : une image est utilisée telle quelle, un "
                                       "fond animé est capturé sur l'écran qui l'affiche."));
    } else {
        DimText(Tr("Le fond de l'écran principal est capturé 3 secondes après chaque changement (fin de la transition), "
                   "puis envoyé à Windows. Une image fixe est envoyée telle quelle, en pleine qualité."));
    }
    ImGui::Spacing();
    ImGui::BeginDisabled(!status.canRestore || status.busy);
    if (juice::Button(WithIcon(icon::kUndo, Tr("Rétablir l'image d'origine")).c_str(), ImVec2(300 * s, 0))) {
        services_.RestoreLockScreen();
        Toast(Tr("Image d'origine rétablie"), ToastKind::Success);
    }
    ImGui::EndDisabled();
    if (juice::Button(WithIcon(icon::kOpenNew, Tr("Réglages Windows de l'écran de verrouillage")).c_str(), ImVec2(300 * s, 0))) {
        services_.OpenUrl(L"ms-settings:lockscreen");
    }
    ImGui::SetItemTooltip("%s", Tr("Pour réactiver « Windows à la une » ou le diaporama"));
    ImGui::Spacing();
    if (!status.lastError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, color::kWarning);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 320 * s);
        ImGui::TextWrapped("%s  %s", icon::kWarning, U8(status.lastError).c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    } else if (!status.lastImage.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, color::kSuccess);
        ImGui::TextUnformatted(WithIcon(icon::kCheck, Tr("Écran de verrouillage à jour")).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndGroup();

    ImGui::Dummy(ImVec2(0, 14 * s));
    DimText(Tr("Choisir une image remplace « Windows à la une » et le diaporama. La première fois, l'image de Windows est "
               "copiée pour pouvoir la rétablir. Aucun droit administrateur n'est nécessaire."));
    ImGui::EndChild();
}

void ControlPanelViews::DrawSettings() {
    const float s = scale_;
    AppConfig& config = services_.Config().Data();
    bool dirty = false;
    // Categories : une barre de pastilles, la pastille active est soulignee par un trait qui glisse.
    struct Category {
        const char* glyph;
        const char* label;
    };
    static constexpr Category kCategories[] = {
        {icon::kSettings, "Général"}, {icon::kMonitor, "Affichage"}, {icon::kVolume, "Audio"},
        {icon::kKeyboard, "Raccourcis"}, {icon::kPower, "Économie d'énergie"}, {icon::kLibrary, "Bibliothèque"},
        {icon::kInfo, "À propos"},
    };
    const float pageWidth = std::min(900.0f * s, ImGui::GetContentRegionAvail().x);
    {
        ImDrawList* bar = ImGui::GetWindowDrawList();
        float underlineX = 0.0f;
        float underlineW = 0.0f;
        const ImVec2 barOrigin = ImGui::GetCursorScreenPos();
        for (int i = 0; i < static_cast<int>(std::size(kCategories)); ++i) {
            if (i > 0) {
                ImGui::SameLine(0, 6 * s);
            }
            const std::string label = WithIcon(kCategories[i].glyph, Tr(kCategories[i].label)) + "##cat" + std::to_string(i);
            const bool active = settingsPage_ == i;
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color::kFrameHover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, color::kFrame);
            ImGui::PushStyleColor(ImGuiCol_Text, active ? color::kText : color::kTextDim);
            if (juice::Button(label.c_str())) {
                if (settingsPage_ != i) {
                    settingsPage_ = i;
                    tabChangedAt_ = juice::Time();  // meme transition qu'un changement d'onglet
                }
            }
            ImGui::PopStyleColor(4);
            if (active) {
                underlineX = ImGui::GetItemRectMin().x - barOrigin.x;
                underlineW = ImGui::GetItemRectSize().x;
            }
        }
        const float x = juice::Spring(ImGui::GetID("##cat_x"), underlineX, 320.0f, 26.0f);
        const float w = juice::Spring(ImGui::GetID("##cat_w"), underlineW, 320.0f, 26.0f);
        const float y = ImGui::GetItemRectMax().y + 3 * s;
        bar->AddRectFilled(ImVec2(barOrigin.x + x + 8 * s, y), ImVec2(barOrigin.x + x + w - 8 * s, y + 3 * s), ToU32(color::kAccent), 2 * s);
        ImGui::Dummy(ImVec2(0, 14 * s));
    }

    // Chaque section est une carte arrondie ; ouvrir une section ferme la precedente.
    bool cardOpen = false;
    const auto endCard = [&] {
        if (cardOpen) {
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(0, 12 * s));
            cardOpen = false;
        }
    };
    const auto section = [&](const char* glyph, const char* title) {
        endCard();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14 * s);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20 * s, 16 * s));
        ImGui::BeginChild(title, ImVec2(pageWidth - 16 * s, 0),
                          ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
        cardOpen = true;
        ImGui::PushFont(fonts_.heading);
        ImGui::PushStyleColor(ImGuiCol_Text, color::kAccentHover);
        ImGui::TextUnformatted(glyph);
        ImGui::PopStyleColor();
        ImGui::SameLine(0, 10 * s);
        ImGui::TextUnformatted(title);
        ImGui::PopFont();
        ImGui::Spacing();
    };
    const int page = settingsPage_;

    ImGui::BeginChild("##settings", ImVec2(pageWidth, 0));

    if (page == 0) {
    section(icon::kGlobe, Tr("Langue"));
    {
        static constexpr const char* kCodes[] = {"auto", "fr", "en"};
        const std::string automatic = std::string(Tr("Langue de Windows")) +
                                      (i18n::SystemLanguage() == Language::French ? " (Français)" : " (English)");
        const char* items[] = {automatic.c_str(), "Français", "English"};
        int current = config.language == "fr" ? 1 : (config.language == "en" ? 2 : 0);
        ImGui::SetNextItemWidth(260 * s);
        if (ImGui::Combo("##language", &current, items, 3)) {
            services_.SetLanguage(kCodes[current]);
        }
    }

    section(icon::kBolt, Tr("Interface"));
    {
        bool animations = config.ui.animations;
        if (juice::Switch(Tr("Animations (survol, rebonds, transitions de page)"), &animations)) {
            config.ui.animations = animations;
            dirty = true;
        }
        ImGui::BeginDisabled(!config.ui.animations);
        bool particles = config.ui.particles;
        if (juice::Switch(Tr("Particules (confettis, étincelles, cœurs)"), &particles)) {
            config.ui.particles = particles;
            dirty = true;
            if (particles) {
                juice::Burst(ImGui::GetIO().MousePos, juice::BurstKind::Confetti, 30);
            }
        }
        ImGui::EndDisabled();
        bool sounds = config.ui.sounds;
        if (juice::Switch(Tr("Sons de l'interface"), &sounds)) {
            config.ui.sounds = sounds;
            dirty = true;
        }
        ImGui::BeginDisabled(!config.ui.sounds);
        float uiVolume = config.ui.soundVolume * 100.0f;
        ImGui::SetNextItemWidth(260 * s);
        if (juice::SliderFloat(Tr("Volume des sons##ui_volume"), &uiVolume, 0.0f, 100.0f, "%.0f %%")) {
            config.ui.soundVolume = uiVolume / 100.0f;
            dirty = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            juice::Play(juice::Sound::Success);
        }
        ImGui::SameLine();
        if (juice::Button(WithIcon(icon::kPlay, Tr("Essayer")).c_str())) {
            juice::Play(juice::Sound::Apply);
            juice::Burst(ImGui::GetIO().MousePos, juice::BurstKind::Confetti, 24);
        }
        ImGui::EndDisabled();
        DimText(Tr("Les animations s'arrêtent aussi en mode « animations réduites » (Accessibilité). Les sons sont "
                   "générés par l'application, sans aucun fichier."));
    }
    }

    if (page == 1) {
    section(icon::kSpeed, Tr("Performances"));
    ImGui::TextUnformatted(Tr("Images par seconde"));
    for (const uint32_t fps : {15u, 30u, 60u, 144u}) {
        const std::string label = TrFormat("{} FPS", fps);
        if (PillButton(label.c_str(), config.fpsLimit == fps)) {
            services_.SetFpsLimit(fps);
        }
        ImGui::SameLine();
    }
    int customFps = static_cast<int>(config.fpsLimit);
    ImGui::SetNextItemWidth(220 * s);
    if (juice::SliderInt("##fps_custom", &customFps, 5, 240, "%d FPS")) {
        services_.SetFpsLimit(static_cast<uint32_t>(customFps));
    }
    ImGui::Spacing();
    ImGui::TextUnformatted(Tr("Qualité de rendu"));
    if (!ImGui::IsAnyItemActive() || renderScaleEdit_ < 0.0f) {
        renderScaleEdit_ = config.renderScale * 100.0f;
    }
    ImGui::SetNextItemWidth(340 * s);
    juice::SliderFloat("##render_scale", &renderScaleEdit_, 25.0f, 100.0f, "%.0f %%");
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        services_.SetRenderScale(renderScaleEdit_ / 100.0f);
        Toast(TrFormat("Qualité de rendu : {:.0f} %", renderScaleEdit_));
    }
    DimText(Tr("Sous 100 %, le fond est calculé en plus basse résolution puis agrandi par Windows : moins de travail "
            "pour le GPU, idéal sur écran 4K ou PC portable."));
    ImGui::TextDisabled(Tr("GPU : %s  ·  rendu actuel : %.0f FPS"), U8(services_.Device().AdapterName()).c_str(),
                        services_.MeasuredFps());

    {
        // HDR : sortie scRGB facultative ; etat de chaque ecran.
        int hdrScreens = 0;
        for (const auto& surface : surfaces_) {
            hdrScreens += surface.hdr ? 1 : 0;
        }
        bool hdrOutput = config.hdrOutput;
        if (juice::Switch(Tr("Sortie HDR (scRGB 16 bits) sur les écrans en HDR"), &hdrOutput)) {
            services_.SetHdrOutput(hdrOutput);
        }
        ImGui::TextDisabled("%s", hdrScreens > 0 ? TrFormat("{} écran(s) en HDR détecté(s)", hdrScreens).c_str()
                                                  : Tr("Aucun écran en HDR"));
        DimText(Tr("Sans cette option, Windows convertit lui-même l'image sRGB (couleurs justes, blanc SDR réglé dans "
                   "Windows). Avec, la conversion est faite ici en 16 bits flottants, avec le même blanc SDR."));
    }

    section(icon::kNext, Tr("Transitions"));
    dirty |= DrawTransitionSettings(config.transition, "global");
    DimText(Tr("Au changement de fond (manuel, playlist, planification), l'ancien et le nouveau sont mélangés. Les "
            "fonds web passent en coupe nette."));

    }

    if (page == 3) {
    section(icon::kKeyboard, Tr("Raccourcis clavier"));
    DrawHotkeys();
    }

    if (page == 0) {
    section(icon::kInfo, Tr("Accessibilité"));
    {
        static constexpr const char* kModes[] = {"Automatique (suivre Windows)", "Toujours", "Jamais"};
        int mode = static_cast<int>(config.reducedMotion);
        ImGui::SetNextItemWidth(260 * s);
        const char* modeItems[3] = {Tr(kModes[0]), Tr(kModes[1]), Tr(kModes[2])};
        if (ImGui::Combo(Tr("Animations réduites"), &mode, modeItems, 3)) {
            config.reducedMotion = static_cast<ReducedMotion>(mode);
            services_.RefreshAutomation();
        }
        ImGui::TextDisabled(Tr("Windows : animations %s · mode réduit %s"),
                            services_.SystemAnimationsEnabled() ? Tr("activées") : Tr("désactivées"),
                            services_.Effective().reducedMotion ? "actif" : "inactif");
        DimText(Tr("Mode réduit : 15 images/s au plus, ni parallaxe ni transition. En automatique, il suit le "
                "réglage « Afficher les animations dans Windows »."));
    }

    }

    if (page == 5) {
    section(icon::kGlobe, Tr("Intégration système (fonds web)"));
    {
        bool integrationChanged = juice::Switch(Tr("Morceau en cours (titre, artiste, pochette)"), &config.integration.media);
        integrationChanged |= juice::Switch(Tr("Statistiques système (CPU, RAM, GPU, batterie)"), &config.integration.systemStats);
        dirty |= integrationChanged;
        DimText(Tr("Lus localement par Windows (contrôles multimédia, compteurs de performance), uniquement quand un fond "
                "web s'y abonne (wep.on('media'), wep.on('system')). Rien ne quitte le PC."));
    }

    }

    if (page == 2) {
    section(icon::kVolume, Tr("Audio"));
    bool muted = config.audio.muted;
    if (juice::Switch(Tr("Couper le son des fonds d'écran"), &muted)) {
        services_.SetMuted(muted);
    }
    ImGui::BeginDisabled(muted);
    float volume = config.audio.volume * 100.0f;
    ImGui::SetNextItemWidth(340 * s);
    if (juice::SliderFloat(Tr("Volume##audio_volume"), &volume, 0.0f, 100.0f, "%.0f %%")) {
        services_.SetVolume(volume / 100.0f);
    }
    ImGui::EndDisabled();
    DimText(Tr("S'applique aux fonds vidéo et web. Une même vidéo affichée sur plusieurs écrans n'est jouée qu'une fois."));

    ImGui::Spacing();
    bool reactive = config.audio.reactive;
    if (juice::Switch(Tr("Fonds réactifs au son joué par le PC"), &reactive)) {
        services_.SetAudioReactive(reactive);
    }
    ImGui::BeginDisabled(!reactive);
    float sensitivity = config.audio.sensitivity;
    ImGui::SetNextItemWidth(340 * s);
    if (juice::SliderFloat(Tr("Sensibilité##audio_sensitivity"), &sensitivity, 0.0f, 4.0f, "%.2f")) {
        services_.SetAudioSensitivity(sensitivity);
    }
    bool autoGain = config.audio.autoGain;
    if (juice::Switch(Tr("Gain automatique (remonte les sources calmes)"), &autoGain)) {
        services_.SetAudioAutoGain(autoGain);
    }
    // Spectre en direct (64 bandes) : retour immediat sur la capture.
    AudioSpectrum spectrum;
    services_.CurrentAudio(spectrum);
    const float width = std::min(520.0f * s, ImGui::GetContentRegionAvail().x);
    const float height = 64.0f * s;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(origin, origin + ImVec2(width, height), ToU32(color::kPanel), 8 * s);
    const float barWidth = width / static_cast<float>(kAudioBandCount);
    for (size_t i = 0; i < kAudioBandCount; ++i) {
        const float value = std::clamp(spectrum.bands[i], 0.0f, 1.0f);
        const float x0 = origin.x + barWidth * static_cast<float>(i) + 1.0f;
        const float y0 = origin.y + height - 4 * s - (height - 8 * s) * value;
        const float t = static_cast<float>(i) / static_cast<float>(kAudioBandCount - 1);
        const ImVec4 barColor(color::kAccent.x + (color::kAccent2.x - color::kAccent.x) * t,
                              color::kAccent.y + (color::kAccent2.y - color::kAccent.y) * t,
                              color::kAccent.z + (color::kAccent2.z - color::kAccent.z) * t, 1.0f);
        drawList->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barWidth - 2.0f, origin.y + height - 4 * s), ToU32(barColor), 2.0f);
    }
    ImGui::Dummy(ImVec2(width, height));

    // Vumetre graves / mediums / aigus + indicateur de beat et tempo.
    {
        const float meterHeight = 12.0f * s;
        const float labelWidth = 78.0f * s;
        const float meterWidth = std::max(80.0f * s, width - labelWidth - 110.0f * s);
        const ImVec2 meterOrigin = ImGui::GetCursorScreenPos();
        const char* names[3] = {Tr("Graves"), Tr("Médiums"), Tr("Aigus")};
        const float values[3] = {spectrum.bass, spectrum.mid, spectrum.treble};
        const ImVec4 colors[3] = {color::kAccent, ImVec4((color::kAccent.x + color::kAccent2.x) * 0.5f,
                                                         (color::kAccent.y + color::kAccent2.y) * 0.5f,
                                                         (color::kAccent.z + color::kAccent2.z) * 0.5f, 1.0f),
                                  color::kAccent2};
        for (int i = 0; i < 3; ++i) {
            const float y = meterOrigin.y + static_cast<float>(i) * (meterHeight + 6.0f * s);
            drawList->AddText(ImVec2(meterOrigin.x, y - 2.0f * s), ToU32(color::kTextDim), names[i]);
            const ImVec2 barMin(meterOrigin.x + labelWidth, y);
            drawList->AddRectFilled(barMin, barMin + ImVec2(meterWidth, meterHeight), ToU32(color::kPanel), 4 * s);
            drawList->AddRectFilled(barMin,
                                    barMin + ImVec2(meterWidth * std::clamp(values[i], 0.0f, 1.0f), meterHeight),
                                    ToU32(colors[i]), 4 * s);
        }
        // Pastille qui s'allume a chaque beat, tempo a cote.
        const float blockHeight = 3.0f * meterHeight + 12.0f * s;
        const ImVec2 dot(meterOrigin.x + labelWidth + meterWidth + 28.0f * s, meterOrigin.y + blockHeight * 0.5f);
        const float pulse = std::clamp(spectrum.beat, 0.0f, 1.0f);
        drawList->AddCircleFilled(dot, 14.0f * s, ToU32(color::kPanel));
        drawList->AddCircleFilled(dot, (6.0f + 8.0f * pulse) * s,
                                  ToU32(ImVec4(color::kAccent2.x, color::kAccent2.y, color::kAccent2.z, 0.25f + 0.75f * pulse)));
        const std::string tempo = spectrum.bpm > 0.0f ? TrFormat("{:.0f} BPM", spectrum.bpm) : std::string(Tr("— BPM"));
        drawList->AddText(ImVec2(dot.x + 22.0f * s, dot.y - ImGui::GetTextLineHeight() * 0.5f), ToU32(color::kText),
                          tempo.c_str());
        ImGui::Dummy(ImVec2(width, blockHeight));
    }

    float beatSensitivity = config.audio.beatSensitivity;
    ImGui::SetNextItemWidth(340 * s);
    if (juice::SliderFloat(Tr("Sensibilité du beat##beat_sensitivity"), &beatSensitivity, 0.25f, 2.0f, "%.2f")) {
        services_.SetAudioBeatSensitivity(beatSensitivity);
    }
    float attack = config.audio.attackMs;
    float release = config.audio.releaseMs;
    ImGui::SetNextItemWidth(165 * s);
    bool smoothingChanged = juice::SliderFloat("##audio_attack", &attack, 0.0f, 200.0f, Tr("Attaque %.0f ms"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(165 * s);
    smoothingChanged |= juice::SliderFloat(Tr("Lissage des zones##audio_release"), &release, 20.0f, 1500.0f,
                                           Tr("Relâchement %.0f ms"), ImGuiSliderFlags_Logarithmic);
    if (smoothingChanged) {
        services_.SetAudioSmoothing(attack, release);
    }
    const std::wstring device = services_.AudioDeviceName();
    ImGui::TextDisabled("%s", device.empty() ? (reactive ? Tr("Aucune sortie audio capturée pour l'instant")
                                                         : Tr("Capture désactivée"))
                                             : (Tr("Capture de : ") + U8(device)).c_str());
    ImGui::EndDisabled();
    DimText(Tr("Seul le son envoyé aux haut-parleurs est analysé (jamais le micro), sur ce PC uniquement. "
            "La capture s'arrête dès que les fonds sont en pause."));

    }

    if (page == 4) {
    section(icon::kPause, Tr("Pause automatique"));
    dirty |= juice::Switch(Tr("Quand un jeu ou une application est en plein écran sur l'écran"), &config.pause.onFullscreenApp);
    dirty |= juice::Switch(Tr("Quand une fenêtre maximisée recouvre l'écran"), &config.pause.onMaximizedApp);
    dirty |= juice::Switch(Tr("Sur batterie"), &config.pause.onBattery);
    dirty |= juice::Switch(Tr("Quand l'écran est éteint"), &config.pause.onDisplayOff);
    dirty |= juice::Switch(Tr("Quand la session est verrouillée"), &config.pause.onSessionLocked);
    dirty |= juice::Switch(Tr("Libérer la mémoire GPU pendant les pauses"), &config.pause.releaseGpuResources);
    DimText(Tr("Un écran recouvert par une application plein écran n'est plus dessiné du tout : le GPU reste au jeu."));

    }

    if (page == 0) {
    section(icon::kPower, Tr("Démarrage"));
    bool startWithWindows = config.startWithWindows;
    if (juice::Switch(Tr("Lancer WallEnginePaper au démarrage de Windows"), &startWithWindows)) {
        services_.SetStartWithWindows(startWithWindows);
        Toast(startWithWindows ? Tr("Lancement au démarrage activé") : Tr("Lancement au démarrage désactivé"));
    }
    DimText(Tr("Au démarrage, WallEnginePaper s'ouvre discrètement dans la zone de notification, sans afficher cette "
            "fenêtre."));

    }

    if (page == 5) {
    section(icon::kFolder, Tr("Bibliothèque"));
    {
        bool associate = config.associateWep;
        if (juice::Switch(Tr("Ouvrir les paquets .wep avec WallEnginePaper (double-clic)"), &associate)) {
            services_.SetFileAssociation(associate);
        }
        DimText(Tr("Importer : bouton Importer, glisser-déposer sur cette fenêtre ou double-clic sur un .wep. Exporter : "
                "clic droit sur un fond. Les paquets sont vérifiés (chemins, taille) avant d'être extraits dans la "
                "bibliothèque."));
    }
    DimText(Tr("Dossiers analysés en plus des fonds intégrés et importés :"));
    std::vector<std::filesystem::path> folders = config.libraryFolders;
    bool foldersChanged = false;
    if (folders.empty()) {
        ImGui::TextDisabled(Tr("Aucun dossier ajouté."));
    }
    for (size_t i = 0; i < folders.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton(icon::kDelete)) {
            folders.erase(folders.begin() + static_cast<std::ptrdiff_t>(i));
            foldersChanged = true;
            ImGui::PopID();
            break;
        }
        ImGui::SetItemTooltip(Tr("Retirer ce dossier"));
        ImGui::SameLine();
        ImGui::TextUnformatted(U8(folders[i].wstring()).c_str());
        ImGui::PopID();
    }
    if (juice::Button(WithIcon(icon::kAdd, Tr("Ajouter un dossier…")).c_str())) {
        if (const auto folder = PickFolder(owner_)) {
            folders.push_back(*folder);
            foldersChanged = true;
        }
    }
    ImGui::SameLine();
    if (juice::Button(WithIcon(icon::kFolderOpen, Tr("Ouvrir les fonds importés")).c_str())) {
        OpenInShell(UserLibraryDir());
    }
    if (foldersChanged) {
        services_.SetLibraryFolders(std::move(folders));
        RetireAllThumbnails();
        Toast(Tr("Bibliothèque mise à jour"));
    }

    }

    if (page == 6) {
    section(icon::kHeart, Tr("Soutenir le projet"));
    DimText(Tr("WallEnginePaper est gratuit, sans publicité ni compte. Si l'application vous plaît, un petit don aide à "
               "la faire vivre."));
    ImGui::Spacing();
    DrawDonateButton(ImVec2(220 * s, 44 * s));
    }

    if (page == 6) {
    section(icon::kDocument, Tr("Dépannage"));
    if (juice::Button(Tr("Ouvrir le dossier de configuration"))) {
        services_.OpenConfigFolder();
    }
    ImGui::SameLine();
    if (juice::Button(Tr("Ouvrir le journal"))) {
        services_.OpenLogFile();
    }

    section(icon::kInfo, Tr("À propos"));
    if (logo_) {
        const float size = 92 * s;
        ImGui::Image(ToTextureId(logo_.view.Get()), ImVec2(size, size));
        ImGui::SameLine(0, 16 * s);
    }
    ImGui::BeginGroup();
    ImGui::PushFont(fonts_.heading);
    ImGui::TextUnformatted(Tr("WallEnginePaper"));
    ImGui::PopFont();
    ImGui::TextDisabled(Tr("Version %s"), LWE_VERSION_STRING);
    ImGui::TextUnformatted(Tr("100 % local : aucune connexion réseau, aucun compte, aucune télémétrie."));
    ImGui::TextDisabled(Tr("Rendu Direct3D 11  ·  Interface Dear ImGui"));
    ImGui::EndGroup();
    }
    endCard();
    ImGui::Dummy(ImVec2(0, 20 * s));

    ImGui::EndChild();
    if (dirty) {
        services_.Config().MarkDirty();
    }
}

}  // namespace lwe
