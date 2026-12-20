#include "app.h"

#include "edition.h"
#include "i18n.h"
#include "log.h"
#include "startup.h"
#include "util.h"

#include <algorithm>
#include <climits>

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
    kCommandSettings = 1500,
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
    kCommandUpdate,
    kCommandTrayAuto,
    kCommandTrayAbove,
    kCommandTrayBelow,
    kCommandTrayInverted,
    kCommandPetScale,
    kCommandCardWidth,
    kCommandCardHeight,
    kCommandToolbarScale,
    kCommandAllowOffscreen,
    kCommandLaunchAtLogin,
};

constexpr struct {
    Command command;
    TrayPlacement placement;
    const wchar_t* en;
    const wchar_t* ru;
    const wchar_t* descriptionEn;
    const wchar_t* descriptionRu;
} kTrayOptions[] = {
    {kCommandTrayAuto, TrayPlacement::Auto, L"Automatic", L"Автоматически",
     L"Cards open toward the center of the screen.", L"Карточки раскрываются к центру экрана."},
    {kCommandTrayAbove, TrayPlacement::Above, L"Always above", L"Всегда сверху",
     L"Cards stay above the pet.", L"Карточки всегда над питомцем."},
    {kCommandTrayBelow, TrayPlacement::Below, L"Always below", L"Всегда снизу",
     L"Cards stay below the pet.", L"Карточки всегда под питомцем."},
    {kCommandTrayInverted, TrayPlacement::Inverted, L"Inverted", L"Инвертировано",
     L"Cards open away from the screen center.", L"Карточки раскрываются от центра экрана к краю."},
};

bool Activates(uint32_t command) {
    return command == kCommandSettings || command == kCommandOpenSession || command == kCommandClose;
}

MenuItem Item(uint32_t command, std::wstring label) {
    MenuItem item;
    item.command = command;
    item.label = std::move(label);
    item.activates = Activates(command);
    return item;
}

MenuItem Separator() {
    MenuItem item;
    item.kind = MenuItem::Kind::Separator;
    return item;
}

}

