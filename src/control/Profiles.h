#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "config/AppConfig.h"

namespace lwe {

// Settings actually applied: base settings, overridden by the active profile, then by the
// reduced motion mode (accessibility). Pure logic, tested.
struct EffectiveSettings {
    uint32_t fpsLimit = 60;
    float renderScale = 1.0f;
    PauseRules pause;
    float volume = 0.5f;
    bool muted = false;
    bool reducedMotion = false;  // no parallax nor transition, capped frame rate
    std::string profile;         // name of the applied profile ("" = none)
};

inline constexpr uint32_t kReducedMotionFps = 15;

// Profile to apply: the rule of the foreground executable (when automatic switching is on), otherwise
// the "battery" profile when the PC runs on battery, otherwise the profile picked by hand. "" = no profile.
std::string ResolveProfileName(const ProfileSettings& settings, std::wstring_view foregroundExecutable, bool onBattery);

const Profile* FindProfile(const ProfileSettings& settings, std::string_view name) noexcept;

EffectiveSettings ComputeEffectiveSettings(const AppConfig& config, const Profile* profile, bool reducedMotion);

// "C:\\Games\\Game.EXE" -> "game.exe"; a "game" rule (without extension) matches too.
bool ExecutableMatches(std::string_view rule, std::wstring_view executablePath);

}  // namespace lwe
