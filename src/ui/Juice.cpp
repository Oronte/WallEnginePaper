#define IMGUI_DEFINE_MATH_OPERATORS
#include "ui/Juice.h"

#include <imgui_internal.h>

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "i18n/I18n.h"
#include "ui/UiStyle.h"

namespace lwe::ui::juice {
namespace {

constexpr float kPi = 3.14159265f;

struct SpringState {
    float x = 0.0f;
    float v = 0.0f;
};

struct Ripple {
    ImVec2 center;
    ImVec2 min;
    ImVec2 max;
    float rounding = 0.0f;
    double start = 0.0;
};

struct Particle {
    ImVec2 pos;
    ImVec2 vel;
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 4.0f;
    float angle = 0.0f;
    float spin = 0.0f;
    ImU32 color = IM_COL32_WHITE;
    BurstKind kind = BurstKind::Confetti;
};

struct State {
    float dt = 1.0f / 60.0f;
    double time = 0.0;
    bool animations = true;
    bool particles = true;
    bool sounds = true;
    float volume = 0.5f;
    std::unordered_map<ImGuiID, float> smooth;
    std::unordered_map<ImGuiID, SpringState> springs;
    std::unordered_map<ImGuiID, double> kicks;
    std::unordered_map<ImGuiID, Ripple> ripples;
    std::vector<Particle> particles_;
    std::mt19937 rng{0x5EED};
};

State& S() {
    static State state;
    return state;
}

float Random(float a, float b) {
    return std::uniform_real_distribution<float>(a, b)(S().rng);
}

ImU32 Mix(const ImVec4& a, const ImVec4& b, float t, float alpha = 1.0f) {
    t = std::clamp(t, 0.0f, 1.0f);
    return ImGui::GetColorU32(ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
                                     (a.w + (b.w - a.w) * t) * alpha));
}

// ------------------------------------------------------------------------------------------------
//  Sons : PCM 16 bits mono 44,1 kHz, generes une fois (et a chaque changement de volume).
// ------------------------------------------------------------------------------------------------

constexpr int kRate = 44100;
constexpr size_t kSoundCount = 7;

std::vector<uint8_t> MakeWav(float duration, float volume, const std::function<float(float)>& signal) {
    const uint32_t samples = static_cast<uint32_t>(duration * kRate);
    const uint32_t dataBytes = samples * 2;
    std::vector<uint8_t> wav(44 + dataBytes);
    const auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&wav[at], &v, 4); };
    const auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&wav[at], &v, 2); };
    std::memcpy(&wav[0], "RIFF", 4);
    put32(4, 36 + dataBytes);
    std::memcpy(&wav[8], "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);
    put16(22, 1);
    put32(24, kRate);
    put32(28, kRate * 2);
    put16(32, 2);
    put16(34, 16);
    std::memcpy(&wav[36], "data", 4);
    put32(40, dataBytes);
    for (uint32_t i = 0; i < samples; ++i) {
        const float t = static_cast<float>(i) / kRate;
        // Fondu de 3 ms aux extremites : aucun clic parasite.
        const float edge = std::min({1.0f, t / 0.003f, (duration - t) / 0.003f});
        const float value = std::clamp(signal(t) * volume * edge, -1.0f, 1.0f);
        const int16_t sample = static_cast<int16_t>(value * 32000.0f);
        std::memcpy(&wav[44 + i * 2], &sample, 2);
    }
    return wav;
}

float Tone(float t, float freq) {
    return std::sin(2.0f * kPi * freq * t);
}

std::array<std::vector<uint8_t>, kSoundCount>& Sounds() {
    static std::array<std::vector<uint8_t>, kSoundCount> sounds;
    return sounds;
}

float g_builtVolume = -1.0f;

