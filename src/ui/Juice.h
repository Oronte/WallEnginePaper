#pragma once

#include <imgui.h>

#include <cstdint>

// UI "juice": animated values, springs, click ripples, switches, particles and small synthesized
// sounds. Everything turns off at once (Interface setting, or reduced motion mode): values then
// jump straight to their target and no particle is created.
namespace lwe::ui::juice {

// At the start of each UI frame.
void BeginFrame(float deltaSeconds, bool animations, bool particles, bool sounds, float soundVolume);
// At the end of the frame (particles drawn on top of everything).
void EndFrame();
bool Enabled();
double Time();

// Value that smoothly reaches `target` (exponential, `speed` ~ 1 / time constant).
float Smooth(ImGuiID id, float target, float speed = 14.0f);
// Damped spring: slightly overshoots the target, then settles (selection, indicators).
float Spring(ImGuiID id, float target, float stiffness = 260.0f, float damping = 20.0f);
// 1 -> 0 impulse triggered by Kick (button bounce, card flash).
void Kick(ImGuiID id);
float Impulse(ImGuiID id, float duration = 0.45f);

float EaseOutCubic(float t);
float EaseOutBack(float t);

// Call right after an ImGui button: hover glow, ripple where clicked, sound.
void ItemFx(float rounding);
// ImGui::Button + ItemFx.
bool Button(const char* label, const ImVec2& size = ImVec2(0, 0));
// Primary button (accent, gradient, glow pulsing on hover).
bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
// Animated switch (replaces a checkbox); label on the right, "##id" accepted.
bool Switch(const char* label, bool* value);

// Precise sliders: slider + numeric field (exact value from the keyboard) + arrow keys when the slider has
// the focus (Shift: fine step, Ctrl: large step, Home / End: limits). The visible label is drawn on the right.
// Afterwards, IsItemActive / IsItemDeactivatedAfterEdit describe the part used (slider, field or key).
// numericInput = false: no field (purely textual format, e.g. a time of day).
bool SliderFloat(const char* label, float* value, float min, float max, const char* format = "%.2f",
                 ImGuiSliderFlags flags = 0, bool numericInput = true);
bool SliderInt(const char* label, int* value, int min, int max, const char* format = "%d", ImGuiSliderFlags flags = 0,
               bool numericInput = true);

// Particles (screen space).
enum class BurstKind { Confetti, Sparks, Hearts };
void Burst(ImVec2 at, BurstKind kind, int count = 28);

// UI sounds (synthesized in memory, played without blocking).
enum class Sound { Click, Toggle, Apply, Success, Error, Whoosh, Heart };
void Play(Sound sound);

}  // namespace lwe::ui::juice