App::App() : platform_(*this),
    panel_([this](uint32_t command) {
        ExecuteCommand(command);
        UpdatePanel();
    }, [this](uint32_t command, int percent) { ChangeScale(command, percent); }),
    harnesses_{!kStandalone, kStandalone} {}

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
    callbacks.activityVisibilityRequested = [this](bool visible) {
        SetActivityVisible(visible);
        UpdatePanel();
    };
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
    if constexpr (kStandalone) overlay_.SetToolbar(harnesses_, settings_.showDotsButton);
    overlay_.PlaceInitial(settings_);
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
    settings_.mascotWidth = std::clamp(settings_.mascotWidth, metrics::kMinMascotWidth, metrics::kMaxMascotWidth);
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
    catalog_ = DiscoverPets(overlay_.Graphics(), settings_, (openingMenu || panel_.IsOpen()) && !kStandalone);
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
    if (update.release) {
        release_ = std::move(*update.release);
        UpdatePanel();
    }
    if constexpr (!kStandalone) {
        if (update.theme && *update.theme != settings_.theme) {
            settings_.theme = *update.theme;
            ApplyTheme();
            UpdatePanel();
        }
        if (update.harnesses && *update.harnesses != harnesses_) {
            harnesses_ = *update.harnesses;
            if (!harnesses_.codex) dotsDictation_.Cancel();
            overlay_.SetToolbar(harnesses_, settings_.showDotsButton);
            UpdatePanel();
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
    UpdatePanel();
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
        if (overlay_.IsShown() && !panel_.IsOpen()) {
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
    if (!overlay_.IsShown() || !panel_.IsOpen()) overlay_.Show();
    platform_.HideTray();
    monitor_.Report(true, noticeCount_, overlay_.Graphics().HasSprite());
}

void App::HidePet() {
    panel_.Close();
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
    panel_.Close();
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
    const auto command = platform_.ShowMenu({Item(kCommandClose, Text().menuCloseSplit), Item(kCommandSettings, Text().settings)}, screen);
    if (command == kCommandSettings && !quitting_) {
        RefreshPets(true);
        panel_.Show(screen, BuildPanel());
    } else if (command == kCommandClose) {
        Quit();
    }
}

void App::UpdatePanel() {
    if (panel_.IsOpen()) panel_.Update(BuildPanel());
}

void App::ChangeScale(uint32_t command, int percent) {
    switch (command) {
    case kCommandPetScale:
        settings_.mascotWidth = metrics::WidthForScale(percent);
        overlay_.SetMascotWidth(settings_.mascotWidth);
        break;
    case kCommandCardWidth: settings_.sizing.cardWidth = percent; break;
    case kCommandCardHeight: settings_.sizing.cardHeight = percent; break;
    case kCommandToolbarScale: settings_.sizing.toolbar = percent; break;
    default: return;
    }
    ApplySizing();
}

void App::ApplySizing() {
    overlay_.SetSizing(settings_.sizing);
    StorePosition(settings_, overlay_.MonitorKey(), overlay_.Anchor());
    ScheduleSave();
}

PanelRow App::UpdateButton() const {
    using Status = ReleaseUpdate::Status;
    const auto tr = [](const wchar_t* en, const wchar_t* ru) {
        return CurrentLanguage() == Language::Russian ? ru : en;
    };
    const auto version = Widen(CP_VERSION_TEXT);
    const auto installed = Format(tr(L"Installed version {}", L"Установлена версия {}"), version);
    PanelRow row{PanelRow::Kind::Action, tr(L"Check for updates", L"Проверить обновления"), installed, kCommandUpdate};
    switch (release_.status) {
    case Status::Checking:
        row.title = tr(L"Checking for updates…", L"Ищу обновления…");
        row.enabled = false;
        break;
    case Status::Available:
        row.title = Format(tr(L"Update to {}", L"Обновить до {}"), Widen(release_.version));
        row.description = Format(tr(L"BB will replace version {} and restart the pet.", L"BB заменит версию {} и перезапустит питомца."), version);
        break;
    case Status::Installing:
        row.title = tr(L"Updating via BB…", L"Обновление через BB…");
        row.description = tr(L"The pet will restart automatically.", L"Питомец перезапустится автоматически.");
        row.enabled = false;
        break;
    case Status::Download:
        row.title = Format(tr(L"Download version {}", L"Скачать версию {}"), Widen(release_.version));
        row.description = kStandalone ?
            tr(L"Download the ZIP, close the pet and replace the app.", L"Скачайте ZIP, закройте питомца и замените приложение.") :
            tr(L"Download the ZIP and install it from the new folder.", L"Скачайте ZIP и установите плагин из новой папки.");
        break;
    case Status::Current:
        row.description = Format(tr(L"Version {} is up to date.", L"Версия {} актуальна."), version);
        break;
    case Status::Incompatible:
        row.description = tr(L"No compatible update. Check your BB version.", L"Нет совместимого обновления. Проверьте версию BB.");
        break;
    case Status::Updated:
        row.description = tr(L"Update installed. Reopen the pet.", L"Обновление установлено. Откройте питомца снова.");
        break;
    case Status::Failed:
        row.description = tr(L"Couldn’t update. Click to try again.", L"Не удалось обновить. Нажмите, чтобы повторить.");
        break;
    case Status::Idle:
        break;
    }
    return row;
}

void App::UpdatePet() {
    using Status = ReleaseUpdate::Status;
    if (release_.status == Status::Checking || release_.status == Status::Installing) return;
    if (release_.status == Status::Download) {
        const auto version = Widen(release_.version);
        const auto name = kStandalone ? L"codex-pets-" : L"bb-pets-";
#if defined(_WIN32)
        const auto suffix = L"-win-x64.zip";
#else
        const auto suffix = L"-macos-universal.zip";
#endif
        const auto url = L"https://github.com/xsharov/bb-pets/releases/download/v" + version + L"/" + name + version + suffix;
        if (!platform_.OpenDownload(url)) release_ = {Status::Failed, {}};
        return;
    }
    if (release_.status == Status::Available) {
        SaveNow();
        release_.status = Status::Installing;
        monitor_.RequestUpdate(release_.version);
    } else {
        release_ = {Status::Checking, {}};
        monitor_.RequestUpdate({});
    }
}

PanelModel App::BuildPanel() const {
    const auto& text = Text();
    const auto tr = [](const wchar_t* en, const wchar_t* ru) {
        return CurrentLanguage() == Language::Russian ? ru : en;
    };
    using Kind = PanelRow::Kind;
    PanelModel model{};
    model.title = text.settings;
    model.dark = settings_.theme == L"dark" || (settings_.theme != L"light" && SystemUsesDarkTheme());
    auto& [appearance, activity, interfacePage, general] = model.pages;
    interfacePage.label = tr(L"Layout", L"Интерфейс");
    appearance.label = text.menuPet;
    activity.label = tr(L"Notifications", L"Уведомления");
    general.label = tr(L"General", L"Общие");

    auto& pet = appearance.rows;
    PanelRow picker{Kind::Choice, text.menuPet, tr(L"Choose a desktop companion.", L"Выберите питомца для рабочего стола.")};
    for (size_t i = 0; i < catalog_.pets.size() && i < 400; ++i) {
        const auto& entry = catalog_.pets[i];
        picker.choices.push_back({kCommandPetBase + static_cast<uint32_t>(i), entry.displayName, entry.key == activePetKey_});
    }
    if (picker.choices.empty()) {
        picker.enabled = false;
        picker.description = settings_.v2Plus ? text.noPlusPets : text.menuNoPets;
    }
    pet.push_back(std::move(picker));
    pet.push_back({Kind::Scale, text.menuScale,
        tr(L"Resize the pet without resizing cards.", L"Размер карточек останется прежним."),
        kCommandPetScale, false, true, {}, metrics::ScaleForWidth(settings_.mascotWidth)});
    pet.push_back({Kind::Toggle, text.menuV2Plus,
        tr(L"Use v2-plus pets with 24 frames per action and 48 gaze directions.",
           L"Переключиться на питомцев v2-plus с 24 кадрами на действие и 48 направлениями взгляда."), kCommandV2Plus, settings_.v2Plus});
    pet.push_back({Kind::Toggle, text.menuLookAtCursor,
        tr(L"Let the pet look toward the mouse pointer.", L"Питомец переводит взгляд на курсор."),
        kCommandLookAtCursor, settings_.lookAtCursor});
    if constexpr (!kStandalone) {
        PanelRow folder{Kind::Choice, text.menuPetsFolder,
            tr(L"Select a collection for this mode.", L"Выберите коллекцию для этого режима.")};
        const auto home = HomeDirectory();
        for (const auto source : {PetSource::BB, PetSource::Codex, PetSource::Claude}) {
            auto path = PetFolder(source);
            if (!home.empty() && StartsWith(ToLower(path), ToLower(home))) path = L"~" + path.substr(home.size());
            const size_t count = catalog_.counts[static_cast<size_t>(source)];
            const auto command = source == PetSource::BB ? kCommandPetsBB : source == PetSource::Codex ? kCommandPetsCodex : kCommandPetsClaude;
            const auto name = source == PetSource::BB ? L"BB" : source == PetSource::Codex ? L"Codex" : L"Claude";
            folder.choices.push_back({command, std::wstring(name) + L"  (" + std::to_wstring(count) + L")",
                                      source == catalog_.source, path});
        }
        pet.push_back(std::move(folder));
    }
    pet.push_back({Kind::Action, text.menuOpenPetsFolder,
        tr(L"Add a pet here, then reopen Settings.", L"Добавьте питомца и снова откройте настройки."), kCommandOpenPetsFolder});

    auto& alerts = activity.rows;
    alerts.push_back({Kind::Toggle, text.menuShowActivity,
        tr(L"Show thread status cards next to the pet.", L"Показывать рядом с питомцем карточки чатов."),
        kCommandShowActivity, settings_.showActivity});
    PanelRow placement{Kind::Choice, tr(L"Card position", L"Положение карточек"), {}};
    for (const auto& option : kTrayOptions) {
        const bool selected = settings_.trayPlacement == option.placement;
        placement.choices.push_back({option.command, tr(option.en, option.ru), selected});
        if (selected) placement.description = tr(option.descriptionEn, option.descriptionRu);
    }
    alerts.push_back(std::move(placement));
    if constexpr (kStandalone) {
        alerts.push_back({Kind::Choice, text.menuTheme, tr(L"Style the cards and settings.", L"Оформление карточек и настроек."),
            0, false, true, {{kCommandThemeSystem, text.menuSystem, settings_.theme == L"auto"},
                             {kCommandThemeLight, text.menuLight, settings_.theme == L"light"},
                             {kCommandThemeDark, text.menuDark, settings_.theme == L"dark"}}});
        alerts.push_back({Kind::Toggle, text.menuShowTitles,
            tr(L"Turn off to hide names while sharing your screen.", L"Отключите, чтобы скрыть названия при показе экрана."),
            kCommandShowTitles, settings_.showTitles});
    } else {
        const auto last = tr(L"Keep at least one app selected.", L"Нужно оставить хотя бы одно приложение.");
        alerts.push_back({Kind::Toggle, L"BB", harnesses_.codex ?
            tr(L"Follow threads and start new chats in BB.", L"Следить за чатами и создавать новые в BB.") : last,
            kCommandFollowBB, harnesses_.bb, harnesses_.codex});
        alerts.push_back({Kind::Toggle, L"Codex", harnesses_.bb ?
            tr(L"Follow local and remote Codex threads.", L"Следить за локальными и удалёнными чатами Codex.") : last,
            kCommandFollowCodex, harnesses_.codex, harnesses_.bb});
    }
    if (harnesses_.codex) {
        alerts.push_back({Kind::Toggle, text.menuShowDotsButton,
            tr(L"Add a shortcut to Codex Dots below the pet.", L"Добавить под питомцем кнопку запуска Codex Dots."),
            kCommandShowDotsButton, settings_.showDotsButton});
        if (settings_.showDotsButton) {
            alerts.push_back({Kind::Toggle, text.menuDictateInDots,
                tr(L"Start voice input when you click Dots.", L"Включать голосовой ввод при нажатии на Dots."),
                kCommandDictateInDots, settings_.dictateInDots});
        }
    }
    if (!settings_.muted.empty()) {
        alerts.push_back({Kind::Action, text.menuUnmuteAll,
            tr(L"Resume alerts for all muted threads.", L"Снова получать уведомления из всех чатов."), kCommandUnmuteAll});
    }
    auto& layout = interfacePage.rows;
    const auto& sizing = settings_.sizing;
    layout.push_back({Kind::Scale, tr(L"Card width", L"Ширина карточек"),
        tr(L"Wider cards show more of the thread title.", L"На широкой карточке видно больше текста."),
        kCommandCardWidth, false, true, {}, sizing.cardWidth});
    layout.push_back({Kind::Scale, tr(L"Card height", L"Высота карточек"),
        tr(L"Adjust the space above and below the text.", L"Меняет отступы над текстом и под ним."),
        kCommandCardHeight, false, true, {}, sizing.cardHeight, metrics::kMinCardHeightScale});
    layout.push_back({Kind::Scale, tr(L"Toolbar scale", L"Масштаб панели кнопок"),
        tr(L"Resize the buttons below the pet.", L"Меняет размер кнопок под питомцем."),
        kCommandToolbarScale, false, true, {}, sizing.toolbar});
    layout.push_back({Kind::Toggle, tr(L"Allow dragging past screen edges", L"Разрешить выход за край экрана"),
        tr(L"The toolbar stays on screen. Drag it to bring the pet back.",
           L"Панель остаётся на экране. Потяните за неё, чтобы вернуть питомца."),
        kCommandAllowOffscreen, sizing.allowOffscreen});

    auto& app = general.rows;
    app.push_back({Kind::Choice, text.menuLanguage, tr(L"Language for menus and cards.", L"Язык меню и карточек."),
        0, false, true, {{kCommandLanguageSystem, text.menuSystem, settings_.language != L"en" && settings_.language != L"ru"},
                         {kCommandLanguageEnglish, L"English", settings_.language == L"en"},
                         {kCommandLanguageRussian, L"Русский", settings_.language == L"ru"}}});
    app.push_back({Kind::Toggle, tr(L"Launch at login", L"Автозапуск при входе в систему"),
        kStandalone ? tr(L"Start Codex Pets when you sign in.", L"Запускать Codex Pets при входе в систему.") :
                      tr(L"Open BB Desktop to start the pet.", L"Запускать BB Desktop вместе с питомцем."),
        kCommandLaunchAtLogin, LoginItem().Enabled()});
    app.push_back(UpdateButton());
    if (harnesses_.bb) app.push_back({Kind::Action, text.menuOpenBB,
        tr(L"Bring BB to the front.", L"Перейти в окно BB."), kCommandOpenBB});
    if (harnesses_.codex) app.push_back({Kind::Action, text.menuOpenCodex,
        tr(L"Open Codex in the desktop app.", L"Перейти в Codex в приложении ChatGPT."), kCommandOpenCodex});
    std::wstring hide = tr(L"Click the tray or menu bar icon to bring it back.", L"Вернуть можно через значок в трее или строке меню.");
    if (hotkeyRegistered_) hide = Format(tr(L"Press {} to bring it back.", L"Чтобы вернуть, нажмите {}."), HotkeyLabel(settings_.hotkey));
    app.push_back({Kind::Action, text.menuHide, hide, kCommandHide});
    return model;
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
        UpdatePanel();
        ScheduleSave();
        RebuildNotices();
        break;
    case kCommandUnmuteAll:
        ExecuteCommand(command);
        UpdatePanel();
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
    for (const auto& option : kTrayOptions) {
        if (command != option.command) continue;
        settings_.trayPlacement = option.placement;
        overlay_.SetTrayPlacement(option.placement);
        ScheduleSave();
        return;
    }
    switch (command) {
    case kCommandAllowOffscreen:
        settings_.sizing.allowOffscreen = !settings_.sizing.allowOffscreen;
        ApplySizing();
        break;
    case kCommandLaunchAtLogin: {
        const auto item = LoginItem();
        if (!item.SetEnabled(!item.Enabled())) {
            platform_.Alert(CurrentLanguage() == Language::Russian ?
                L"Не удалось изменить автозапуск. Проверьте путь к приложению и права доступа." :
                L"Could not change launch at login. Check the app location and permissions.",
                kAppName, AlertKind::Warning);
        }
        break;
    }
    case kCommandUpdate:
        UpdatePet();
        break;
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