void BuildSounds(float volume) {
    PlaySoundW(nullptr, nullptr, 0);  // aucun son en cours ne lit les anciens tampons
    auto& sounds = Sounds();
    uint32_t seed = 1;
    const auto noise = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 8388608.0f - 1.0f;
    };
    // Clic : petit « tic » boise.
    sounds[static_cast<size_t>(Sound::Click)] = MakeWav(0.035f, volume * 0.35f, [&](float t) {
        return Tone(t, 1750.0f) * std::exp(-t * 170.0f) + noise() * 0.35f * std::exp(-t * 500.0f);
    });
    // Interrupteur : glissando montant tres court.
    sounds[static_cast<size_t>(Sound::Toggle)] = MakeWav(0.08f, volume * 0.3f, [](float t) {
        const float f = 520.0f + 4200.0f * t;
        return std::sin(2.0f * kPi * f * t) * std::exp(-t * 38.0f);
    });
    // Appliquer un fond : arpege do-mi-sol-do, cloche douce.
    sounds[static_cast<size_t>(Sound::Apply)] = MakeWav(0.6f, volume * 0.22f, [](float t) {
        const float notes[4] = {523.25f, 659.25f, 783.99f, 1046.5f};
        float v = 0.0f;
        for (int i = 0; i < 4; ++i) {
            const float local = t - 0.07f * static_cast<float>(i);
            if (local > 0.0f) {
                const float env = std::exp(-local * 7.0f) * (1.0f - std::exp(-local * 300.0f));
                v += (Tone(local, notes[i]) + 0.3f * Tone(local, notes[i] * 2.0f) + 0.1f * Tone(local, notes[i] * 3.0f)) * env;
            }
        }
        return v * 0.55f;
    });
    // Succes : deux notes (sol, re aigu).
    sounds[static_cast<size_t>(Sound::Success)] = MakeWav(0.4f, volume * 0.25f, [](float t) {
        const float a = Tone(t, 783.99f) * std::exp(-t * 9.0f);
        const float local = t - 0.09f;
        const float b = local > 0.0f ? Tone(local, 1174.66f) * std::exp(-local * 8.0f) : 0.0f;
        return (a + b) * 0.6f;
    });
    // Erreur : deux notes graves descendantes.
    sounds[static_cast<size_t>(Sound::Error)] = MakeWav(0.22f, volume * 0.3f, [](float t) {
        const float f = t < 0.1f ? 247.0f : 196.0f;
        const float local = t < 0.1f ? t : t - 0.1f;
        return (Tone(t, f) + 0.25f * Tone(t, f * 3.0f)) * std::exp(-local * 18.0f);
    });
    // Souffle : bruit filtre dont la coupure monte puis redescend.
    sounds[static_cast<size_t>(Sound::Whoosh)] = MakeWav(0.28f, volume * 0.35f, [&](float t) {
        static float low = 0.0f;
        if (t == 0.0f) low = 0.0f;
        const float shape = std::sin(kPi * t / 0.28f);
        const float cutoff = 0.02f + 0.25f * shape;
        low += (noise() - low) * cutoff;
        return low * shape * 1.6f;
    });
    // Coeur : deux battements sourds et une etincelle.
    sounds[static_cast<size_t>(Sound::Heart)] = MakeWav(0.5f, volume * 0.5f, [](float t) {
        float v = 0.0f;
        for (const float at : {0.0f, 0.16f}) {
            const float local = t - at;
            if (local > 0.0f) {
                v += Tone(local, 70.0f + 40.0f * std::exp(-local * 30.0f)) * std::exp(-local * 22.0f);
            }
        }
        const float sparkle = t - 0.24f;
        if (sparkle > 0.0f) {
            v += 0.25f * (Tone(sparkle, 1567.98f) + Tone(sparkle, 2093.0f)) * std::exp(-sparkle * 10.0f);
        }
        return v;
    });
    g_builtVolume = volume;
}

}  // namespace

void BeginFrame(float deltaSeconds, bool animations, bool particles, bool sounds, float soundVolume) {
    State& s = S();
    s.dt = std::clamp(deltaSeconds, 0.0f, 0.1f);
    s.time += s.dt;
    s.animations = animations;
    s.particles = particles && animations;
    s.sounds = sounds;
    s.volume = std::clamp(soundVolume, 0.0f, 1.0f);
    if (!s.particles) {
        s.particles_.clear();
    }
    if (!animations) {
        s.ripples.clear();
    }
}

bool Enabled() {
    return S().animations;
}

