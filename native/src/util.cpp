#include "util.h"

#include <cwctype>

namespace cp {

std::wstring BBConfigDirectory() {
    const std::wstring custom = GetEnv(L"BB_DATA_DIR");
    return custom.empty() ? JoinPath(HomeDirectory(), L".bb") : custom;
}

std::wstring JoinPath(std::wstring_view base, std::wstring_view leaf) {
    if (base.empty()) {
        return std::wstring(leaf);
    }
    std::wstring result(base);
    if (result.back() != L'\\' && result.back() != L'/') {
        result.push_back(kPathSeparator);
    }
    result.append(leaf);
    return result;
}

std::wstring FileNameOf(std::wstring_view path) {
    const size_t slash = path.find_last_of(L"\\/");
    return std::wstring(slash == std::wstring_view::npos ? path : path.substr(slash + 1));
}

bool StartsWith(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool StartsWith(std::wstring_view text, std::wstring_view prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

std::wstring ToLower(std::wstring_view text) {
    std::wstring result(text);
    for (wchar_t& c : result) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return result;
}

}
