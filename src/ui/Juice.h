#pragma once

#include <imgui.h>

#include <cstdint>

// « Juice » de l'interface : valeurs animees, ressorts, ondes au clic, interrupteurs, particules et petits sons
// synthetises. Tout se coupe d'un coup (reglage Interface, ou mode « animations reduites ») : les valeurs
// sautent alors directement a leur cible et aucune particule n'est creee.
namespace lwe::ui::juice {

// Au debut de chaque image de l'interface.
void BeginFrame(float deltaSeconds, bool animations, bool particles, bool sounds, float soundVolume);
// A la fin de l'image (particules dessinees par-dessus tout).
void EndFrame();
bool Enabled();
double Time();

// Valeur qui rejoint `target` en douceur (exponentielle, `speed` ~ 1 / constante de temps).
float Smooth(ImGuiID id, float target, float speed = 14.0f);
// Ressort amorti : depasse legerement la cible puis s'y pose (selection, indicateurs).
float Spring(ImGuiID id, float target, float stiffness = 260.0f, float damping = 20.0f);
// Impulsion 1 -> 0 declenchee par Kick (rebond d'un bouton, flash d'une carte).
void Kick(ImGuiID id);
float Impulse(ImGuiID id, float duration = 0.45f);

float EaseOutCubic(float t);
float EaseOutBack(float t);

// A appeler juste apres un bouton ImGui : halo au survol, onde a l'endroit du clic, son.
void ItemFx(float rounding);
// ImGui::Button + ItemFx.
bool Button(const char* label, const ImVec2& size = ImVec2(0, 0));
// Bouton principal (accent, degrade, halo pulse au survol).
bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
// Interrupteur anime (remplace une case a cocher) ; libelle a droite, "##id" accepte.
bool Switch(const char* label, bool* value);

// Curseurs precis : curseur + champ numerique (saisie exacte au clavier) + fleches quand le curseur a le focus
// (Maj : pas fin, Ctrl : grand pas, Debut / Fin : bornes). Le libelle visible s'affiche a droite. Apres l'appel,
// IsItemActive / IsItemDeactivatedAfterEdit decrivent la partie utilisee (curseur, champ ou touche).
// numericInput = false : pas de champ (format purement textuel, ex. une heure).
bool SliderFloat(const char* label, float* value, float min, float max, const char* format = "%.2f",
                 ImGuiSliderFlags flags = 0, bool numericInput = true);
bool SliderInt(const char* label, int* value, int min, int max, const char* format = "%d", ImGuiSliderFlags flags = 0,
               bool numericInput = true);

// Particules (repere ecran).
enum class BurstKind { Confetti, Sparks, Hearts };
void Burst(ImVec2 at, BurstKind kind, int count = 28);

// Sons de l'interface (synthetises en memoire, joues sans bloquer).
enum class Sound { Click, Toggle, Apply, Success, Error, Whoosh, Heart };
void Play(Sound sound);

}  // namespace lwe::ui::juice
