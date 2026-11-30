#pragma once

namespace lwe::autostart {

// Starts with Windows through HKCU\Software\Microsoft\Windows\CurrentVersion\Run (no administrator
// rights required). The registered command starts the application minimized to the notification
// notification area: "<path>\WallEnginePaper.exe" --minimized

bool IsRegistered();
bool Register();
bool Unregister();

// Aligns the registry with the configuration; updates the path when the executable has moved.
void Sync(bool enabled);

}  // namespace lwe::autostart
