#include "startup.h"

#include "edition.h"
#include "util.h"
#include "win/win_util.h"

#include <shlobj.h>
#include <wrl/client.h>

namespace cp {

namespace {

using Microsoft::WRL::ComPtr;

std::wstring LoginTarget() {
    if constexpr (kStandalone) {
        std::wstring path(32768, L'\0');
        const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!size || size >= path.size()) return {};
        path.resize(size);
        return path;
    }
    const auto host = GetEnv(L"BB_PETS_DESKTOP_EXE");
    const auto name = ToLower(FileNameOf(host));
    if ((name == L"bb.exe" || name == L"bb nightly.exe") && FileExists(host)) return host;
    for (const auto& folder : {FOLDERID_UserProgramFiles, FOLDERID_ProgramFiles}) {
        const auto root = KnownFolderPath(folder);
        if (root.empty()) continue;
        for (const auto* relative : {L"bb\\bb.exe", L"bb nightly\\bb nightly.exe"}) {
            const auto path = JoinPath(root, relative);
            if (FileExists(path)) return path;
        }
    }
    return {};
}

std::wstring ReadTarget(const std::wstring& path) {
    ComPtr<IShellLinkW> link;
    ComPtr<IPersistFile> file;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
        FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(), STGM_READ))) return {};
    wchar_t description[128]{};
    wchar_t target[MAX_PATH]{};
    if (FAILED(link->GetDescription(description, 128)) || std::wstring_view(description) != kAppName ||
        FAILED(link->GetPath(target, MAX_PATH, nullptr, SLGP_RAWPATH))) return {};
    return target;
}

}

StartupEntry LoginItem() {
    const auto folder = KnownFolderPath(FOLDERID_Startup);
    if (folder.empty()) return {};
    return {JoinPath(folder, std::wstring(kAppName) + L".lnk"), LoginTarget()};
}

bool StartupEntry::Enabled() const {
    if (!FileExists(path)) return false;
    const auto installed = ReadTarget(path);
    return !installed.empty() && (target.empty() || _wcsicmp(installed.c_str(), target.c_str()) == 0);
}

bool StartupEntry::SetEnabled(bool enabled) const {
    if (path.empty()) return false;
    const bool exists = FileExists(path);
    if (exists && ReadTarget(path).empty()) return false;
    if (!enabled) return !exists || DeleteFileW(path.c_str());
    if (!FileExists(target) || target.size() >= MAX_PATH) return false;
    ComPtr<IShellLinkW> link;
    ComPtr<IPersistFile> file;
    return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) &&
           SUCCEEDED(link->SetPath(target.c_str())) && SUCCEEDED(link->SetDescription(kAppName)) &&
           SUCCEEDED(link->SetWorkingDirectory(target.substr(0, target.find_last_of(L'\\')).c_str())) &&
           SUCCEEDED(link.As(&file)) && SUCCEEDED(file->Save(path.c_str(), TRUE)) && Enabled();
}

}