double Time() {
    return S().time;
}

float EaseOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

float EaseOutBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    const float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

float Smooth(ImGuiID id, float target, float speed) {
    State& s = S();
    auto [it, inserted] = s.smooth.try_emplace(id, target);
    if (!s.animations) {
        it->second = target;
    } else if (!inserted) {
        it->second += (target - it->second) * (1.0f - std::exp(-s.dt * speed));
        if (std::fabs(target - it->second) < 1e-4f) it->second = target;
    }
    return it->second;
}

float Spring(ImGuiID id, float target, float stiffness, float damping) {
    State& s = S();
    auto [it, inserted] = s.springs.try_emplace(id, SpringState{target, 0.0f});
    SpringState& state = it->second;
    if (!s.animations) {
        state = {target, 0.0f};
        return target;
    }
    // Sous-pas fixes : stable meme si l'image a dure longtemps.
    float remaining = s.dt;
    while (remaining > 0.0f) {
        const float h = std::min(remaining, 1.0f / 240.0f);
        const float accel = stiffness * (target - state.x) - damping * state.v;
        state.v += accel * h;
        state.x += state.v * h;
        remaining -= h;
    }
    if (std::fabs(target - state.x) < 1e-4f && std::fabs(state.v) < 1e-3f) {
        state = {target, 0.0f};
    }
    return state.x;
}

void Kick(ImGuiID id) {
    S().kicks[id] = S().time;
}

float Impulse(ImGuiID id, float duration) {
    State& s = S();
    const auto it = s.kicks.find(id);
    if (it == s.kicks.end() || !s.animations) {
        return 0.0f;
    }
    const float t = static_cast<float>((s.time - it->second) / duration);
    if (t >= 1.0f) {
        s.kicks.erase(it);
        return 0.0f;
    }
    return (1.0f - t) * (1.0f - t);
}

void ItemFx(float rounding) {
    State& s = S();
    const ImGuiID id = ImGui::GetItemID();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float hover = Smooth(id ^ 0x9E3779B9u, ImGui::IsItemHovered() ? 1.0f : 0.0f, 16.0f);
    if (hover > 0.01f) {
        drawList->AddRectFilled(min, max, IM_COL32(255, 255, 255, static_cast<int>(16 * hover)), rounding);
    }
    if (ImGui::IsItemActive()) {
        drawList->AddRectFilled(min, max, IM_COL32(0, 0, 0, 28), rounding);
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        s.ripples[id] = Ripple{ImGui::GetIO().MousePos, min, max, rounding, s.time};
        Play(Sound::Click);
    }
    if (const auto it = s.ripples.find(id); it != s.ripples.end()) {
        const float t = static_cast<float>((s.time - it->second.start) / 0.55);
        if (t >= 1.0f || !s.animations) {
            s.ripples.erase(it);
        } else {
            const Ripple& r = it->second;
            const float radius = std::hypot(r.max.x - r.min.x, r.max.y - r.min.y) * EaseOutCubic(t);
            drawList->PushClipRect(r.min, r.max, true);
            drawList->AddCircleFilled(r.center, radius, IM_COL32(255, 255, 255, static_cast<int>(70 * (1.0f - t))), 48);
            drawList->PopClipRect();
        }
    }
}

bool Button(const char* label, const ImVec2& size) {
    const bool pressed = ImGui::Button(label, size);
    ItemFx(ImGui::GetStyle().FrameRounding);
    return pressed;
}

