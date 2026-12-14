#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace comp {
enum class Language { English, SimplifiedChinese };
Language language();
void setLanguage(Language value);
Language systemLanguage();
const char* languageCode(Language value);
bool parseLanguage(const std::string& code,Language& value);
Language loadLanguage(const std::filesystem::path& path,Language fallback);
bool saveLanguage(const std::filesystem::path& path,Language value);
const wchar_t* tr(const wchar_t* english);
std::wstring translatedError(const std::string& diagnostic);
bool validTranslations();
}
