#pragma once

#include <windows.h>

#include <array>
#include <string>

namespace lwe::systeminfo {

// Windows apps theme (Settings > Personalization > Colors): true = light.
bool AppsUseLightTheme();

// "Show animations in Windows" (Accessibility > Visual effects): false = animations off.
bool ClientAreaAnimationsEnabled();

// Windows accent color (RGBA in [0, 1]).
std::array<float, 4> AccentColor();

// Full path of the executable of the foreground window ("" when unknown or inaccessible).
std::wstring ForegroundExecutable();

// WM_SETTINGCHANGE message reporting a light/dark theme or accent color change.
bool IsThemeChangeMessage(LPARAM lParam);

}  // namespace lwe::systeminfo
