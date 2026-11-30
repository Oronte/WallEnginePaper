#pragma once

namespace lwe::fileassociation {

// Associates ".wep" packages with WallEnginePaper for the current user only
// (HKCU\Software\Classes: no administrator rights). Double-click -> "WallEnginePaper.exe --import <file>".
bool IsRegistered();
bool Register();
void Unregister(); // only deletes our own keys

}  // namespace lwe::fileassociation
