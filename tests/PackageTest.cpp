// Tests de la phase 7 : paquets .wep (chemins surs, project.json, aller-retour export / import, archives hostiles).
#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <miniz.h>

#include "TestUtil.h"
#include "library/Package.h"

using lwe::test::Check;

namespace {

std::filesystem::path TempFolder(const wchar_t* name) {
    wchar_t buffer[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, buffer);
    const std::filesystem::path folder = std::filesystem::path(buffer) / L"wep-tests" / name;
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::filesystem::create_directories(folder, ec);
    return folder;
}

void WriteText(const std::filesystem::path& file, const std::string& text) {
    std::ofstream stream(file, std::ios::binary);
    stream << text;
}

// Archive fabriquee a la main (en memoire puis sur disque) pour simuler des paquets hostiles.
bool WriteZip(const std::filesystem::path& file, const std::vector<std::pair<std::string, std::string>>& entries) {
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) return false;
    for (const auto& [name, data] : entries) {
        mz_zip_writer_add_mem(&zip, name.c_str(), data.data(), data.size(), MZ_BEST_COMPRESSION);
    }
    void* buffer = nullptr;
    size_t size = 0;
    const bool ok = mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size);
    if (ok) {
        std::ofstream stream(file, std::ios::binary);
        stream.write(static_cast<const char*>(buffer), static_cast<std::streamsize>(size));
    }
    mz_zip_writer_end(&zip);
    return ok;
}

}  // namespace