bool PrimaryButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button, color::kAccent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color::kAccentHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, color::kAccentActive);
    const bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    const ImGuiID id = ImGui::GetItemID();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float rounding = ImGui::GetStyle().FrameRounding;
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float hover = Smooth(id ^ 0x51ED270Bu, ImGui::IsItemHovered() ? 1.0f : 0.0f, 12.0f);
    if (hover > 0.01f && Enabled()) {
        // Halo qui respire autour du bouton, reflet qui balaie la surface.
        const float breathe = 0.5f + 0.5f * std::sin(static_cast<float>(Time()) * 4.0f);
        for (int i = 1; i <= 3; ++i) {
            const float grow = static_cast<float>(i) * (2.0f + breathe);
            drawList->AddRect(min - ImVec2(grow, grow), max + ImVec2(grow, grow),
                              ImGui::GetColorU32(ImVec4(color::kAccent.x, color::kAccent.y, color::kAccent.z, 0.16f * hover / i)),
                              rounding + grow, 0, 2.0f);
        }
        const float sweep = std::fmod(static_cast<float>(Time()) * 0.8f, 1.6f) - 0.3f;
        const float x = min.x + (max.x - min.x) * sweep;
        const float w = (max.y - min.y) * 0.9f;
        drawList->PushClipRect(min, max, true);
        drawList->AddQuadFilled(ImVec2(x, max.y), ImVec2(x + w * 0.5f, min.y), ImVec2(x + w, min.y), ImVec2(x + w * 0.5f, max.y),
                                IM_COL32(255, 255, 255, static_cast<int>(36 * hover)));
        drawList->PopClipRect();
    }
    ItemFx(rounding);
    return pressed;
}

bool Switch(const char* label, bool* value) {
    const float height = ImGui::GetFrameHeight() * 0.78f;
    const float width = height * 1.85f;
    const char* end = std::strstr(label, "##");
    const ImVec2 textSize = ImGui::CalcTextSize(label, end);
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float lineHeight = ImGui::GetFrameHeight();
    const float totalWidth = width + (textSize.x > 0.0f ? style.ItemInnerSpacing.x * 1.5f + textSize.x : 0.0f);
    const bool clicked = ImGui::InvisibleButton(label, ImVec2(totalWidth, lineHeight));
    const ImGuiID id = ImGui::GetItemID();
    if (clicked) {
        *value = !*value;
        Kick(id);
        Play(Sound::Toggle);
    }
    const bool hovered = ImGui::IsItemHovered();
    const float t = Spring(id, *value ? 1.0f : 0.0f, 420.0f, 24.0f);
    const float tc = std::clamp(t, 0.0f, 1.0f);
    const float hover = Smooth(id ^ 0x2545F491u, hovered ? 1.0f : 0.0f, 16.0f);
    const float squash = Impulse(id, 0.35f);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 trackMin(pos.x, pos.y + (lineHeight - height) * 0.5f);
    const ImVec2 trackMax(trackMin.x + width, trackMin.y + height);
    const ImVec4 off(color::kFrame.x + 0.05f * hover, color::kFrame.y + 0.05f * hover, color::kFrame.z + 0.07f * hover, 1.0f);
    const ImVec4 on = hovered ? color::kAccentHover : color::kAccent;
    drawList->AddRectFilled(trackMin, trackMax, Mix(off, on, tc), height * 0.5f);
    if (tc > 0.01f) {
        drawList->AddRect(trackMin - ImVec2(1, 1), trackMax + ImVec2(1, 1),
                          ImGui::GetColorU32(ImVec4(color::kAccent.x, color::kAccent.y, color::kAccent.z, 0.35f * tc * (0.4f + 0.6f * hover))),
                          height * 0.5f, 0, 2.0f);
    }
    const float radius = height * 0.5f - 3.0f;
    const float knobX = trackMin.x + height * 0.5f + (width - height) * t;
    const ImVec2 center(knobX, trackMin.y + height * 0.5f);
    // Ecrasement au clic : le bouton s'etire dans le sens du mouvement puis reprend sa forme.
    const float stretch = 1.0f + 0.45f * squash;
    drawList->AddEllipseFilled(center + ImVec2(0, 1.5f), ImVec2(radius * stretch, radius / stretch), IM_COL32(0, 0, 0, 60));
    drawList->AddEllipseFilled(center, ImVec2(radius * stretch, radius / std::sqrt(stretch)), ImGui::GetColorU32(ImVec4(1, 1, 1, 1)));
    if (textSize.x > 0.0f) {
        drawList->AddText(ImVec2(trackMax.x + style.ItemInnerSpacing.x * 1.5f, pos.y + (lineHeight - textSize.y) * 0.5f),
                          ImGui::GetColorU32(ImGuiCol_Text), label, end);
    }
    return clicked;
}

