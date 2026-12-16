#pragma once

#include "animation.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

class Renderer;

struct PetInfo {
    std::wstring key;
    std::wstring directory;
    std::wstring id;
    std::wstring displayName;
    std::wstring description;
    std::wstring spritesheet;
    std::wstring fallbackSpritesheet;
    SpriteVersion spriteVersion = SpriteVersion::V1;
    int64_t animationDurationMs = kDefaultPlusDurationMs;
    bool defaultOnFirstLaunch = false;
};

enum class PetSource : uint8_t { BB, Codex, Claude, Builtin };

struct PetCatalog {
    PetSource source = PetSource::BB;
    std::vector<PetInfo> pets;
    std::array<size_t, 3> counts = {};
};

struct CodexPetPreference {
    std::wstring petKey;
    int mascotWidth = 0;
};

std::wstring PetFolder(PetSource source);
const wchar_t* PetSourceKey(PetSource source);
PetCatalog DiscoverPets(const Renderer& graphics, const std::wstring& folder, bool v2Plus, bool countFolders = false);
std::wstring PetFolderName(const std::wstring& key);
const PetInfo* FindPet(const std::vector<PetInfo>& pets, const std::wstring& key);
CodexPetPreference ReadCodexPetPreference();

}
