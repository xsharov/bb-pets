#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

namespace cp {

inline constexpr wchar_t kOverlayWindowClass[] = L"BBPetsOverlay";

std::wstring KnownFolderPath(const GUID& folderId);
int64_t FileTimeToUnixMs(const FILETIME& fileTime);

}