// ------------------------------------------------------------------------------------------------
//  Curseurs precis
// ------------------------------------------------------------------------------------------------

namespace {

// "%.0f %%" -> "%.0f", "Attaque %.0f ms" -> "%.0f" ; "%d min" -> "%d". Vide si aucun champ numerique.
std::string NumericFormat(const char* format, bool integer) {
    if (!format) {
        return integer ? "%d" : "%.3f";
    }
    for (const char* p = format; *p; ++p) {
        if (*p != '%') {
            continue;
        }
        if (p[1] == '%') {
            ++p;
            continue;
        }
        const char* q = p + 1;
        while (*q && std::strchr("-+ #0123456789.", *q)) {
            ++q;
        }
        if (*q == 'f' || *q == 'd' || *q == 'i' || *q == 'g') {
            std::string spec(p, q + 1);
            if (integer && *q != 'd' && *q != 'i') spec = "%d";
            if (!integer && (*q == 'd' || *q == 'i')) spec = "%.0f";
            return spec;
        }
    }
    return {};
}

// Variante commune float / int : `step` est le pas des fleches, `apply` borne et ecrit la nouvelle valeur.
template <class T>
bool PreciseSlider(const char* label, T* value, T min, T max, const char* format, ImGuiSliderFlags flags, bool numericInput) {
    ImGuiContext& g = *GImGui;
    constexpr bool kInteger = std::is_integral_v<T>;
    const ImGuiDataType type = kInteger ? ImGuiDataType_S32 : ImGuiDataType_Float;
    const char* end = std::strstr(label, "##");
    const std::string visible(label, end ? end : label + std::strlen(label));
    const std::string numeric = numericInput ? NumericFormat(format, kInteger) : std::string();
    const ImGuiStyle& style = ImGui::GetStyle();
    const float total = ImGui::CalcItemWidth();
    const float inputWidth = numeric.empty() ? 0.0f : std::max(ImGui::GetFontSize() * 4.2f, total * 0.22f);
    const float sliderWidth = std::max(ImGui::GetFontSize() * 4.0f, total - (numeric.empty() ? 0.0f : inputWidth + style.ItemInnerSpacing.x));

    ImGui::PushID(label);
    bool changed = false;

    // 1) Curseur.
    ImGui::SetNextItemWidth(sliderWidth);
    changed |= ImGui::SliderScalar("##slider", type, value, &min, &max, format, flags);
    const ImGuiLastItemData sliderData = g.LastItemData;
    const ImGuiID sliderId = sliderData.ID;
    const bool sliderFocused = ImGui::IsItemFocused();
    const bool sliderHovered = ImGui::IsItemHovered();

    // 2) Fleches quand le curseur a le focus (clic ou Tab) : la navigation clavier ne vole pas la touche.
    bool stepped = false;
    if (sliderFocused && !ImGui::IsItemActive() && !g.IO.WantTextInput) {
        const double range = static_cast<double>(max) - static_cast<double>(min);
        double step = kInteger ? 1.0 : range / 100.0;
        if (ImGui::GetIO().KeyShift) step = kInteger ? 1.0 : step / 10.0;
        if (ImGui::GetIO().KeyCtrl) step = kInteger ? std::max(1.0, std::round(range / 10.0)) : step * 10.0;
        double next = static_cast<double>(*value);
        for (const ImGuiKey key : {ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_DownArrow, ImGuiKey_UpArrow,
                                   ImGuiKey_Home, ImGuiKey_End, ImGuiKey_PageDown, ImGuiKey_PageUp}) {
            ImGui::SetKeyOwner(key, sliderId);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, ImGuiInputFlags_Repeat, sliderId) ||
            ImGui::IsKeyPressed(ImGuiKey_DownArrow, ImGuiInputFlags_Repeat, sliderId)) next -= step;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, ImGuiInputFlags_Repeat, sliderId) ||
            ImGui::IsKeyPressed(ImGuiKey_UpArrow, ImGuiInputFlags_Repeat, sliderId)) next += step;
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown, ImGuiInputFlags_Repeat, sliderId)) next -= step * 10.0;
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp, ImGuiInputFlags_Repeat, sliderId)) next += step * 10.0;
        if (ImGui::IsKeyPressed(ImGuiKey_Home, ImGuiInputFlags_None, sliderId)) next = static_cast<double>(min);
        if (ImGui::IsKeyPressed(ImGuiKey_End, ImGuiInputFlags_None, sliderId)) next = static_cast<double>(max);
        next = std::clamp(next, static_cast<double>(min), static_cast<double>(max));
        const T rounded = kInteger ? static_cast<T>(std::lround(next)) : static_cast<T>(next);
        if (rounded != *value) {
            *value = rounded;
            changed = stepped = true;
            Play(Sound::Click);
        }
    }
    if (sliderHovered && !sliderFocused && !numeric.empty()) {
        ImGui::SetItemTooltip("%s", Tr("Cliquez puis utilisez les flèches (Maj : pas fin, Ctrl : grand pas)"));
    }

    // 3) Champ numerique : valeur exacte au clavier (Entree ou clic ailleurs pour valider).
    ImGuiLastItemData inputData{};
    bool inputUsed = false;
    if (!numeric.empty()) {
        ImGui::SameLine(0, style.ItemInnerSpacing.x);
        ImGui::SetNextItemWidth(inputWidth);
        T edited = *value;
        if (ImGui::InputScalar("##input", type, &edited, nullptr, nullptr, numeric.c_str(), ImGuiInputTextFlags_AutoSelectAll)) {
            edited = std::clamp(edited, min, max);
            if (edited != *value) {
                *value = edited;
                changed = true;
            }
        }
        inputData = g.LastItemData;
        inputUsed = ImGui::IsItemActive() || ImGui::IsItemDeactivated();
    }

    if (!visible.empty()) {
        ImGui::SameLine(0, style.ItemInnerSpacing.x);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(visible.c_str());
    }
    ImGui::PopID();

    // L'appelant interroge le dernier element : celui qui a vraiment servi. Un pas au clavier compte comme une
    // modification terminee (IsItemDeactivatedAfterEdit), comme la fin d'un glisser.
    if (stepped) {
        g.LastItemData = sliderData;
        g.LastItemData.StatusFlags &= ~(ImGuiItemStatusFlags_HasDeactivated | ImGuiItemStatusFlags_Deactivated);
        g.DeactivatedItemData.ID = sliderId;
        g.DeactivatedItemData.ElapseFrame = g.FrameCount;
        g.DeactivatedItemData.HasBeenEditedBefore = true;
        g.DeactivatedItemData.IsAlive = true;
    } else {
        g.LastItemData = inputUsed ? inputData : sliderData;
    }
    return changed;
}

}  // namespace

