// Tests de la traduction : choix de la langue, repli sur le francais, identifiants ImGui, coherence de la table.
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
    const char* french;
    const char* english;
};

constexpr Entry kTable[] = {
#include "i18n/English.inc"
};

// Champs de remplacement std::format ("{}", "{:.0f}"...) dans l'ordre ; "{{" et "}}" ignores.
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
                return "<accolade non fermee>";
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
    lwe::test::Section("Traduction (i18n)");

    i18n::SetLanguage("fr");
    Check(i18n::Current() == Language::French, "langue forcee : francais");
    Check(std::strcmp(Tr("Fond suivant"), "Fond suivant") == 0, "francais : la cle est le texte affiche");

    i18n::SetLanguage("en");
    Check(i18n::Current() == Language::English, "langue forcee : anglais");
    Check(std::strcmp(Tr("Fond suivant"), "Next wallpaper") == 0, "anglais : texte traduit");
    Check(std::strcmp(Tr("Texte jamais traduit 123"), "Texte jamais traduit 123") == 0,
          "texte absent de la table : affiche en francais");
    Check(std::string(Tr("Fond suivant##barre")) == "Next wallpaper##barre", "identifiant ImGui ## conserve");
    Check(Tr("Fond suivant##barre") == Tr("Fond suivant##barre"), "chaine composee stable (meme pointeur)");
    Check(TrFormat("Prochain changement dans {:.0f} min", 12.0) == "Next change in 12 min", "TrFormat traduit puis formate");
    Check(TrW(L"Fond suivant") == L"Next wallpaper", "TrW (UTF-16)");

    i18n::SetLanguage("auto");
    Check(i18n::Current() == i18n::SystemLanguage(), "auto : langue de Windows");
    i18n::SetLanguage("de");
    Check(i18n::Current() == i18n::SystemLanguage(), "valeur inconnue : langue de Windows");

    // Table : cles uniques, champs de format identiques, memes \n et memes ## dans les deux langues.
    std::set<std::string_view> keys;
    int duplicates = 0;
    int formatMismatch = 0;
    int otherMismatch = 0;
    int empty = 0;
    for (const auto& entry : kTable) {
        if (!keys.insert(entry.french).second) {
            ++duplicates;
            std::printf("    double : %s\n", entry.french);
        }
        if (!*entry.english) {
            ++empty;
        }
        if (Placeholders(entry.french) != Placeholders(entry.english)) {
            ++formatMismatch;
            std::printf("    format different : %s\n", entry.french);
        }
        if (Count(entry.french, "\n") != Count(entry.english, "\n") || Count(entry.french, "##") != Count(entry.english, "##") ||
            Count(entry.french, "%") != Count(entry.english, "%")) {
            ++otherMismatch;
            std::printf("    \\n, ## ou %% different : %s\n", entry.french);
        }
    }
    Check(std::size(kTable) > 250, "table anglaise fournie (> 250 entrees)");
    Check(duplicates == 0, "aucune cle en double");
    Check(empty == 0, "aucune traduction vide");
    Check(formatMismatch == 0, "memes champs {} dans les deux langues (pas de std::format_error)");
    Check(otherMismatch == 0, "memes retours a la ligne, ## et % dans les deux langues");

    i18n::SetLanguage("fr");
}
