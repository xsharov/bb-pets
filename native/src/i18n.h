#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace cp {

enum class Language : uint8_t { English, Russian };

struct Strings {
    const wchar_t* untitled;
    const wchar_t* working;
    const wchar_t* starting;
    const wchar_t* stopping;
    const wchar_t* runningCommand;
    const wchar_t* agent;
    const wchar_t* planning;
    const wchar_t* queued;
    const wchar_t* workflow;
    const wchar_t* waitingForHost;
    const wchar_t* readyFallback;
    const wchar_t* needsInputFallback;
    const wchar_t* failedFallback;
    const wchar_t* greetingTitle;
    const wchar_t* greetingBody;
    const wchar_t* menuPet;
    const wchar_t* menuNoPets;
    const wchar_t* menuV2Plus;
    const wchar_t* noPlusPets;
    const wchar_t* menuSize;
    const wchar_t* sizeSmall;
    const wchar_t* sizeMedium;
    const wchar_t* sizeLarge;
    const wchar_t* sizeHuge;
    const wchar_t* menuShowActivity;
    const wchar_t* menuShowDotsButton;
    const wchar_t* menuDictateInDots;
    const wchar_t* menuLookAtCursor;
    const wchar_t* menuFollowHarness;
    const wchar_t* menuOpenBB;
    const wchar_t* menuOpenCodex;
    const wchar_t* codexUnavailable;
    const wchar_t* menuOpenPetsFolder;
    const wchar_t* menuPetsFolder;
    const wchar_t* menuLanguage;
    const wchar_t* menuHide;
    const wchar_t* menuClose;
    const wchar_t* menuOpenSession;
    const wchar_t* menuDismiss;
    const wchar_t* menuMute;
    const wchar_t* menuUnmuteAll;
    const wchar_t* trayShow;
    const wchar_t* menuShowTitles;
    const wchar_t* menuTheme;
    const wchar_t* menuSystem;
    const wchar_t* menuLight;
    const wchar_t* menuDark;
    const wchar_t* serviceFailed;
    const wchar_t* codecMissing;
    const wchar_t* spriteFailed;
};

void SetLanguage(Language language);
Language CurrentLanguage();
Language SystemLanguage();
const Strings& Text();
std::wstring Format(std::wstring_view pattern, std::wstring_view value);
std::wstring DescribeActivity(std::string_view activity);

}
