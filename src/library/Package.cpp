#include "library/Package.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>

#include <miniz.h>
#include <nlohmann/json.hpp>

#include "core/StringUtil.h"
#include "wallpaper/scene/DepthMap.h"

namespace lwe {
namespace {

using json = nlohmann::ordered_json;

constexpr uint64_t kRatioThresholdBytes = 10ull * 1024 * 1024;

std::optional<WallpaperType> ParseType(std::string type) {
    std::transform(type.begin(), type.end(), type.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (type == "shader" || type == "hlsl") return WallpaperType::Shader;
    if (type == "video") return WallpaperType::Video;
    if (type == "web" || type == "html") return WallpaperType::Web;
    if (type == "scene" || type == "image") return WallpaperType::Scene;
    return std::nullopt;
}

std::string Normalize(std::string_view name) {
    std::string out(name);
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

// Les medias deja compresses sont stockes tels quels ; le texte est compresse.
bool Compressible(const std::filesystem::path& file) {
    const std::wstring ext = ToLower(file.extension().wstring());
    return ext == L".hlsl" || ext == L".hlsli" || ext == L".fx" || ext == L".html" || ext == L".htm" || ext == L".js" ||
           ext == L".css" || ext == L".json" || ext == L".svg" || ext == L".txt" || ext == L".md" || ext == L".glsl";
}

// --- E/S fichier pour miniz (compile sans stdio : chemins Unicode) ---------------------------------

struct FileHandle {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~FileHandle() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }
};

size_t ReadAt(void* opaque, mz_uint64 offset, void* buffer, size_t size) {
    auto* file = static_cast<FileHandle*>(opaque);
    OVERLAPPED overlapped{};
    overlapped.Offset = static_cast<DWORD>(offset);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    size_t total = 0;
    while (total < size) {
        DWORD read = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(size - total, 1u << 30));
        if (!ReadFile(file->handle, static_cast<char*>(buffer) + total, chunk, &read, &overlapped) || read == 0) {
            break;
        }
        total += read;
        const uint64_t next = offset + total;
        overlapped.Offset = static_cast<DWORD>(next);
        overlapped.OffsetHigh = static_cast<DWORD>(next >> 32);
    }
    return total;
}

size_t WriteAt(void* opaque, mz_uint64 offset, const void* buffer, size_t size) {
    auto* file = static_cast<FileHandle*>(opaque);
    OVERLAPPED overlapped{};
    overlapped.Offset = static_cast<DWORD>(offset);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    DWORD written = 0;
    if (size > 0xFFFFFFFFu || !WriteFile(file->handle, buffer, static_cast<DWORD>(size), &written, &overlapped)) {
        return 0;
    }
    return written;
}

// Extraction en flux vers un fichier, avec plafond de taille (les tailles annoncees peuvent mentir).
struct ExtractTarget {
    FileHandle file;
    uint64_t written = 0;
    uint64_t limit = 0;
};

size_t WriteExtracted(void* opaque, mz_uint64 offset, const void* buffer, size_t size) {
    auto* target = static_cast<ExtractTarget*>(opaque);
    if (target->written + size > target->limit) {
        return 0;  // depasse la taille annoncee : abandon
    }
    const size_t done = WriteAt(&target->file, offset, buffer, size);
    target->written += done;
    return done;
}

bool AddFile(mz_zip_archive& zip, const std::filesystem::path& file, const std::string& name, std::wstring& error) {
    FileHandle source;
    source.handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    LARGE_INTEGER size{};
    if (source.handle == INVALID_HANDLE_VALUE || !GetFileSizeEx(source.handle, &size)) {
        error = L"lecture impossible : " + file.wstring();
        return false;
    }
    const mz_uint level = Compressible(file) ? MZ_DEFAULT_LEVEL : MZ_NO_COMPRESSION;
    if (!mz_zip_writer_add_read_buf_callback(&zip, name.c_str(), ReadAt, &source, static_cast<mz_uint64>(size.QuadPart),
                                             nullptr, nullptr, 0, level, nullptr, 0, nullptr, 0)) {
        error = L"ajout de " + file.wstring() + L" : " + Utf8ToWide(mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
        return false;
    }
    return true;
}

bool AddText(mz_zip_archive& zip, const std::string& name, const std::string& text, std::wstring& error) {
    if (!mz_zip_writer_add_mem(&zip, name.c_str(), text.data(), text.size(), MZ_DEFAULT_LEVEL)) {
        error = L"ajout de " + Utf8ToWide(name) + L" impossible";
        return false;
    }
    return true;
}

// Fichiers dont depend un shader : images des canaux et #include "..." (relatifs a son dossier).
std::vector<std::filesystem::path> ShaderDependencies(const std::filesystem::path& shader) {
    std::vector<std::filesystem::path> files;
    std::ifstream stream(shader, std::ios::binary);
    std::string line;
    while (std::getline(stream, line)) {
        std::string_view view(line);
        std::string relative;
        if (const size_t include = view.find("#include"); include != std::string_view::npos) {
            const size_t open = view.find('"', include);
            const size_t close = open == std::string_view::npos ? open : view.find('"', open + 1);
            if (close != std::string_view::npos) relative = std::string(view.substr(open + 1, close - open - 1));
        } else if (const size_t channel = view.find("@channel"); channel != std::string_view::npos) {
            // "@channel <passe> <n> image <fichier>" : 3e mot = "image", 4e = fichier (la passe peut s'appeler image).
            std::vector<std::string> words;
            std::string word;
            for (const char c : view.substr(channel + 8)) {
                if (c == ' ' || c == '\t') {
                    if (!word.empty()) words.push_back(std::move(word));
                    word.clear();
                } else {
                    word += c;
                }
            }
            if (!word.empty()) words.push_back(std::move(word));
            if (words.size() >= 4 && words[2] == "image") {
                relative = words[3];
            }
        }
        if (!relative.empty() && IsSafeArchivePath(relative)) {
            files.push_back(Utf8ToPath(relative));
        }
    }
    return files;
}

}  // namespace

bool IsSafeArchivePath(std::string_view raw) {
    if (raw.empty() || raw.size() > 240) {
        return false;
    }
    const std::string name = Normalize(raw);
    if (name.front() == '/' || name.find(':') != std::string::npos) {
        return false;  // absolu, lecteur (C:), flux alternatif (fichier:flux)
    }
    size_t start = 0;
    while (start <= name.size()) {
        size_t end = name.find('/', start);
        if (end == std::string::npos) end = name.size();
        const std::string part = name.substr(start, end - start);
        const bool last = end == name.size();
        if (part.empty()) {
            if (!last) return false;  // "a//b"
            break;                    // "dossier/" : entree de dossier
        }
        if (part == "." || part == "..") return false;
        if (part.back() == '.' || part.back() == ' ') return false;  // Windows tronque : alias d'un autre nom
        for (const char c : part) {
            const auto u = static_cast<unsigned char>(c);
            if (u < 0x20 || c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*') return false;
        }
        std::string stem = part.substr(0, part.find('.'));
        std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        static const std::set<std::string> kDevices = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
                                                       "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
                                                       "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
        if (kDevices.contains(stem)) return false;
        start = end + 1;
        if (last) break;
    }
    return true;
}

std::optional<PackageManifest> ValidateManifest(std::string_view text, const std::vector<std::string>& entries,
                                                std::string& error) {
    const json root = json::parse(text.begin(), text.end(), nullptr, false, true);
    if (root.is_discarded() || !root.is_object()) {
        error = "project.json n'est pas un objet JSON valide";
        return std::nullopt;
    }
    const auto str = [&](const char* key) {
        const auto it = root.find(key);
        return it != root.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    PackageManifest manifest;
    manifest.title = str("title");
    manifest.file = Normalize(str("file"));
    manifest.preview = Normalize(str("preview"));
    if (manifest.title.size() > 200) {
        error = "titre trop long";
        return std::nullopt;
    }
    const auto type = ParseType(str("type"));
    if (!type) {
        error = "type de fond inconnu (shader, video, image, web)";
        return std::nullopt;
    }
    manifest.type = *type;
    const auto present = [&](const std::string& name) {
        return std::any_of(entries.begin(), entries.end(), [&](const std::string& e) { return Normalize(e) == name; });
    };
    if (manifest.file.empty() || !IsSafeArchivePath(manifest.file) || !present(manifest.file)) {
        error = "fichier principal absent ou chemin refuse : \"" + manifest.file + "\"";
        return std::nullopt;
    }
    if (!manifest.preview.empty() && (!IsSafeArchivePath(manifest.preview) || !present(manifest.preview))) {
        manifest.preview.clear();  // apercu facultatif : ignore plutot que refuser
    }
    if (const auto it = root.find("settings"); it != root.end() && it->is_object()) {
        manifest.settingsJson = it->dump();
    }
    if (const auto it = root.find("effects"); it != root.end() && it->is_object()) {
        manifest.effectsJson = it->dump();
    }
    return manifest;
}

std::wstring SafeFolderName(std::wstring_view title) {
    std::wstring name;
    bool separator = false;  // caractere interdit rencontre : " - " avant le prochain caractere visible
    for (const wchar_t c : title) {
        if (c < 0x20 || std::wstring_view(L"<>:\"/\\|?*").find(c) != std::wstring_view::npos) {
            separator = !name.empty();
            continue;
        }
        if (separator && c == L' ') {
            continue;
        }
        if (separator) {
            while (!name.empty() && name.back() == L' ') name.pop_back();
            name += L" - ";
            separator = false;
        }
        name += c;
    }
    while (!name.empty() && (name.back() == L' ' || name.back() == L'.' || name.back() == L'-')) name.pop_back();
    while (!name.empty() && name.front() == L' ') name.erase(0, 1);
    if (name.size() > 80) name.resize(80);
    if (name.empty()) name = L"Fond importe";
    // Nom de peripherique : prefixe.
    std::string utf8 = WideToUtf8(name);
    if (!IsSafeArchivePath(utf8)) name = L"Fond " + name;
    return name;
}

bool ExportPackage(const ExportRequest& request, const std::filesystem::path& output, std::wstring& error) {
    std::error_code ec;
    const std::filesystem::path folder = request.entry.parent_path();
    const bool isProject = std::filesystem::exists(folder / L"project.json", ec) || request.type == WallpaperType::Web;

    // Fichiers a emballer : le dossier entier pour un projet (web, project.json), sinon le fichier et ses dependances.
    std::vector<std::pair<std::filesystem::path, std::string>> files;  // source, nom dans l'archive
    json manifest = json::object();
    if (isProject) {
        for (auto it = std::filesystem::recursive_directory_iterator(folder, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const std::string name = Normalize(PathToUtf8(it->path().lexically_relative(folder)));
            if (name == "project.json" || !IsSafeArchivePath(name)) continue;
            files.emplace_back(it->path(), name);
        }
        std::ifstream stream(folder / L"project.json", std::ios::binary);
        if (stream) {
            const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            const json existing = json::parse(text, nullptr, false, true);
            if (existing.is_object()) manifest = existing;
        }
        manifest["file"] = Normalize(PathToUtf8(request.entry.lexically_relative(folder)));
    } else {
        files.emplace_back(request.entry, PathToUtf8(request.entry.filename()));
        if (request.type == WallpaperType::Shader) {
            for (const auto& dependency : ShaderDependencies(request.entry)) {
                if (std::filesystem::exists(folder / dependency, ec)) {
                    files.emplace_back(folder / dependency, Normalize(PathToUtf8(dependency)));
                }
            }
        }
        if (request.type == WallpaperType::Scene) {
            if (const std::filesystem::path depth = FindDepthMap(request.entry); !depth.empty()) {
                files.emplace_back(depth, PathToUtf8(depth.filename()));
            }
        }
        manifest["file"] = PathToUtf8(request.entry.filename());
    }
    if (!manifest.contains("title") || !manifest["title"].is_string() || manifest["title"].get<std::string>().empty()) {
        manifest["title"] = WideToUtf8(request.title);
    }
    if (!request.description.empty() && !manifest.contains("description")) manifest["description"] = WideToUtf8(request.description);
    if (!request.author.empty() && !manifest.contains("author")) manifest["author"] = WideToUtf8(request.author);
    manifest["type"] = ToString(request.type);
    const bool hasPreview = manifest.contains("preview") && manifest["preview"].is_string() &&
                            std::any_of(files.begin(), files.end(), [&](const auto& f) { return f.second == manifest["preview"].get<std::string>(); });
    bool addPreview = false;
    if (!hasPreview && !request.previewPng.empty() && std::filesystem::exists(request.previewPng, ec)) {
        manifest["preview"] = "preview.png";
        addPreview = true;
    }
    manifest["settings"] = request.settingsJson.empty() ? json::object() : json::parse(request.settingsJson, nullptr, false);
    manifest["effects"] = request.effectsJson.empty() ? json::object() : json::parse(request.effectsJson, nullptr, false);
    manifest["wallEnginePaper"] = 1;  // version du format

    // Ecriture dans un fichier temporaire, renomme a la fin (pas d'archive tronquee en cas d'echec).
    const std::filesystem::path temporary = output.wstring() + L".part";
    FileHandle target;
    target.handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (target.handle == INVALID_HANDLE_VALUE) {
        error = L"creation impossible : " + output.wstring();
        return false;
    }
    mz_zip_archive zip{};
    zip.m_pWrite = WriteAt;
    zip.m_pIO_opaque = &target;
    bool ok = mz_zip_writer_init(&zip, 0) != MZ_FALSE;
    ok = ok && AddText(zip, "project.json", manifest.dump(2), error);
    for (const auto& [source, name] : files) {
        ok = ok && AddFile(zip, source, name, error);
    }
    if (ok && addPreview) {
        ok = AddFile(zip, request.previewPng, "preview.png", error);
    }
    ok = ok && mz_zip_writer_finalize_archive(&zip);
    mz_zip_writer_end(&zip);
    CloseHandle(target.handle);
    target.handle = INVALID_HANDLE_VALUE;
    if (!ok) {
        if (error.empty()) error = L"ecriture de l'archive impossible";
        std::filesystem::remove(temporary, ec);
        return false;
    }
    if (!MoveFileExW(temporary.c_str(), output.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        error = L"enregistrement impossible : " + output.wstring();
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

bool ImportPackage(const std::filesystem::path& package, const std::filesystem::path& libraryDir, ImportedPackage& out,
                   std::wstring& error, const PackageLimits& limits) {
    FileHandle source;
    source.handle = CreateFileW(package.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    LARGE_INTEGER size{};
    if (source.handle == INVALID_HANDLE_VALUE || !GetFileSizeEx(source.handle, &size)) {
        error = L"paquet illisible";
        return false;
    }
    mz_zip_archive zip{};
    zip.m_pRead = ReadAt;
    zip.m_pIO_opaque = &source;
    if (!mz_zip_reader_init(&zip, static_cast<mz_uint64>(size.QuadPart), 0)) {
        error = L"ce fichier n'est pas une archive .wep (zip) valide";
        return false;
    }
    struct ZipCloser {
        mz_zip_archive* zip;
        ~ZipCloser() { mz_zip_reader_end(zip); }
    } closer{&zip};

    // 1. Inventaire et controles avant toute ecriture.
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    if (count == 0 || count > limits.maxFiles) {
        error = count == 0 ? L"archive vide" : L"trop de fichiers dans l'archive";
        return false;
    }
    struct Entry {
        mz_uint index;
        std::string name;
        uint64_t size;
    };
    std::vector<Entry> entries;
    uint64_t total = 0;
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
            error = L"archive endommagee";
            return false;
        }
        if (stat.m_is_encrypted || !stat.m_is_supported) {
            error = L"archive chiffree ou compression non prise en charge";
            return false;
        }
        const std::string name = Normalize(stat.m_filename);
        if (!IsSafeArchivePath(name)) {
            error = L"chemin refuse dans l'archive : " + Utf8ToWide(name);
            return false;
        }
        if (stat.m_is_directory) continue;
        if (stat.m_uncomp_size > limits.maxFileBytes || (total += stat.m_uncomp_size) > limits.maxTotalBytes) {
            error = L"archive trop volumineuse une fois decompressee";
            return false;
        }
        if (stat.m_uncomp_size > kRatioThresholdBytes &&
            stat.m_uncomp_size > static_cast<uint64_t>(limits.maxRatio) * std::max<uint64_t>(1, stat.m_comp_size)) {
            error = L"taux de compression suspect (bombe zip ?)";
            return false;
        }
        entries.push_back(Entry{i, name, stat.m_uncomp_size});
    }
    // Un seul dossier racine contenant project.json : il est retire des chemins.
    std::string prefix;
    const bool rootManifest = std::any_of(entries.begin(), entries.end(), [](const Entry& e) { return e.name == "project.json"; });
    if (!rootManifest) {
        const std::string first = entries.front().name.substr(0, entries.front().name.find('/') + 1);
        const bool shared = !first.empty() && first.back() == '/' &&
                            std::all_of(entries.begin(), entries.end(), [&](const Entry& e) { return e.name.starts_with(first); });
        if (shared && std::any_of(entries.begin(), entries.end(), [&](const Entry& e) { return e.name == first + "project.json"; })) {
            prefix = first;
        } else {
            error = L"project.json absent de l'archive";
            return false;
        }
    }
    std::vector<std::string> names;
    size_t manifestIndex = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
        entries[i].name.erase(0, prefix.size());
        names.push_back(entries[i].name);
        if (entries[i].name == "project.json") manifestIndex = i;
    }
    if (entries[manifestIndex].size > 1024 * 1024) {
        error = L"project.json trop volumineux";
        return false;
    }
    std::string manifestText(static_cast<size_t>(entries[manifestIndex].size), '\0');
    if (!mz_zip_reader_extract_to_mem(&zip, entries[manifestIndex].index, manifestText.data(), manifestText.size(), 0)) {
        error = L"project.json illisible";
        return false;
    }
    std::string why;
    const auto manifest = ValidateManifest(manifestText, names, why);
    if (!manifest) {
        error = L"paquet refuse : " + Utf8ToWide(why);
        return false;
    }

    // 2. Extraction dans un dossier temporaire de la bibliotheque, puis renommage.
    std::error_code ec;
    std::filesystem::create_directories(libraryDir, ec);
    const std::filesystem::path root = std::filesystem::weakly_canonical(libraryDir, ec);
    std::wstring baseName = SafeFolderName(Utf8ToWide(manifest->title.empty() ? PathToUtf8(package.stem()) : manifest->title));
    std::filesystem::path destination = root / baseName;
    for (int n = 2; std::filesystem::exists(destination, ec); ++n) {
        destination = root / (baseName + L" (" + std::to_wstring(n) + L")");
    }
    const std::filesystem::path staging = destination.wstring() + L".part";
    std::filesystem::remove_all(staging, ec);
    std::filesystem::create_directories(staging, ec);
    const auto fail = [&](std::wstring message) {
        error = std::move(message);
        std::filesystem::remove_all(staging, ec);
        return false;
    };
    for (const Entry& entry : entries) {
        const std::filesystem::path target = (staging / Utf8ToPath(entry.name)).lexically_normal();
        // Defense en profondeur : le chemin final reste sous le dossier temporaire.
        const std::wstring relative = target.lexically_relative(staging).wstring();
        if (relative.empty() || relative.starts_with(L"..") || target.is_absolute() == false) {
            return fail(L"chemin refuse : " + Utf8ToWide(entry.name));
        }
        std::filesystem::create_directories(target.parent_path(), ec);
        ExtractTarget sink;
        sink.limit = entry.size;
        sink.file.handle = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (sink.file.handle == INVALID_HANDLE_VALUE) {
            return fail(L"ecriture impossible : " + target.wstring());
        }
        if (!mz_zip_reader_extract_to_callback(&zip, entry.index, WriteExtracted, &sink, 0) || sink.written != entry.size) {
            return fail(L"extraction de " + Utf8ToWide(entry.name) + L" impossible (archive endommagee ?)");
        }
    }
    if (!MoveFileExW(staging.c_str(), destination.c_str(), 0)) {
        return fail(L"installation impossible dans " + destination.wstring());
    }
    out.folder = destination;
    out.entry = (destination / Utf8ToPath(manifest->file)).lexically_normal();
    out.type = manifest->type;
    out.title = Utf8ToWide(manifest->title);
    out.settingsJson = manifest->settingsJson;
    out.effectsJson = manifest->effectsJson;
    return true;
}

}  // namespace lwe
