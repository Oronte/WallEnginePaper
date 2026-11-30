#pragma once

#include <filesystem>
#include <future>
#include <string>

namespace lwe {

// Ecran de verrouillage de Windows. Windows n'y laisse dessiner aucune application : seule une image fixe
// peut y etre posee (API WinRT Windows.System.UserProfile.LockScreen, sans droits administrateur). Les appels
// WinRT bloquants tournent sur un thread MTA dedie, jamais sur le thread de l'interface.
struct LockScreenResult {
    std::wstring error;                    // vide si l'image a ete posee
    std::filesystem::path originalBackup;  // copie de l'image d'origine (premiere utilisation seulement)
};

// Pose `image` sur l'ecran de verrouillage. Si `backupFolder` n'est pas vide, l'image actuelle de Windows y est
// d'abord copiee (pour pouvoir la retablir).
std::future<LockScreenResult> SetLockScreenImageAsync(std::filesystem::path image, std::filesystem::path backupFolder);

// Dossier de travail : %APPDATA%\WallEnginePaper\lockscreen.
std::filesystem::path LockScreenFolder();

}  // namespace lwe
