#include "startup.h"
#include "util.h"

#include <filesystem>
#include <iostream>

#ifdef _WIN32
#include <objbase.h>
#endif

namespace fs = std::filesystem;

bool CheckStartup(const std::wstring& folder) {
    const auto name = cp::FileNameOf(cp::LoginItem().path);
    if (name.empty()) return false;
    const auto first = cp::JoinPath(folder, L"Pet \u0410.exe");
    const auto next = cp::JoinPath(folder, L"Pet B.exe");
    const auto file = cp::JoinPath(folder, name);
    cp::StartupEntry item{file, first};
    if (item.Enabled() || item.SetEnabled(true) || cp::FileExists(file)) return false;
    if (!cp::WriteFileAtomically(first, "one") || !cp::WriteFileAtomically(next, "two")) return false;
    if (!item.SetEnabled(true) || !item.Enabled() || !item.SetEnabled(true)) return false;
    cp::StartupEntry moved{file, next};
    if (moved.Enabled() || !moved.SetEnabled(true) || !moved.Enabled() || item.Enabled()) return false;
    if (!moved.SetEnabled(false) || moved.Enabled() || cp::FileExists(file) || !moved.SetEnabled(false)) return false;
    if (!cp::WriteFileAtomically(file, "unrelated")) return false;
    std::string contents;
    return !item.Enabled() && !item.SetEnabled(true) && !item.SetEnabled(false) &&
           cp::ReadWholeFile(file, contents) && contents == "unrelated";
}

int main() {
#ifdef _WIN32
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
#endif
    const auto folder = fs::temp_directory_path() / ("pets startup " + std::to_string(cp::UnixNowMs()));
    if (!fs::create_directory(folder)) return 1;
#ifdef _WIN32
    const bool ok = CheckStartup(folder.wstring());
    CoUninitialize();
#else
    const bool ok = CheckStartup(cp::Widen(folder.string()));
#endif
    fs::remove_all(folder);
    if (!ok) std::cerr << "Startup entry round trip failed\n";
    return ok ? 0 : 1;
}
