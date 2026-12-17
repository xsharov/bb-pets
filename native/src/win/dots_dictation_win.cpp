#include "dots_dictation.h"

#include "log.h"

#include <windows.h>
#include <appmodel.h>
#include <ole2.h>
#include <UIAutomation.h>
#include <wrl/client.h>

#include <string>

namespace cp {

namespace {

using Microsoft::WRL::ComPtr;
using Element = ComPtr<IUIAutomationElement>;

bool IsCodexWindow(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t family[PACKAGE_FAMILY_NAME_MAX_LENGTH]{};
    UINT32 length = ARRAYSIZE(family);
    const LONG result = GetPackageFamilyName(process, &length, family);
    CloseHandle(process);
    return result == ERROR_SUCCESS && std::wstring_view(family) == L"OpenAI.Codex_2p2nqsd0c76g0";
}

bool IsStartButton(IUIAutomationElement* button) {
    BSTR name = nullptr;
    button->get_CurrentName(&name);
    const bool match = name && IsDictateButton(name);
    SysFreeString(name);
    BOOL enabled = FALSE;
    BOOL offscreen = TRUE;
    return match && SUCCEEDED(button->get_CurrentIsEnabled(&enabled)) && enabled &&
           SUCCEEDED(button->get_CurrentIsOffscreen(&offscreen)) && !offscreen;
}

Element DotsFooter(IUIAutomation* automation, HWND window) {
    Element root;
    if (FAILED(automation->ElementFromHandle(window, &root)) || !root) return {};
    VARIANT value{};
    value.vt = VT_BOOL;
    value.boolVal = VARIANT_TRUE;
    ComPtr<IUIAutomationCondition> focus;
    if (FAILED(automation->CreatePropertyCondition(UIA_HasKeyboardFocusPropertyId, value, &focus))) return {};
    Element node;
    if (FAILED(root->FindFirst(TreeScope_Descendants, focus.Get(), &node)) || !node) return {};
    CONTROLTYPEID type = 0;
    if (FAILED(node->get_CurrentControlType(&type)) || type != UIA_EditControlTypeId) return {};
    ComPtr<IUIAutomationTreeWalker> walker;
    if (FAILED(automation->get_RawViewWalker(&walker))) return {};
    Element footer;
    for (int i = 0; i < 20 && node; ++i) {
        BSTR className = nullptr;
        node->get_CurrentClassName(&className);
        if (className) {
            const std::wstring_view css(className);
            if (HasClassToken(css, L"conversation-footer")) footer = node;
            const bool embedded = HasClassToken(css, L"messaging-root") && HasClassToken(css, L"messaging-embedded");
            SysFreeString(className);
            if (embedded) return footer;
        }
        Element parent;
        if (FAILED(walker->GetParentElement(node.Get(), &parent))) return {};
        node = std::move(parent);
    }
    return {};
}

Element StartButton(IUIAutomation* automation, IUIAutomationElement* footer) {
    VARIANT value{};
    value.vt = VT_I4;
    value.lVal = UIA_ButtonControlTypeId;
    ComPtr<IUIAutomationCondition> buttons;
    if (FAILED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId, value, &buttons))) return {};
    ComPtr<IUIAutomationElementArray> controls;
    if (FAILED(footer->FindAll(TreeScope_Descendants, buttons.Get(), &controls)) || !controls) return {};
    int count = 0;
    controls->get_Length(&count);
    for (int i = 0; i < count; ++i) {
        Element button;
        if (SUCCEEDED(controls->GetElement(i, &button)) && button && IsStartButton(button.Get())) return button;
    }
    return {};
}

}

void DotsDictation::Run() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return;
    ComPtr<IUIAutomation> automation;
    if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation)))) {
        HWND target = nullptr;
        while (Pending()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            const HWND window = GetForegroundWindow();
            if (target && window != target) break;
            if (!window || !IsCodexWindow(window)) continue;
            target = window;
            const auto footer = DotsFooter(automation.Get(), window);
            if (!footer) continue;
            const auto button = StartButton(automation.Get(), footer.Get());
            if (!button) break;
            ComPtr<IUIAutomationInvokePattern> invoke;
            if (FAILED(button->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&invoke))) || !invoke) break;
            if (IsStartButton(button.Get()) && Pending() && GetForegroundWindow() == target) {
                LogLine(SUCCEEDED(invoke->Invoke()) ? "Dots dictation requested" : "Dots dictation unavailable");
            }
            break;
        }
    }
    automation.Reset();
    CoUninitialize();
}

}
