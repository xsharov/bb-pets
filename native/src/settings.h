#pragma once

#include "geometry.h"
#include "overlay_sizing.h"
#include "tray_placement.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace cp {

struct SavedPosition {
    std::wstring monitorKey;
    PointI anchor = {};
};

struct Settings {
    std::wstring petKey;
    std::wstring otherModePetKey;
    bool v2Plus = false;
    std::wstring petsFolder = L"auto";
    std::wstring otherModePetsFolder = L"auto";
    int mascotWidth = metrics::kDefaultMascotWidth;
    OverlaySizing sizing;
    bool showActivity = true;
    TrayPlacement trayPlacement = TrayPlacement::Auto;
    bool showDotsButton = false;
    bool dictateInDots = false;
    bool showTitles = true;
    bool lookAtCursor = true;
    std::wstring language = L"auto";
    std::wstring theme = L"auto";
    std::wstring hotkey = L"Ctrl+Alt+P";
    std::wstring lastMonitorKey;
    std::vector<SavedPosition> positions;
    std::vector<std::wstring> greetedPets;
    std::vector<std::pair<std::string, std::string>> dismissed;
    std::set<std::string> muted;
    bool existed = false;

    void ToggleV2Plus() {
        v2Plus = !v2Plus;
        petKey.swap(otherModePetKey);
        petsFolder.swap(otherModePetsFolder);
    }
};

std::wstring SettingsPath();
Settings LoadSettings();
bool SaveSettings(const Settings& settings);

const SavedPosition* FindPosition(const Settings& settings, const std::wstring& monitorKey);
void StorePosition(Settings& settings, const std::wstring& monitorKey, PointI anchor);
bool IsDismissed(const Settings& settings, const std::string& id, const std::string& turnKey);
void Dismiss(Settings& settings, const std::string& id, const std::string& turnKey);

}
