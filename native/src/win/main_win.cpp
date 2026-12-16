#include "app.h"
#include "edition.h"

#include <objbase.h>
#include <windows.h>

#include <cwchar>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
    if (std::wcscmp(args, cp::kStandalone ? L"" : L"--plugin") != 0) {
        return 2;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    int exitCode = 0;
    {
        cp::App app;
        exitCode = app.Run();
    }
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    return exitCode;
}
