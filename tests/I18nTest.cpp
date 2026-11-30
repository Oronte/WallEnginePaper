// Translation tests: language choice, fallback to English, ImGui identifiers, table consistency.
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <string_view>

#include "TestUtil.h"
#include "i18n/I18n.h"

using namespace lwe;
using lwe::test::Check;

namespace {

struct Entry {
    const char* english;
    const char* french;
};

constexpr Entry kTable[] = {
#include "i18n/French.inc"
};

// std::format replacement fields ("{}", "{:.0f}"...) in order; "{{" and "}}" are skipped.
std::string Placeholders(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{') {
            if (i + 1 < text.size() && text[i + 1] == '{') {
                ++i;
                continue;
            }
            const size_t end = text.find('}', i);
            if (end == std::string_view::npos) {
                return "<unclosed brace>";
            }
            out += text.substr(i, end - i + 1);
            i = end;
        }
    }
    return out;
}

size_t Count(std::string_view text, std::string_view what) {
    size_t n = 0;
    for (size_t pos = text.find(what); pos != std::string_view::npos; pos = text.find(what, pos + what.size())) {
        ++n;
    }
    return n;
}

}  // namespace

void RunI18nTests() {
    lwe::test::Section("Translation (i18n)");

    i18n::SetLanguage("en");
    Check(i18n::Current() == Language::English, "forced language: English");
    Check(std::strcmp(Tr("Next wallpaper"), "Next wallpaper") == 0, "English: the key is the displayed text");

    i18n::SetLanguage("fr");
    Check(i18n::Current() == Language::French, "forced language: French");
    Check(std::strcmp(Tr("Next wallpaper"), "Fond suivant") == 0, "French: translated text");
    Check(std::strcmp(Tr("Never translated text 123"), "Never translated text 123") == 0,
          "text missing from the table: shown in English");
    Check(std::string(Tr("Next wallpaper##bar")) == "Fond suivant##bar", "ImGui ## identifier preserved");
    Check(Tr("Next wallpaper##bar") == Tr("Next wallpaper##bar"), "composed string is stable (same pointer)");
    Check(TrFormat("Next change in {:.0f} min", 12.0) == "Prochain changement dans 12 min", "TrFormat translates then formats");
    Check(TrW(L"Next wallpaper") == L"Fond suivant", "TrW (UTF-16)");
    Check(TrText(std::string("Aurora borealis")) == "Aurore boréale", "TrText: bundled wallpaper titles are translated");

    i18n::SetLanguage("auto");
    Check(i18n::Current() == i18n::SystemLanguage(), "auto: Windows display language");
    i18n::SetLanguage("de");
    Check(i18n::Current() == i18n::SystemLanguage(), "unknown value: Windows display language");

    // Table: unique keys, same format fields, same \n, ## and % in both languages.
    std::set<std::string_view> keys;
    int duplicates = 0;
    int formatMismatch = 0;
    int otherMismatch = 0;
    int empty = 0;
    for (const auto& entry : kTable) {
        if (!keys.insert(entry.english).second) {
            ++duplicates;
            std::printf("    duplicate: %s\n", entry.english);
        }
        if (!*entry.french) {
            ++empty;
        }
        if (Placeholders(entry.english) != Placeholders(entry.french)) {
            ++formatMismatch;
            std::printf("    format differs: %s\n", entry.english);
        }
        if (Count(entry.english, "\n") != Count(entry.french, "\n") || Count(entry.english, "##") != Count(entry.french, "##") ||
            Count(entry.english, "%") != Count(entry.french, "%")) {
            ++otherMismatch;
            std::printf("    \\n, ## or %% differs: %s\n", entry.english);
        }
    }
    Check(std::size(kTable) > 250, "French table provided (> 250 entries)");
    Check(duplicates == 0, "no duplicate key");
    Check(empty == 0, "no empty translation");
    Check(formatMismatch == 0, "same {} fields in both languages (no std::format_error)");
    Check(otherMismatch == 0, "same line breaks, ## and % in both languages");

    i18n::SetLanguage("en");
}