void RunPackageTests() {
    lwe::test::Section("Paquets .wep : chemins");
    {
        const bool safe = lwe::IsSafeArchivePath("index.html") && lwe::IsSafeArchivePath("textures/bruit.png") &&
                          lwe::IsSafeArchivePath("dossier/") && lwe::IsSafeArchivePath("é/à.hlsl");
        const bool unsafe = !lwe::IsSafeArchivePath("../evil.dll") && !lwe::IsSafeArchivePath("a/../../b") &&
                            !lwe::IsSafeArchivePath("/etc/passwd") && !lwe::IsSafeArchivePath("\\Windows\\x") &&
                            !lwe::IsSafeArchivePath("C:/Windows/x.dll") && !lwe::IsSafeArchivePath("file.txt:flux") &&
                            !lwe::IsSafeArchivePath("CON") && !lwe::IsSafeArchivePath("dir/nul.txt") &&
                            !lwe::IsSafeArchivePath("a//b") && !lwe::IsSafeArchivePath("trailing. ") &&
                            !lwe::IsSafeArchivePath("") && !lwe::IsSafeArchivePath("a\x01" "b");
        Check(safe && unsafe, "chemins : relatifs acceptes ; .., absolus, lecteurs, flux, peripheriques refuses");
        Check(lwe::SafeFolderName(L"Mon fond : v2/3") == L"Mon fond - v2 - 3" && lwe::SafeFolderName(L"  ") == L"Fond importe" &&
                  lwe::SafeFolderName(L"CON") == L"Fond CON",
              "nom de dossier sur a partir du titre");
    }
    {
        std::string error;
        const std::vector<std::string> entries = {"project.json", "index.html", "preview.png"};
        const auto ok = lwe::ValidateManifest(R"({"title": "T", "type": "web", "file": "index.html", "preview": "preview.png",
                                                  "settings": {"a": 1}})", entries, error);
        const auto missing = lwe::ValidateManifest(R"({"type": "web", "file": "absent.html"})", entries, error);
        const auto traversal = lwe::ValidateManifest(R"({"type": "web", "file": "../index.html"})", entries, error);
        const auto badType = lwe::ValidateManifest(R"({"type": "exe", "file": "index.html"})", entries, error);
        Check(ok && ok->type == lwe::WallpaperType::Web && ok->preview == "preview.png" && ok->settingsJson == R"({"a":1})" &&
                  !missing && !traversal && !badType && !lwe::ValidateManifest("[1,2]", entries, error),
              "project.json : valide, fichier absent, chemin remontant, type inconnu, pas un objet");
    }

    lwe::test::Section("Paquets .wep : export et import");
    {
        const auto source = TempFolder(L"source");
        const auto library = TempFolder(L"library");
        std::filesystem::create_directories(source / L"tex");
        WriteText(source / L"vague.hlsl", "// @channel image 0 image tex/bruit.png\nvoid mainImage(out float4 c, in float2 p) { c = 1; }\n");
        WriteText(source / L"tex" / L"bruit.png", std::string(1000, 'x'));
        WriteText(source / L"autre.txt", "ne doit pas partir");

        lwe::ExportRequest request;
        request.entry = source / L"vague.hlsl";
        request.type = lwe::WallpaperType::Shader;
        request.title = L"Vague : test";
        request.settingsJson = R"({"speed": 2.0})";
        request.effectsJson = R"({"overlay": "snow"})";
        std::wstring error;
        const auto package = source / L"vague.wep";
        const bool exported = lwe::ExportPackage(request, package, error);
        lwe::ImportedPackage imported;
        const bool installed = exported && lwe::ImportPackage(package, library, imported, error);
        const bool content = installed && std::filesystem::exists(imported.entry) &&
                             std::filesystem::exists(imported.folder / L"tex" / L"bruit.png") &&
                             !std::filesystem::exists(imported.folder / L"autre.txt") &&
                             std::filesystem::exists(imported.folder / L"project.json") &&
                             imported.folder.parent_path() == std::filesystem::weakly_canonical(library) &&
                             imported.title == L"Vague : test" && imported.settingsJson.find("2.0") != std::string::npos &&
                             imported.effectsJson.find("snow") != std::string::npos;
        lwe::ImportedPackage second;
        const bool again = lwe::ImportPackage(package, library, second, error) && second.folder != imported.folder;
        if (!content || !again) std::printf("   erreur : %ls\n", error.c_str());
        Check(content && again, "aller-retour : shader + image de canal, reglages et effets, second import a cote");
    }
    {
        const auto source = TempFolder(L"source-depth");
        const auto library = TempFolder(L"library-depth");
        WriteText(source / L"photo.jpg", std::string(500, 'p'));
        WriteText(source / L"photo_depth.png", std::string(500, 'd'));
        WriteText(source / L"voisine.png", "ne doit pas partir");
        lwe::ExportRequest request;
        request.entry = source / L"photo.jpg";
        request.type = lwe::WallpaperType::Scene;
        request.title = L"Photo en relief";
        const std::filesystem::path package = source / L"photo.wep";
        std::wstring error;
        lwe::ImportedPackage imported;
        const bool ok = lwe::ExportPackage(request, package, error) && lwe::ImportPackage(package, library, imported, error) &&
                        std::filesystem::exists(imported.folder / L"photo.jpg") &&
                        std::filesystem::exists(imported.folder / L"photo_depth.png") &&
                        !std::filesystem::exists(imported.folder / L"voisine.png");
        if (!ok) std::printf("   erreur : %ls\n", error.c_str());
        Check(ok, "image avec carte de profondeur : la carte part dans le paquet et revient a cote de l'image");
    }
    {
        const auto folder = TempFolder(L"hostile");
        const auto library = TempFolder(L"hostile-library");
        std::wstring error;
        lwe::ImportedPackage out;
        const std::string manifest = R"({"title": "x", "type": "web", "file": "index.html"})";
        WriteZip(folder / L"slip.wep", {{"project.json", manifest}, {"index.html", "<p>"}, {"../../evil.txt", "x"}});
        const bool slip = !lwe::ImportPackage(folder / L"slip.wep", library, out, error);
        const bool nothingWritten = !std::filesystem::exists(library.parent_path() / L"evil.txt") &&
                                    std::filesystem::is_empty(library);
        WriteZip(folder / L"absolute.wep", {{"project.json", manifest}, {"index.html", "<p>"}, {"C:/evil.txt", "x"}});
        const bool absolute = !lwe::ImportPackage(folder / L"absolute.wep", library, out, error);
        WriteZip(folder / L"bomb.wep", {{"project.json", manifest}, {"index.html", std::string(40 * 1024 * 1024, '\0')}});
        const bool bomb = !lwe::ImportPackage(folder / L"bomb.wep", library, out, error);
        lwe::PackageLimits small;
        small.maxTotalBytes = 1000;
        WriteZip(folder / L"big.wep", {{"project.json", manifest}, {"index.html", std::string(5000, 'a')}});
        const bool big = !lwe::ImportPackage(folder / L"big.wep", library, out, error, small);
        WriteZip(folder / L"nomanifest.wep", {{"index.html", "<p>"}});
        const bool noManifest = !lwe::ImportPackage(folder / L"nomanifest.wep", library, out, error);
        WriteText(folder / L"notzip.wep", "pas une archive");
        const bool notZip = !lwe::ImportPackage(folder / L"notzip.wep", library, out, error);
        WriteZip(folder / L"nested.wep", {{"Mon fond/project.json", manifest}, {"Mon fond/index.html", "<p>"}});
        const bool nested = lwe::ImportPackage(folder / L"nested.wep", library, out, error) && std::filesystem::exists(out.entry);
        Check(slip && nothingWritten && absolute && bomb && big && noManifest && notZip,
              "archives hostiles refusees sans rien ecrire : zip-slip, chemin absolu, bombe zip, taille, sans project.json, pas un zip");
        Check(nested, "dossier racine unique contenant project.json : accepte");
    }
}
