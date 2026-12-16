#pragma once

#include "version.h"

namespace cp {

inline constexpr bool kStandalone = BB_PETS_STANDALONE;
inline constexpr auto kAppName = kStandalone ? L"Codex Pets" : L"BB Pets";
inline constexpr auto kAppFolder = kStandalone ? L"CodexPets" : L"BBPets";

}
