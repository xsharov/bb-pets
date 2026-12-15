#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cp {

#if defined(_WIN32)
inline constexpr wchar_t kPathSeparator = L'\\';
#else
inline constexpr wchar_t kPathSeparator = L'/';
#endif

std::wstring Widen(std::string_view text);
std::string Narrow(std::wstring_view text);

std::wstring GetEnv(const wchar_t* name);
std::wstring HomeDirectory();
std::wstring BBConfigDirectory();
std::wstring AppDataDirectory();

std::wstring JoinPath(std::wstring_view base, std::wstring_view leaf);
std::wstring FileNameOf(std::wstring_view path);
bool FileExists(const std::wstring& path);
bool DirectoryExists(const std::wstring& path);
bool EnsureDirectory(const std::wstring& path);
std::vector<std::wstring> ListDirectories(const std::wstring& directory);
bool ReadWholeFile(const std::wstring& path, std::string& out, size_t limit = size_t{64} << 20);
bool WriteFileAtomically(const std::wstring& path, std::string_view data);
bool AppendToFile(const std::wstring& path, std::string_view data);

int64_t UnixNowMs();
double MonotonicMs();
std::string LocalTimeStamp();

bool StartsWith(std::string_view text, std::string_view prefix);
bool StartsWith(std::wstring_view text, std::wstring_view prefix);
std::wstring ToLower(std::wstring_view text);

}
