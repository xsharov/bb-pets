#include "app.h"

#include "edition.h"
#include "i18n.h"
#include "log.h"
#include "util.h"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <iterator>

namespace cp {

namespace {

constexpr uint32_t kExpiryTimer = 10;
constexpr uint32_t kSaveTimer = 11;
constexpr uint32_t kTopmostTimer = 12;
constexpr int kGreetingLifetimeMs = 8000;

#if defined(_WIN32)
constexpr wchar_t kGraphicsFailed[] = L"Direct2D initialization failed.";
#else
constexpr wchar_t kGraphicsFailed[] = L"Graphics initialization failed.";
#endif

enum Command : uint32_t {
    kCommandPetBase = 1000,
    kCommandSizeBase = 1500,
    kCommandShowActivity = 1600,
    kCommandLookAtCursor,
    kCommandOpenBB,
    kCommandOpenPetsFolder,
    kCommandHide,
    kCommandClose,
    kCommandLanguageSystem,
    kCommandLanguageEnglish,
    kCommandLanguageRussian,
    kCommandOpenSession,
    kCommandDismiss,
    kCommandMute,
    kCommandUnmuteAll,
    kCommandTrayShow,
    kCommandPetsBB,
    kCommandPetsClaude,
    kCommandPetsCodex,
    kCommandFollowBB,
    kCommandFollowCodex,
    kCommandOpenCodex,
    kCommandShowTitles,
    kCommandThemeSystem,
    kCommandThemeLight,
    kCommandThemeDark,
    kCommandV2Plus,
    kCommandShowDotsButton,
    kCommandDictateInDots,
};

constexpr int kSizes[] = {80, 112, 160, 224};

int NearestSizeIndex(int width) {
    int best = 0;
    for (int i = 1; i < static_cast<int>(std::size(kSizes)); ++i) {
        if (std::abs(kSizes[i] - width) < std::abs(kSizes[best] - width)) {
            best = i;
        }
    }
    return best;
}

bool Activates(uint32_t command) {
    return command == kCommandOpenBB || command == kCommandOpenCodex || command == kCommandOpenPetsFolder || command == kCommandOpenSession || command == kCommandClose;
}

MenuItem Item(uint32_t command, std::wstring label, bool checked = false) {
    MenuItem item;
    item.command = command;
    item.label = std::move(label);
    item.checked = checked;
    item.activates = Activates(command);
    return item;
}

MenuItem Separator() {
    MenuItem item;
    item.kind = MenuItem::Kind::Separator;
    return item;
}

MenuItem Submenu(std::wstring label) {
    MenuItem item;
    item.kind = MenuItem::Kind::Submenu;
    item.label = std::move(label);
    return item;
}

}

App::App() : platform_(*this), harnesses_{!kStandalone, kStandalone} {}

int App::Run() {
    if (!Initialize()) {
        return 1;
    }
    platform_.Run();
    Shutdown();
    return 0;
}

bool App::Initialize() {
    InitializeSettings();
    ApplyLanguage();
    OverlayCallbacks callbacks;
    callbacks.openNotice = [this](const Notice& notice) { OpenNotice(notice); };
    callbacks.dismissNotice = [this](const Notice& notice) { DismissNotice(notice); };
    callbacks.noticeMenu = [this](const Notice& notice, PointI screen) { ShowNoticeMenu(notice, screen); };
    callbacks.contextMenu = [this](PointI screen) { ShowContextMenu(screen); };
    callbacks.mascotClicked = [this] { ActivatePrimary(); };
    callbacks.shortcutClicked = [this](ToolbarButton button) {
        if (button == ToolbarButton::Dots && harnesses_.codex && settings_.showDotsButton) {
            if (OpenCodex(L"dots") && settings_.dictateInDots) dotsDictation_.Start();
        } else if (button == ToolbarButton::NewCodex && harnesses_.codex) {
            OpenCodex(L"threads/new");
        } else if (button == ToolbarButton::NewBB && harnesses_.bb) {
            dotsDictation_.Cancel();
            platform_.ActivateBB();
            monitor_.NewThread();
        }
    };
    callbacks.activityVisibilityRequested = [this](bool visible) { SetActivityVisible(visible); };
    callbacks.positionChanged = [this](const std::wstring& monitorKey, PointI anchor) {
        StorePosition(settings_, monitorKey, anchor);
        ScheduleSave();
    };
    if (!overlay_.Create(std::move(callbacks))) {
        platform_.Alert(kGraphicsFailed, kAppName, AlertKind::Error);
        return false;
    }
    if (!platform_.Attach(overlay_.Window())) {
        return false;
    }
    ApplyTheme();
    overlay_.SetMascotWidth(settings_.mascotWidth);
    overlay_.SetActivityVisible(settings_.showActivity);
    overlay_.SetLookAtCursor(settings_.lookAtCursor);
    overlay_.PlaceInitial(settings_);
    if constexpr (kStandalone) overlay_.SetToolbar(harnesses_, settings_.showDotsButton);
    RefreshPets();
    RegisterToggleHotkey();
    ScheduleSave();
    if (!monitor_.Start([this] { platform_.PostSessionsChanged(); })) {
        if constexpr (kStandalone) platform_.Alert(Text().serviceFailed, kAppName, AlertKind::Error);
        return false;
    }
    if constexpr (kStandalone) monitor_.ShowTitles(settings_.showTitles);
    platform_.SetTimer(kTopmostTimer, 5000);
    ShowPet();
    RebuildNotices();
    return true;
}

void App::Shutdown() {
    monitor_.Stop();
    platform_.HideTray();
}

void App::InitializeSettings() {
    settings_ = LoadSettings();
    if constexpr (kStandalone) {
        settings_.petsFolder = L"codex";
        settings_.otherModePetsFolder = L"codex";
    }
    if (!settings_.existed) {
        const CodexPetPreference preference = ReadCodexPetPreference();
        if (!preference.petKey.empty()) {
            settings_.petKey = preference.petKey;
        }
        if (preference.mascotWidth > 0) {
            settings_.mascotWidth = preference.mascotWidth;
        }
    }
    settings_.mascotWidth = std::clamp(settings_.mascotWidth, kSizes[0], kSizes[std::size(kSizes) - 1]);
}

void App::ApplyLanguage() {
    if (settings_.language == L"en") {
        SetLanguage(Language::English);
    } else if (settings_.language == L"ru") {
        SetLanguage(Language::Russian);
    } else {
        SetLanguage(SystemLanguage());
    }
}

void App::ApplyTheme() {
    const bool dark = settings_.theme == L"dark" || (settings_.theme != L"light" && SystemUsesDarkTheme());
    ApplyMenuTheme(dark);
    overlay_.SetDarkTheme(dark);
}

void App::RegisterToggleHotkey() {
    if (hotkeyRegistered_) {
        platform_.UnregisterHotkey();
        hotkeyRegistered_ = false;
    }
    hotkeyRegistered_ = platform_.RegisterHotkey(settings_.hotkey);
}

void App::RefreshPets(bool openingMenu) {
    catalog_ = DiscoverPets(overlay_.Graphics(), settings_, openingMenu && !kStandalone);
    if (!openingMenu || !FindPet(catalog_.pets, activePetKey_)) {
        SelectPet(settings_.petKey);
    }
}

void App::SelectPet(const std::wstring& key, bool reportError) {
    Renderer& graphics = overlay_.Graphics();
    const auto* pet = catalog_.FirstAvailable(key, [&](const PetInfo& candidate) {
        std::wstring error;
        if (graphics.LoadSpritesheet(candidate.spritesheet, candidate.spriteVersion, error)) return true;
        if (!candidate.fallbackSpritesheet.empty()) {
            std::wstring fallbackError;
            if (graphics.LoadSpritesheet(candidate.fallbackSpritesheet, candidate.spriteVersion, fallbackError)) return true;
        }
        if (reportError && candidate.key == key) {
            const Strings& text = Text();
            const auto message = error == L"codec" ? std::wstring(text.codecMissing) : Format(text.spriteFailed, candidate.spritesheet);
            platform_.Alert(message, kAppName, AlertKind::Warning);
        }
        return false;
    });
    if (pet == nullptr) {
        graphics.UnloadSpritesheet();
        activePetKey_.clear();
        greeting_.reset();
        if (!settings_.petKey.empty()) {
            settings_.petKey.clear();
            ScheduleSave();
        }
        overlay_.PetChanged();
        RebuildNotices();
        return;
    }
    if (activePetKey_ != pet->key) greeting_.reset();
    activePetKey_ = pet->key;
    if (LogEnabled()) {
        const RectF& bounds = graphics.SpriteContentBounds();
        const auto& layout = graphics.SheetLayout();
        LogLine("pet " + Narrow(pet->key) + " rows=" + std::to_string(layout.Rows()) + " columns=" + std::to_string(layout.Columns()) +
                " bounds=" + std::to_string(bounds.left) + "," + std::to_string(bounds.top) + "," + std::to_string(bounds.right) + "," + std::to_string(bounds.bottom));
    }
    if (settings_.petKey != pet->key) {
        settings_.petKey = pet->key;
        ScheduleSave();
    }
    if (std::find(settings_.greetedPets.begin(), settings_.greetedPets.end(), pet->key) == settings_.greetedPets.end()) {
        greeting_ = Greeting{pet->displayName, UnixNowMs()};
        settings_.greetedPets.push_back(pet->key);
        ScheduleSave();
    }
    overlay_.PetChanged(pet->animationDurationMs);
    RebuildNotices();
}

void App::RebuildNotices() {
    const int64_t now = UnixNowMs();
    if (greeting_.has_value() && now >= greeting_->startedAtMs + kGreetingLifetimeMs) {
        greeting_.reset();
    }
    std::vector<Notice> notices = BuildNotices(sessions_, harnesses_, settings_, greeting_, now);
    const int64_t nextExpiry = NextExpiryMs(notices);
    const PetAnim anim = MascotAnimFor(notices);
    noticeCount_ = notices.size();
    overlay_.SetNotices(std::move(notices), anim);
    monitor_.Report(overlay_.IsShown(), noticeCount_, overlay_.Graphics().HasSprite());
    if (nextExpiry == LLONG_MAX) {
        platform_.KillTimer(kExpiryTimer);
        return;
    }
    const int64_t delay = std::clamp<int64_t>(nextExpiry - now + 50, 100, 60LL * 60 * 1000);
    platform_.SetTimer(kExpiryTimer, static_cast<uint32_t>(delay));
}

void App::ScheduleSave() {
    platform_.SetTimer(kSaveTimer, 800);
}

void App::SaveNow() {
    platform_.KillTimer(kSaveTimer);
    SaveSettings(settings_);
}

void App::OnSessionsChanged() {
    auto update = monitor_.TakeUpdate();
    if (update.closed) {
        if constexpr (kStandalone) {
            if (!quitting_) platform_.Alert(Text().serviceFailed, kAppName, AlertKind::Error);
        }
        Quit();
        return;
    }
    if constexpr (!kStandalone) {
        if (update.theme) {
            settings_.theme = *update.theme;
            ApplyTheme();
        }
        if (update.harnesses && *update.harnesses != harnesses_) {
            harnesses_ = *update.harnesses;
            if (!harnesses_.codex) dotsDictation_.Cancel();
            overlay_.SetToolbar(harnesses_, settings_.showDotsButton);
            if (!update.sessions) RebuildNotices();
        }
        if (update.toggleVisibility) {
            TogglePet();
        } else if (update.visible) {
            if (*update.visible) {
                ShowPet();
            } else {
                HidePet();
            }
        }
    }
    if (update.sessions) {
        for (auto& [id, key] : settings_.dismissed) {
            const auto prior = std::find_if(sessions_.begin(), sessions_.end(), [&](const SessionView& row) {
                return row.resumeKey == key && row.Key() == id;
            });
            if (prior == sessions_.end()) continue;
            for (const auto& next : *update.sessions) {
                if (next.harness == prior->harness && next.sessionId == prior->sessionId && next.hostId == prior->hostId &&
                    next.turnKey == prior->turnKey && next.resumeKey != key) {
                    key = next.resumeKey;
                    ScheduleSave();
                    break;
                }
            }
        }
        sessions_ = std::move(*update.sessions);
        RebuildNotices();
    }
}

void App::OnShowRequested() {
    ShowPet();
}

void App::OnHotkey() {
    TogglePet();
}

void App::OnThemeChanged() {
    ApplyTheme();
}

void App::OnTrayClicked() {
    ShowPet();
}

void App::OnTrayMenu() {
    ShowTrayMenu();
}

void App::OnSessionEnding() {
    SaveNow();
}

void App::OnCloseRequested() {
    Quit();
}

void App::OnTimer(uint32_t id) {
    switch (id) {
    case kExpiryTimer:
        platform_.KillTimer(kExpiryTimer);
        RebuildNotices();
        break;
    case kSaveTimer:
        SaveNow();
        break;
    case kTopmostTimer:
        if (overlay_.IsShown()) {
            overlay_.Window().EnsureTopmost();
        }
        break;
    default:
        break;
    }
}

void App::ActivatePrimary() {
    dotsDictation_.Cancel();
    if (harnesses_.bb) platform_.ActivateBB();
    else OpenCodex(L"launch");
}

bool App::OpenCodex(const std::wstring& route) {
    if (route != L"dots") dotsDictation_.Cancel();
    if (platform_.OpenCodex(route)) return true;
    platform_.Alert(Text().codexUnavailable, kAppName, AlertKind::Warning);
    return false;
}

void App::OpenNotice(const Notice& notice) {
    dotsDictation_.Cancel();
    if (notice.kind == NoticeKind::Greeting) {
        greeting_.reset();
        RebuildNotices();
        ActivatePrimary();
        return;
    }
    if (notice.harness == Harness::Codex && harnesses_.codex) {
        OpenCodex(Widen(CodexThreadRoute(notice.threadId, notice.hostId)));
    } else if (notice.harness == Harness::BB && harnesses_.bb) {
        platform_.ActivateBB();
        monitor_.Open(notice.threadId);
    }
}

void App::DismissNotice(const Notice& notice) {
    if (notice.kind == NoticeKind::Greeting) {
        greeting_.reset();
    } else {
        Dismiss(settings_, notice.id, notice.turnKey);
        ScheduleSave();
    }
    RebuildNotices();
}

void App::SetActivityVisible(bool visible) {
    settings_.showActivity = visible;
    overlay_.SetActivityVisible(visible);
    ScheduleSave();
}

void App::ShowPet() {
    overlay_.Show();
    platform_.HideTray();
    monitor_.Report(true, noticeCount_, overlay_.Graphics().HasSprite());
}

void App::HidePet() {
    dotsDictation_.Cancel();
    overlay_.Hide();
    platform_.ShowTray(kAppName);
    monitor_.Report(false, noticeCount_, overlay_.Graphics().HasSprite());
}

void App::TogglePet() {
    if (overlay_.IsShown()) {
        HidePet();
    } else {
        ShowPet();
    }
}

void App::Quit() {
    if (quitting_) {
        return;
    }
    quitting_ = true;
    dotsDictation_.Cancel();
    SaveNow();
    monitor_.Stop();
    platform_.HideTray();
    if (hotkeyRegistered_) {
        platform_.UnregisterHotkey();
        hotkeyRegistered_ = false;
    }
    platform_.Quit();
    overlay_.Destroy();
}

void App::ShowContextMenu(PointI screen) {
    RefreshPets(true);
    const Strings& text = Text();
    std::vector<MenuItem> menu;
    MenuItem petMenu = Submenu(text.menuPet);
    if (catalog_.pets.empty()) {
        MenuItem empty = Item(0, settings_.v2Plus ? text.noPlusPets : text.menuNoPets);
        empty.enabled = false;
        petMenu.children.push_back(std::move(empty));
    }
    for (size_t i = 0; i < catalog_.pets.size() && i < 400; ++i) {
        const auto& pet = catalog_.pets[i];
        petMenu.children.push_back(Item(kCommandPetBase + static_cast<uint32_t>(i), pet.displayName, pet.key == activePetKey_));
    }
    menu.push_back(std::move(petMenu));
    menu.push_back(Item(kCommandV2Plus, text.menuV2Plus, settings_.v2Plus));
    if constexpr (!kStandalone) {
        MenuItem folderMenu = Submenu(text.menuPetsFolder);
        const std::wstring home = HomeDirectory();
        for (const PetSource source : {PetSource::BB, PetSource::Codex, PetSource::Claude}) {
            std::wstring folder = PetFolder(source);
            if (!home.empty() && StartsWith(ToLower(folder), ToLower(home))) {
                folder = L"~" + folder.substr(home.size());
            }
            const size_t count = catalog_.counts[static_cast<size_t>(source)];
            const std::wstring label = folder + L"  (" + std::to_wstring(count) + L")";
            const auto command = source == PetSource::BB ? kCommandPetsBB : source == PetSource::Codex ? kCommandPetsCodex : kCommandPetsClaude;
            folderMenu.children.push_back(Item(command, label, source == catalog_.source));
        }
        menu.push_back(std::move(folderMenu));
    }
    MenuItem sizeMenu = Submenu(text.menuSize);
    const wchar_t* sizeLabels[] = {text.sizeSmall, text.sizeMedium, text.sizeLarge, text.sizeHuge};
    const int currentSize = NearestSizeIndex(settings_.mascotWidth);
    for (int i = 0; i < static_cast<int>(std::size(kSizes)); ++i) {
        sizeMenu.children.push_back(Item(kCommandSizeBase + static_cast<uint32_t>(i), sizeLabels[i], i == currentSize));
    }
    menu.push_back(std::move(sizeMenu));
    menu.push_back(Separator());
    if constexpr (kStandalone) {
        MenuItem theme = Submenu(text.menuTheme);
        theme.children.push_back(Item(kCommandThemeSystem, text.menuSystem, settings_.theme == L"auto"));
        theme.children.push_back(Item(kCommandThemeLight, text.menuLight, settings_.theme == L"light"));
        theme.children.push_back(Item(kCommandThemeDark, text.menuDark, settings_.theme == L"dark"));
        menu.push_back(std::move(theme));
        menu.push_back(Item(kCommandShowTitles, text.menuShowTitles, settings_.showTitles));
    } else {
        MenuItem follow = Submenu(text.menuFollowHarness);
        auto bb = Item(kCommandFollowBB, L"BB", harnesses_.bb);
        auto codex = Item(kCommandFollowCodex, L"Codex", harnesses_.codex);
        bb.enabled = harnesses_.codex;
        codex.enabled = harnesses_.bb;
        follow.children.push_back(std::move(bb));
        follow.children.push_back(std::move(codex));
        menu.push_back(std::move(follow));
    }
    if (harnesses_.codex) menu.push_back(Item(kCommandShowDotsButton, text.menuShowDotsButton, settings_.showDotsButton));
    if (harnesses_.codex && settings_.showDotsButton) {
        menu.push_back(Item(kCommandDictateInDots, text.menuDictateInDots, settings_.dictateInDots));
    }
    menu.push_back(Item(kCommandShowActivity, text.menuShowActivity, settings_.showActivity));
    menu.push_back(Item(kCommandLookAtCursor, text.menuLookAtCursor, settings_.lookAtCursor));
    if (!settings_.muted.empty()) {
        menu.push_back(Item(kCommandUnmuteAll, text.menuUnmuteAll));
    }
    menu.push_back(Separator());
    if (harnesses_.bb) menu.push_back(Item(kCommandOpenBB, text.menuOpenBB));
    if (harnesses_.codex) menu.push_back(Item(kCommandOpenCodex, text.menuOpenCodex));
    menu.push_back(Item(kCommandOpenPetsFolder, text.menuOpenPetsFolder));
    menu.push_back(Separator());
    MenuItem languageMenu = Submenu(text.menuLanguage);
    languageMenu.children.push_back(Item(kCommandLanguageSystem, text.menuSystem, settings_.language != L"en" && settings_.language != L"ru"));
    languageMenu.children.push_back(Item(kCommandLanguageEnglish, L"English", settings_.language == L"en"));
    languageMenu.children.push_back(Item(kCommandLanguageRussian, L"Русский", settings_.language == L"ru"));
    menu.push_back(std::move(languageMenu));
    menu.push_back(Separator());
    MenuItem hide = Item(kCommandHide, text.menuHide);
    if (hotkeyRegistered_) {
        hide.shortcut = HotkeyLabel(settings_.hotkey);
    }
    menu.push_back(std::move(hide));
    menu.push_back(Item(kCommandClose, text.menuClose));
    const uint32_t command = platform_.ShowMenu(menu, screen);
    if (command != 0) {
        ExecuteCommand(command);
    }
}

void App::ShowNoticeMenu(const Notice& notice, PointI screen) {
    const Strings& text = Text();
    std::vector<MenuItem> menu;
    if (notice.kind == NoticeKind::Session) {
        menu.push_back(Item(kCommandOpenSession, text.menuOpenSession));
    }
    menu.push_back(Item(kCommandDismiss, text.menuDismiss));
    if (notice.kind == NoticeKind::Session) {
        menu.push_back(Item(kCommandMute, text.menuMute));
    }
    if (!settings_.muted.empty()) {
        menu.push_back(Separator());
        menu.push_back(Item(kCommandUnmuteAll, text.menuUnmuteAll));
    }
    const uint32_t command = platform_.ShowMenu(menu, screen);
    switch (command) {
    case kCommandOpenSession:
        OpenNotice(notice);
        break;
    case kCommandDismiss:
        DismissNotice(notice);
        break;
    case kCommandMute:
        settings_.muted.insert(notice.id);
        ScheduleSave();
        RebuildNotices();
        break;
    case kCommandUnmuteAll:
        settings_.muted.clear();
        ScheduleSave();
        RebuildNotices();
        break;
    default:
        break;
    }
}

void App::ShowTrayMenu() {
    const Strings& text = Text();
    std::vector<MenuItem> menu;
    menu.push_back(Item(kCommandTrayShow, text.trayShow));
    menu.push_back(Separator());
    menu.push_back(Item(kCommandClose, text.menuClose));
    const uint32_t command = platform_.ShowMenu(menu, CursorPosition());
    if (command != 0) {
        ExecuteCommand(command);
    }
}

void App::ExecuteCommand(uint32_t command) {
    if (command >= kCommandPetBase && command < kCommandPetBase + std::min<size_t>(400, catalog_.pets.size())) {
        SelectPet(catalog_.pets[command - kCommandPetBase].key, true);
        return;
    }
    if (command >= kCommandSizeBase && command < kCommandSizeBase + std::size(kSizes)) {
        settings_.mascotWidth = kSizes[command - kCommandSizeBase];
        overlay_.SetMascotWidth(settings_.mascotWidth);
        StorePosition(settings_, overlay_.MonitorKey(), overlay_.Anchor());
        ScheduleSave();
        return;
    }
    switch (command) {
    case kCommandV2Plus:
        settings_.ToggleV2Plus();
        RefreshPets();
        ScheduleSave();
        break;
    case kCommandShowTitles:
        settings_.showTitles = !settings_.showTitles;
        if (!settings_.showTitles) {
            for (auto& session : sessions_) session.title.clear();
            RebuildNotices();
        }
        monitor_.ShowTitles(settings_.showTitles);
        ScheduleSave();
        break;
    case kCommandThemeSystem:
    case kCommandThemeLight:
    case kCommandThemeDark:
        settings_.theme = command == kCommandThemeLight ? L"light" : command == kCommandThemeDark ? L"dark" : L"auto";
        ApplyTheme();
        ScheduleSave();
        break;
    case kCommandShowActivity:
        SetActivityVisible(!settings_.showActivity);
        break;
    case kCommandShowDotsButton:
        if (!harnesses_.codex) break;
        dotsDictation_.Cancel();
        settings_.showDotsButton = !settings_.showDotsButton;
        overlay_.SetToolbar(harnesses_, settings_.showDotsButton);
        ScheduleSave();
        break;
    case kCommandDictateInDots:
        if (!harnesses_.codex || !settings_.showDotsButton) break;
        dotsDictation_.Cancel();
        settings_.dictateInDots = !settings_.dictateInDots;
        ScheduleSave();
        break;
    case kCommandLookAtCursor:
        settings_.lookAtCursor = !settings_.lookAtCursor;
        overlay_.SetLookAtCursor(settings_.lookAtCursor);
        ScheduleSave();
        break;
    case kCommandOpenBB:
        platform_.ActivateBB();
        break;
    case kCommandOpenCodex:
        OpenCodex(L"launch");
        break;
    case kCommandFollowBB:
        if (harnesses_.codex) monitor_.Follow({!harnesses_.bb, true});
        break;
    case kCommandFollowCodex:
        if (harnesses_.bb) monitor_.Follow({true, !harnesses_.codex});
        break;
    case kCommandOpenPetsFolder: {
        const std::wstring folder = PetFolder(catalog_.source);
        EnsureDirectory(folder);
        platform_.OpenFolder(folder);
        break;
    }
    case kCommandPetsBB:
    case kCommandPetsClaude:
    case kCommandPetsCodex: {
        settings_.petsFolder = command == kCommandPetsBB ? L"bb" : command == kCommandPetsCodex ? L"codex" : L"claude";
        RefreshPets();
        ScheduleSave();
        break;
    }
    case kCommandLanguageSystem:
    case kCommandLanguageEnglish:
    case kCommandLanguageRussian:
        settings_.language = command == kCommandLanguageEnglish ? L"en" : (command == kCommandLanguageRussian ? L"ru" : L"auto");
        ApplyLanguage();
        RebuildNotices();
        ScheduleSave();
        break;
    case kCommandHide:
        HidePet();
        break;
    case kCommandClose:
        Quit();
        break;
    case kCommandTrayShow:
        ShowPet();
        break;
    case kCommandUnmuteAll:
        settings_.muted.clear();
        ScheduleSave();
        RebuildNotices();
        break;
    default:
        break;
    }
}

}
