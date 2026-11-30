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
    const char* english;
    const char* french;
};

constexpr Entry kFrench[] = {
#include "i18n/French.inc"
};

std::atomic<Language> g_language{Language::English};

const std::unordered_map<std::string_view, const char*>& FrenchTable() {
    static const std::unordered_map<std::string_view, const char*> table = [] {
        std::unordered_map<std::string_view, const char*> map;
        map.reserve(std::size(kFrench));
        for (const auto& entry : kFrench) {
            map.emplace(entry.english, entry.french);
        }
        return map;
    }();
    return table;
}

// Composed strings (translation + "##id"): memory that stays valid for the whole program.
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

const char* Tr(const char* english) {
    if (!english || g_language == Language::English) {
        return english;
    }
    const std::string_view text(english);
    const auto& table = FrenchTable();
    const size_t id = text.find("##");
    if (id == std::string_view::npos) {
        const auto it = table.find(text);
        return it == table.end() ? english : it->second;
    }
    const auto it = table.find(text.substr(0, id));
    if (it == table.end()) {
        return english;
    }
    std::scoped_lock lock(g_composedMutex);
    auto& composed = Composed();
    const auto [entry, inserted] = composed.try_emplace(std::string(text));
    if (inserted) {
        entry->second = std::string(it->second) + std::string(text.substr(id));
    }
    return entry->second.c_str();
}

std::wstring TrW(const wchar_t* english) {
    if (!english || g_language == Language::English) {
        return english ? std::wstring(english) : std::wstring();
    }
    const std::string key = WideToUtf8(english);
    const char* translated = Tr(key.c_str());
    return translated == key.c_str() ? std::wstring(english) : Utf8ToWide(translated);
}

}  // namespace lwe
