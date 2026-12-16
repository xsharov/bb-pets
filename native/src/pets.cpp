#include "pets.h"

#include "channel.h"
#include "edition.h"
#include "json.h"
#include "renderer.h"
#include "settings.h"
#include "util.h"

#include <algorithm>
#include <charconv>

namespace cp {

namespace {

std::wstring CodexHome() {
    const std::wstring custom = GetEnv(L"CODEX_HOME");
    if (!custom.empty()) {
        return custom;
    }
    return JoinPath(HomeDirectory(), L".codex");
}

bool LoadPet(const std::wstring& directory, const std::wstring& folderName, PetSource source, const Renderer& graphics, PetInfo& pet) {
    std::string manifestText;
    Json manifest;
    if (ReadWholeFile(JoinPath(directory, L"pet.json"), manifestText, 1u << 20)) {
        ParseJson(manifestText, manifest);
    }
    std::wstring sheetName = Widen(manifest["spritesheetPath"].str());
    if (sheetName.starts_with(L'/') || sheetName.starts_with(L'\\') || sheetName.find_first_of(L":\0", 0, 2) != std::wstring::npos ||
        sheetName.find(L"..") != std::wstring::npos) {
        return false;
    }
    if (sheetName.empty()) {
        sheetName = L"spritesheet.webp";
    }
    if (manifest["spriteVersion"].str() == "v2-plus") {
        pet.spriteVersion = SpriteVersion::V2Plus;
    } else if (manifest["spriteVersionNumber"].integer(1) >= 2) {
        pet.spriteVersion = SpriteVersion::V2;
    }
    pet.spritesheet = JoinPath(directory, sheetName);
    const std::wstring png = JoinPath(directory, L"spritesheet.png");
    auto layout = graphics.InspectSpritesheet(pet.spritesheet, pet.spriteVersion);
    if (ToLower(png) != ToLower(pet.spritesheet) && FileExists(png)) {
        const auto fallback = graphics.InspectSpritesheet(png, pet.spriteVersion);
        if (!layout && fallback) {
            layout = fallback;
            pet.spritesheet = png;
        } else if (layout && fallback && fallback->version == layout->version) {
            pet.fallbackSpritesheet = png;
        }
    }
    if (!layout) return false;
    pet.spriteVersion = layout->version;
    pet.key = std::wstring(PetSourceKey(source)) + L":" + folderName;
    pet.directory = directory;
    pet.id = Widen(manifest["id"].str());
    pet.displayName = Widen(manifest["displayName"].str());
    if (pet.displayName.empty()) {
        pet.displayName = pet.id.empty() ? folderName : pet.id;
    }
    pet.description = Widen(manifest["description"].str());
    pet.animationDurationMs = manifest["animationDurationMs"].integer(kDefaultPlusDurationMs);
    pet.defaultOnFirstLaunch = source == PetSource::Builtin && manifest["defaultOnFirstLaunch"].boolean();
    return true;
}

std::string_view Trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

bool ReadTomlValue(std::string_view config, std::string_view key, std::string& value) {
    size_t start = 0;
    while (start < config.size()) {
        size_t end = config.find('\n', start);
        if (end == std::string_view::npos) {
            end = config.size();
        }
        std::string_view line = Trim(config.substr(start, end - start));
        start = end + 1;
        if (!StartsWith(line, key)) {
            continue;
        }
        line = Trim(line.substr(key.size()));
        if (line.empty() || line.front() != '=') {
            continue;
        }
        line = Trim(line.substr(1));
        if (!line.empty() && (line.front() == '"' || line.front() == '\'')) {
            const char quote = line.front();
            const size_t close = line.find(quote, 1);
            if (close == std::string_view::npos) {
                return false;
            }
            value.assign(line.substr(1, close - 1));
            return true;
        }
        const size_t comment = line.find('#');
        value.assign(Trim(line.substr(0, comment)));
        return true;
    }
    return false;
}

std::wstring ResolveCloudPetId(const std::string& cloudId) {
    std::string stateText;
    if (!ReadWholeFile(JoinPath(CodexHome(), L".codex-global-state.json"), stateText, 32u << 20)) {
        return {};
    }
    Json state;
    if (!ParseJson(stateText, state)) {
        return {};
    }
    const Json& migrated = state["electron-persisted-atom-state"]["migrated-cloud-pet-ids-v1"];
    for (const Json::Member& account : migrated.members()) {
        for (const Json::Member& mapping : account.second.members()) {
            if (mapping.second.str() == cloudId && StartsWith(mapping.first, "custom:")) {
                return L"codex:" + Widen(mapping.first.substr(7));
            }
        }
    }
    return {};
}

}

std::wstring PetFolder(PetSource source) {
    switch (source) {
    case PetSource::Codex:
        return JoinPath(CodexHome(), L"pets");
    case PetSource::Claude: {
        const auto custom = GetEnv(L"CLAUDE_CONFIG_DIR");
        return JoinPath(custom.empty() ? JoinPath(HomeDirectory(), L".claude") : custom, L"pets");
    }
    case PetSource::Builtin:
        return kStandalone ? JoinPath(CodexResources(), L"pets") : GetEnv(L"BB_PETS_BUILTINS");
    default:
        return JoinPath(BBConfigDirectory(), L"pets");
    }
}

const wchar_t* PetSourceKey(PetSource source) {
    switch (source) {
    case PetSource::Codex: return L"codex";
    case PetSource::Claude: return L"claude";
    case PetSource::Builtin: return L"builtin";
    default: return L"bb";
    }
}

namespace {

std::vector<PetInfo> ReadFolder(const Renderer& graphics, PetSource source, bool v2Plus) {
    std::vector<PetInfo> pets;
    const std::wstring root = PetFolder(source);
    if (DirectoryExists(root)) {
        for (const std::wstring& folder : ListDirectories(root)) {
            PetInfo pet;
            if (LoadPet(JoinPath(root, folder), folder, source, graphics, pet) && (pet.spriteVersion == SpriteVersion::V2Plus) == v2Plus) {
                pets.push_back(std::move(pet));
            }
        }
    }
    std::sort(pets.begin(), pets.end(), [](const PetInfo& a, const PetInfo& b) {
        return ToLower(a.displayName) < ToLower(b.displayName);
    });
    return pets;
}

}

PetCatalog DiscoverPets(const Renderer& graphics, const Settings& settings, bool countFolders) {
    PetCatalog catalog;
    const bool automatic = settings.petsFolder == L"auto";
    for (const auto source : {PetSource::BB, PetSource::Codex, PetSource::Claude}) {
        const bool selected = settings.petsFolder == PetSourceKey(source);
        const bool preferred = automatic && StartsWith(settings.petKey, std::wstring(PetSourceKey(source)) + L":");
        const bool first = automatic && catalog.pets.empty();
        if (!selected && !preferred && !first && !countFolders) continue;
        auto pets = ReadFolder(graphics, source, settings.v2Plus);
        catalog.counts[static_cast<size_t>(source)] = pets.size();
        if (selected || (first && !pets.empty()) || (preferred && FindPet(pets, settings.petKey))) {
            catalog.source = source;
            catalog.pets = std::move(pets);
        }
    }
    auto builtins = ReadFolder(graphics, PetSource::Builtin, settings.v2Plus);
    for (auto& pet : builtins) catalog.pets.push_back(std::move(pet));
    std::stable_partition(catalog.pets.begin(), catalog.pets.end(), [](const PetInfo& pet) { return pet.defaultOnFirstLaunch; });
    return catalog;
}

const PetInfo* FindPet(const std::vector<PetInfo>& pets, const std::wstring& key) {
    for (const PetInfo& pet : pets) {
        if (pet.key == key) {
            return &pet;
        }
    }
    return nullptr;
}

CodexPetPreference ReadCodexPetPreference() {
    CodexPetPreference preference;
    std::string config;
    if (!ReadWholeFile(JoinPath(CodexHome(), L"config.toml"), config, 4u << 20)) {
        return preference;
    }
    std::string width;
    if (ReadTomlValue(config, "avatar-overlay-mascot-width-px", width)) {
        int parsed = 0;
        const auto result = std::from_chars(width.data(), width.data() + width.size(), parsed);
        if (result.ec == std::errc()) {
            preference.mascotWidth = parsed;
        }
    }
    std::string selected;
    if (!ReadTomlValue(config, "selected-avatar-id", selected)) {
        return preference;
    }
    if (StartsWith(selected, "custom:")) {
        preference.petKey = L"codex:" + Widen(selected.substr(7));
    } else if (StartsWith(selected, "pet_")) {
        preference.petKey = ResolveCloudPetId(selected);
    }
    return preference;
}

}
