#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace lwe {

// User interface translation. The English text is the key (the code stays readable); the French table lives in
// French.inc. A key missing from the table is shown as is (in English). ImGui identifier suffixes ("Text##id")
// are preserved.
enum class Language : uint8_t { English, French };

namespace i18n {
// "auto" (Windows display language), "fr" or "en".
void SetLanguage(std::string_view setting);
Language Current() noexcept;
Language SystemLanguage();
}  // namespace i18n

const char* Tr(const char* english);
std::wstring TrW(const wchar_t* english);

template <class... Args>
std::string TrFormat(const char* english, const Args&... args) {
    return std::vformat(Tr(english), std::make_format_args(args...));
}

template <class... Args>
std::wstring TrFormatW(const wchar_t* english, const Args&... args) {
    return std::vformat(TrW(english), std::make_wformat_args(args...));
}

// Translates text built at run time (titles of the bundled wallpapers, shader parameter labels...).
inline std::string TrText(const std::string& english) {
    return Tr(english.c_str());
}

}  // namespace lwe
