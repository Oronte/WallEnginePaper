#include "ui/FileDialogs.h"

#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

namespace lwe {
namespace {

using Microsoft::WRL::ComPtr;

enum class DialogKind { Wallpaper, Folder, Executable };

std::optional<std::filesystem::path> RunOpenDialog(HWND owner, DialogKind kind) {
    const bool pickFolder = kind == DialogKind::Folder;
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return std::nullopt;
    }
    FILEOPENDIALOGOPTIONS options = 0;
    dialog->GetOptions(&options);
    options |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;
    if (pickFolder) {
        options |= FOS_PICKFOLDERS;
        dialog->SetTitle(L"Ajouter un dossier de fonds d'écran");
    } else if (kind == DialogKind::Executable) {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(L"Choisir une application");
        static const COMDLG_FILTERSPEC kExecutables[] = {{L"Applications", L"*.exe"}};
        dialog->SetFileTypes(1, kExecutables);
    } else {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(L"Importer un fond d'écran");
        static const COMDLG_FILTERSPEC kFilters[] = {
            {L"Fonds d'écran", L"*.wep;*.hlsl;*.fx;*.mp4;*.webm;*.mkv;*.mov;*.html;*.htm;*.png;*.jpg;*.jpeg;*.gif;*.webp;project.json"},
            {L"Paquets WallEnginePaper", L"*.wep"},
            {L"Shaders HLSL", L"*.hlsl;*.fx"},
            {L"Vidéos", L"*.mp4;*.webm;*.mkv;*.mov;*.avi;*.wmv"},
            {L"Pages web", L"*.html;*.htm"},
            {L"Images", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"},
            {L"Projet (project.json)", L"project.json"},
        };
        dialog->SetFileTypes(static_cast<UINT>(std::size(kFilters)), kFilters);
    }
    dialog->SetOptions(options);
    if (FAILED(dialog->Show(owner))) {
        return std::nullopt;  // annule par l'utilisateur
    }
    ComPtr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(dialog->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path) {
        return std::nullopt;
    }
    std::filesystem::path result(path);
    CoTaskMemFree(path);
    return result;
}

}  // namespace

std::optional<std::filesystem::path> PickWallpaperFile(HWND owner) {
    return RunOpenDialog(owner, DialogKind::Wallpaper);
}

std::optional<std::filesystem::path> PickFolder(HWND owner) {
    return RunOpenDialog(owner, DialogKind::Folder);
}

std::optional<std::filesystem::path> PickExecutable(HWND owner) {
    return RunOpenDialog(owner, DialogKind::Executable);
}

std::optional<std::filesystem::path> PickPackageDestination(HWND owner, const std::wstring& defaultName) {
    ComPtr<IFileSaveDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return std::nullopt;
    }
    static const COMDLG_FILTERSPEC kFilters[] = {{L"Paquet WallEnginePaper", L"*.wep"}};
    dialog->SetFileTypes(1, kFilters);
    dialog->SetDefaultExtension(L"wep");
    dialog->SetFileName(defaultName.c_str());
    dialog->SetTitle(L"Exporter le fond");
    FILEOPENDIALOGOPTIONS options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT);
    if (FAILED(dialog->Show(owner))) {
        return std::nullopt;
    }
    ComPtr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(dialog->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path) {
        return std::nullopt;
    }
    std::filesystem::path result(path);
    CoTaskMemFree(path);
    return result;
}

void OpenInShell(const std::filesystem::path& path) {
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

}  // namespace lwe
