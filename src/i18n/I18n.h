#pragma once

#include <format>
#include <string>
#include <string_view>

namespace lwe {

// Traduction de l'interface. La chaine francaise sert de cle (le code reste lisible) ; la table anglaise est
// dans English.inc. Une cle absente s'affiche telle quelle (en francais). Les suffixes d'identifiant ImGui
// ("Texte##id") sont conserves.
enum class Language : uint8_t { French, English };

namespace i18n {
// "auto" (langue de Windows), "fr" ou "en".
void SetLanguage(std::string_view setting);
Language Current() noexcept;
Language SystemLanguage();
}  // namespace i18n

const char* Tr(const char* french);
std::wstring TrW(const wchar_t* french);

template <class... Args>
std::string TrFormat(const char* french, const Args&... args) {
    return std::vformat(Tr(french), std::make_format_args(args...));
}

template <class... Args>
std::wstring TrFormatW(const wchar_t* french, const Args&... args) {
    return std::vformat(TrW(french), std::make_wformat_args(args...));
}

}  // namespace lwe
