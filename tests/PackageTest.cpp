// .wep package tests (safe paths, project.json, export / import round trip, hostile archives).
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

// Hand-made archive (in memory, then on disk) to simulate hostile packages.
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
    lwe::test::Section(".wep packages: paths");
    {
        const bool safe = lwe::IsSafeArchivePath("index.html") && lwe::IsSafeArchivePath("textures/noise.png") &&
                          lwe::IsSafeArchivePath("folder/") && lwe::IsSafeArchivePath("é/à.hlsl");
        const bool unsafe = !lwe::IsSafeArchivePath("../evil.dll") && !lwe::IsSafeArchivePath("a/../../b") &&
                            !lwe::IsSafeArchivePath("/etc/passwd") && !lwe::IsSafeArchivePath("\\Windows\\x") &&
                            !lwe::IsSafeArchivePath("C:/Windows/x.dll") && !lwe::IsSafeArchivePath("file.txt:stream") &&
                            !lwe::IsSafeArchivePath("CON") && !lwe::IsSafeArchivePath("dir/nul.txt") &&
                            !lwe::IsSafeArchivePath("a//b") && !lwe::IsSafeArchivePath("trailing. ") &&
                            !lwe::IsSafeArchivePath("") && !lwe::IsSafeArchivePath("a\x01" "b");
        Check(safe && unsafe, "paths: relative accepted; .., absolute, drives, streams, devices rejected");
        Check(lwe::SafeFolderName(L"My wallpaper : v2/3") == L"My wallpaper - v2 - 3" && lwe::SafeFolderName(L"  ") == L"Imported wallpaper" &&
                  lwe::SafeFolderName(L"CON") == L"Wallpaper CON",
              "safe folder name from the title");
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
              "project.json: valid, missing file, upward path, unknown type, not an object");
    }

    lwe::test::Section(".wep packages: export and import");
    {
        const auto source = TempFolder(L"source");
        const auto library = TempFolder(L"library");
        std::filesystem::create_directories(source / L"tex");
        WriteText(source / L"wave.hlsl", "// @channel image 0 image tex/noise.png\nvoid mainImage(out float4 c, in float2 p) { c = 1; }\n");
        WriteText(source / L"tex" / L"noise.png", std::string(1000, 'x'));
        WriteText(source / L"other.txt", "must not be exported");

        lwe::ExportRequest request;
        request.entry = source / L"wave.hlsl";
        request.type = lwe::WallpaperType::Shader;
        request.title = L"Wave: test";
        request.settingsJson = R"({"speed": 2.0})";
        request.effectsJson = R"({"overlay": "snow"})";
        std::wstring error;
        const auto package = source / L"wave.wep";
        const bool exported = lwe::ExportPackage(request, package, error);
        lwe::ImportedPackage imported;
        const bool installed = exported && lwe::ImportPackage(package, library, imported, error);
        const bool content = installed && std::filesystem::exists(imported.entry) &&
                             std::filesystem::exists(imported.folder / L"tex" / L"noise.png") &&
                             !std::filesystem::exists(imported.folder / L"other.txt") &&
                             std::filesystem::exists(imported.folder / L"project.json") &&
                             imported.folder.parent_path() == std::filesystem::weakly_canonical(library) &&
                             imported.title == L"Wave: test" && imported.settingsJson.find("2.0") != std::string::npos &&
                             imported.effectsJson.find("snow") != std::string::npos;
        lwe::ImportedPackage second;
        const bool again = lwe::ImportPackage(package, library, second, error) && second.folder != imported.folder;
        if (!content || !again) std::printf("   error: %ls\n", error.c_str());
        Check(content && again, "round trip: shader + channel image, settings and effects, second import next to it");
    }
    {
        const auto source = TempFolder(L"source-depth");
        const auto library = TempFolder(L"library-depth");
        WriteText(source / L"photo.jpg", std::string(500, 'p'));
        WriteText(source / L"photo_depth.png", std::string(500, 'd'));
        WriteText(source / L"neighbor.png", "must not be exported");
        lwe::ExportRequest request;
        request.entry = source / L"photo.jpg";
        request.type = lwe::WallpaperType::Scene;
        request.title = L"Photo in relief";
        const std::filesystem::path package = source / L"photo.wep";
        std::wstring error;
        lwe::ImportedPackage imported;
        const bool ok = lwe::ExportPackage(request, package, error) && lwe::ImportPackage(package, library, imported, error) &&
                        std::filesystem::exists(imported.folder / L"photo.jpg") &&
                        std::filesystem::exists(imported.folder / L"photo_depth.png") &&
                        !std::filesystem::exists(imported.folder / L"neighbor.png");
        if (!ok) std::printf("   error: %ls\n", error.c_str());
        Check(ok, "image with a depth map: the map goes into the package and comes back next to the image");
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
        WriteText(folder / L"notzip.wep", "not an archive");
        const bool notZip = !lwe::ImportPackage(folder / L"notzip.wep", library, out, error);
        WriteZip(folder / L"nested.wep", {{"My wallpaper/project.json", manifest}, {"My wallpaper/index.html", "<p>"}});
        const bool nested = lwe::ImportPackage(folder / L"nested.wep", library, out, error) && std::filesystem::exists(out.entry);
        Check(slip && nothingWritten && absolute && bomb && big && noManifest && notZip,
              "hostile archives rejected without writing anything: zip-slip, absolute path, zip bomb, size, no project.json, not a zip");
        Check(nested, "single root folder containing project.json: accepted");
    }
}