bool SliderFloat(const char* label, float* value, float min, float max, const char* format, ImGuiSliderFlags flags,
                 bool numericInput) {
    return PreciseSlider<float>(label, value, min, max, format, flags, numericInput);
}

bool SliderInt(const char* label, int* value, int min, int max, const char* format, ImGuiSliderFlags flags,
               bool numericInput) {
    return PreciseSlider<int>(label, value, min, max, format, flags, numericInput);
}

void Burst(ImVec2 at, BurstKind kind, int count) {
    State& s = S();
    if (!s.particles) {
        return;
    }
    const float scale = ImGui::GetFontSize() / 16.0f;
    static const ImVec4 kConfetti[] = {color::kAccent, color::kAccent2, color::kSuccess, color::kWarning,
                                       ImVec4(1.0f, 0.42f, 0.71f, 1.0f), ImVec4(1, 1, 1, 1)};
    for (int i = 0; i < count && s.particles_.size() < 800; ++i) {
        Particle p;
        p.kind = kind;
        p.pos = at;
        const float angle = kind == BurstKind::Hearts ? Random(-kPi * 0.85f, -kPi * 0.15f) : Random(0.0f, 2.0f * kPi);
        float speed = 0.0f;
        switch (kind) {
        case BurstKind::Confetti:
            speed = Random(160.0f, 460.0f);
            p.maxLife = Random(0.9f, 1.6f);
            p.size = Random(3.5f, 7.0f);
            p.color = ImGui::GetColorU32(kConfetti[i % std::size(kConfetti)]);
            p.vel = ImVec2(std::cos(angle), std::sin(angle) - 0.55f) * speed * scale;
            break;
        case BurstKind::Sparks:
            speed = Random(220.0f, 620.0f);
            p.maxLife = Random(0.3f, 0.6f);
            p.size = Random(1.5f, 3.0f);
            p.color = ImGui::GetColorU32(i % 3 == 0 ? ImVec4(1, 1, 1, 1) : (i % 3 == 1 ? color::kAccentHover : color::kAccent2));
            p.vel = ImVec2(std::cos(angle), std::sin(angle)) * speed * scale;
            break;
        case BurstKind::Hearts:
            speed = Random(90.0f, 260.0f);
            p.maxLife = Random(1.2f, 2.0f);
            p.size = Random(14.0f, 26.0f);
            p.color = ImGui::GetColorU32(i % 2 ? ImVec4(1.0f, 0.36f, 0.55f, 1.0f) : ImVec4(1.0f, 0.55f, 0.75f, 1.0f));
            p.vel = ImVec2(std::cos(angle), std::sin(angle)) * speed * scale;
            break;
        }
        p.size *= scale;
        p.angle = Random(0.0f, 2.0f * kPi);
        p.spin = Random(-12.0f, 12.0f);
        s.particles_.push_back(p);
    }
}

