#include "ui/FileDialogs.h"

#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <utility>
#include <vector>

#include "i18n/I18n.h"

namespace lwe {
namespace {

using Microsoft::WRL::ComPtr;

enum class DialogKind { Wallpaper, Folder, Executable, Image };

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
        dialog->SetTitle(TrW(L"Ajouter un dossier de fonds d'écran").c_str());
    } else if (kind == DialogKind::Image) {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(TrW(L"Choisir une image pour l'écran de verrouillage").c_str());
        const std::wstring name = TrW(L"Images");
        const COMDLG_FILTERSPEC images[] = {{name.c_str(), L"*.png;*.jpg;*.jpeg;*.bmp"}};
        dialog->SetFileTypes(1, images);
    } else if (kind == DialogKind::Executable) {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(TrW(L"Choisir une application").c_str());
        const std::wstring name = TrW(L"Applications");
        const COMDLG_FILTERSPEC executables[] = {{name.c_str(), L"*.exe"}};
        dialog->SetFileTypes(1, executables);
    } else {
        options |= FOS_FILEMUSTEXIST;
        dialog->SetTitle(TrW(L"Importer un fond d'écran").c_str());
        // Libelles traduits (memoire valable pendant l'appel ; les motifs ne se traduisent pas).
        static constexpr std::pair<const wchar_t*, const wchar_t*> kFilters[] = {
            {L"Fonds d'écran", L"*.wep;*.hlsl;*.fx;*.mp4;*.webm;*.mkv;*.mov;*.html;*.htm;*.png;*.jpg;*.jpeg;*.gif;*.webp;project.json"},
            {L"Paquets WallEnginePaper", L"*.wep"},
            {L"Shaders HLSL", L"*.hlsl;*.fx"},
            {L"Vidéos", L"*.mp4;*.webm;*.mkv;*.mov;*.avi;*.wmv"},
            {L"Pages web", L"*.html;*.htm"},
            {L"Images", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp"},
            {L"Projet (project.json)", L"project.json"},
        };
        std::vector<std::wstring> names;
        std::vector<COMDLG_FILTERSPEC> specs;
        for (const auto& [label, pattern] : kFilters) {
            names.push_back(TrW(label));
        }
        for (size_t i = 0; i < std::size(kFilters); ++i) {
            specs.push_back(COMDLG_FILTERSPEC{names[i].c_str(), kFilters[i].second});
        }
        dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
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

std::optional<std::filesystem::path> PickImageFile(HWND owner) {
    return RunOpenDialog(owner, DialogKind::Image);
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
    const std::wstring name = TrW(L"Paquet WallEnginePaper");
    const COMDLG_FILTERSPEC filters[] = {{name.c_str(), L"*.wep"}};
    dialog->SetFileTypes(1, filters);
    dialog->SetDefaultExtension(L"wep");
    dialog->SetFileName(defaultName.c_str());
    dialog->SetTitle(TrW(L"Exporter le fond").c_str());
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
