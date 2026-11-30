#include "i18n/I18n.h"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

#include "core/StringUtil.h"

namespace lwe {
namespace {

struct Entry {
    const char* french;
    const char* english;
};

constexpr Entry kEnglish[] = {
#include "i18n/English.inc"
};

std::atomic<Language> g_language{Language::French};

const std::unordered_map<std::string_view, const char*>& EnglishTable() {
    static const std::unordered_map<std::string_view, const char*> table = [] {
        std::unordered_map<std::string_view, const char*> map;
        map.reserve(std::size(kEnglish));
        for (const auto& entry : kEnglish) {
            map.emplace(entry.french, entry.english);
        }
        return map;
    }();
    return table;
}

// Chaines composees ("traduction" + "##id") : memoire stable pour toute la duree du programme.
std::mutex g_composedMutex;
std::unordered_map<std::string, std::string>& Composed() {
    static std::unordered_map<std::string, std::string> composed;
    return composed;
}

}  // namespace

namespace i18n {

Language SystemLanguage() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH ? Language::French : Language::English;
}

void SetLanguage(std::string_view setting) {
    if (setting == "fr") {
        g_language = Language::French;
    } else if (setting == "en") {
        g_language = Language::English;
    } else {
        g_language = SystemLanguage();
    }
}

Language Current() noexcept {
    return g_language;
}

}  // namespace i18n

const char* Tr(const char* french) {
    if (!french || g_language == Language::French) {
        return french;
    }
    const std::string_view text(french);
    const auto& table = EnglishTable();
    const size_t id = text.find("##");
    if (id == std::string_view::npos) {
        const auto it = table.find(text);
        return it == table.end() ? french : it->second;
    }
    const auto it = table.find(text.substr(0, id));
    if (it == table.end()) {
        return french;
    }
    std::scoped_lock lock(g_composedMutex);
    auto& composed = Composed();
    const auto [entry, inserted] = composed.try_emplace(std::string(text));
    if (inserted) {
        entry->second = std::string(it->second) + std::string(text.substr(id));
    }
    return entry->second.c_str();
}

std::wstring TrW(const wchar_t* french) {
    if (!french || g_language == Language::French) {
        return french ? std::wstring(french) : std::wstring();
    }
    const std::string key = WideToUtf8(french);
    const char* translated = Tr(key.c_str());
    return translated == key.c_str() ? std::wstring(french) : Utf8ToWide(translated);
}

}  // namespace lwe