void EndFrame() {
    State& s = S();
    if (s.particles_.empty()) {
        return;
    }
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    const float scale = ImGui::GetFontSize() / 16.0f;
    const float dt = s.dt;
    for (Particle& p : s.particles_) {
        p.life += dt;
        const float gravity = p.kind == BurstKind::Confetti ? 900.0f : (p.kind == BurstKind::Hearts ? -60.0f : 200.0f);
        const float drag = p.kind == BurstKind::Sparks ? 4.0f : 1.6f;
        p.vel.y += gravity * scale * dt;
        p.vel = p.vel * std::exp(-drag * dt);
        p.pos = p.pos + p.vel * dt;
        p.angle += p.spin * dt;
        const float t = p.life / p.maxLife;
        const float alpha = 1.0f - t * t;
        const ImU32 c = (p.color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(255 * alpha) << IM_COL32_A_SHIFT);
        switch (p.kind) {
        case BurstKind::Confetti: {
            // Rectangle qui tourne et « bat » (rotation sur un axe : largeur apparente oscillante).
            const float w = p.size * std::fabs(std::cos(p.angle * 1.7f)) + 1.0f;
            const float h = p.size * 0.55f;
            const ImVec2 ax(std::cos(p.angle) * w, std::sin(p.angle) * w);
            const ImVec2 ay(-std::sin(p.angle) * h, std::cos(p.angle) * h);
            drawList->AddQuadFilled(p.pos - ax - ay, p.pos + ax - ay, p.pos + ax + ay, p.pos - ax + ay, c);
            break;
        }
        case BurstKind::Sparks: {
            const ImVec2 tail = p.vel * 0.035f;
            drawList->AddLine(p.pos - tail, p.pos, c, p.size);
            break;
        }
        case BurstKind::Hearts: {
            const float size = p.size * (0.6f + 0.4f * EaseOutBack(std::min(1.0f, p.life * 4.0f)));
            const ImVec2 sway(std::sin(p.life * 5.0f + p.angle) * 10.0f * scale, 0.0f);
            const ImVec2 textSize = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, icon::kHeart);
            drawList->AddText(ImGui::GetFont(), size, p.pos + sway - textSize * 0.5f, c, icon::kHeart);
            break;
        }
        }
    }
    std::erase_if(s.particles_, [](const Particle& p) { return p.life >= p.maxLife; });
}

void Play(Sound sound) {
    State& s = S();
    if (!s.sounds || s.volume <= 0.0f) {
        return;
    }
    if (std::fabs(g_builtVolume - s.volume) > 0.02f) {
        BuildSounds(s.volume);
    }
    const auto& wav = Sounds()[static_cast<size_t>(sound)];
    if (!wav.empty()) {
        PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}

}  // namespace lwe::ui::juice
