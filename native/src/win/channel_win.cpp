#include "channel.h"

#include "util.h"

#include <windows.h>
#include <wrl/wrappers/corewrappers.h>

namespace cp {

namespace {

using Handle = Microsoft::WRL::Wrappers::FileHandle;

bool MakePipe(Handle& reader, Handle& writer, bool parentReads) {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    if (!CreatePipe(reader.GetAddressOf(), writer.GetAddressOf(), &security, 0)) return false;
    return SetHandleInformation(parentReads ? reader.Get() : writer.Get(), HANDLE_FLAG_INHERIT, 0) != FALSE;
}

}

std::wstring CodexResources() {
    std::wstring path(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!size || size >= path.size()) return {};
    path.resize(size);
    return JoinPath(path.substr(0, path.find_last_of(L'\\')), L"resources");
}

SessionChannel::SessionChannel() : input(GetStdHandle(STD_INPUT_HANDLE)), output(GetStdHandle(STD_OUTPUT_HANDLE)) {}

SessionChannel::~SessionChannel() {
    if (!process_) return;
    CloseHandle(output);
    CloseHandle(input);
    if (WaitForSingleObject(process_, 2000) == WAIT_TIMEOUT) TerminateProcess(process_, 1);
    CloseHandle(process_);
}

bool SessionChannel::StartCodex() {
    const auto resources = CodexResources();
    const auto node = JoinPath(resources, L"node.exe");
    const auto script = JoinPath(resources, L"service\\standalone.ts");
    if (resources.empty() || !FileExists(node) || !FileExists(script)) return false;
    Handle reader, writer, childReader, childWriter;
    if (!MakePipe(reader, childWriter, true) || !MakePipe(childReader, writer, false)) return false;

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = childReader.Get();
    startup.hStdOutput = childWriter.Get();
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process{};
    auto command = L"\"" + node + L"\" --no-warnings \"" + script + L"\"";
    if (!CreateProcessW(node.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                        resources.c_str(), &startup, &process)) return false;
    CloseHandle(process.hThread);
    process_ = process.hProcess;
    input = reader.Detach();
    output = writer.Detach();
    return true;
}

}
