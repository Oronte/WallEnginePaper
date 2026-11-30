#pragma once

namespace lwe::fileassociation {

// Association des paquets ".wep" a WallEnginePaper pour l'utilisateur courant uniquement
// (HKCU\Software\Classes : aucun droit administrateur). Double-clic -> "WallEnginePaper.exe --import <fichier>".
bool IsRegistered();
bool Register();
void Unregister();  // ne supprime que nos propres cles

}  // namespace lwe::fileassociation
