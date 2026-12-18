#include "animation.h"
#include "bubble_style.h"
#include "dots_dictation.h"
#include "pets.h"
#include "settings.h"
#include "toolbar.h"

#include <array>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <source_location>

namespace {

using namespace cp;

void Check(bool ok, const std::source_location& where = std::source_location::current()) {
    if (!ok) {
        std::cerr << where.function_name() << " failed at line " << where.line() << '\n';
        std::exit(1);
    }
}

void TestScale() {
    Check(metrics::WidthForScale(50) == 56);
    Check(metrics::WidthForScale(100) == Settings{}.mascotWidth);
    Check(metrics::WidthForScale(200) == 224);
    for (int percent = 50; percent <= 200; ++percent) {
        const int width = metrics::WidthForScale(percent);
        Check(width >= metrics::kMinMascotWidth && width <= metrics::kMaxMascotWidth);
        Check(metrics::ScaleForWidth(width) == percent);
    }
}

void TestOverlaySizing() {
    OverlaySizing sizing = Settings{}.sizing;
    const RectI work{-1920, -1080, 0, 0};
    const PointI outside{-3000, -2000};
    const PointI far{1000, 1000};
    const auto clamp = [&](PointI anchor) { return sizing.Clamp(anchor, work, 1, 224, 243, 80); };
    Check(!sizing.allowOffscreen && sizing.CardWidth() == 330 && sizing.CardHeight() == 56 && sizing.ToolbarHeight() == 36);
    Check(clamp(outside) == PointI{-1920, -1080});
    Check(clamp(far) == PointI{-224, -297});
    sizing.allowOffscreen = true;
    Check(clamp(outside) == PointI{-1992, -1333});
    Check(clamp(far) == PointI{-152, -289});
    sizing.toolbar = 50;
    Check(clamp(outside) == PointI{-2012, -1333});
    Check(clamp(far) == PointI{-132, -271});
    sizing.cardWidth = 200;
    sizing.cardHeight = 75;
    Check(sizing.CardWidth() == 660 && sizing.CardHeight() == 42 && bubble::PaddingY(sizing.CardHeight()) == 4);
    Check(clamp(far) == PointI{-132, -271});
    const auto left = sizing.PlaceCards(clamp(outside).x + 112.f, work, 1);
    const auto right = sizing.PlaceCards(clamp(far).x + 112.f, work, 1);
    Check(left.left == -1908 && right.left + right.width == -12);
    const auto narrow = sizing.PlaceCards(200, {0, 0, 600, 800}, 1.5f);
    Check(narrow.left == 18 && narrow.width == 564);
    const ToolbarButtons buttons({true, true}, true);
    for (int percent : {50, 93, 100, 175, 200}) {
        sizing.toolbar = percent;
        const float factor = sizing.ToolbarScale();
        Check(buttons.ButtonAt(20 * factor, factor) == ToolbarButton::NewBB);
        Check(buttons.ButtonAt(60 * factor, factor) == ToolbarButton::NewCodex);
        Check(buttons.ButtonAt(100 * factor, factor) == ToolbarButton::Dots);
        Check(buttons.ButtonAt(140 * factor, factor) == ToolbarButton::Activity);
        for (float dpi : {1.f, 1.25f, 1.5f, 2.f}) {
            const float barWidth = buttons.Width() * factor * dpi;
            const float inset = (112 * dpi - barWidth) * 0.5f;
            const auto corner = sizing.Clamp(outside, work, dpi, 112, 122, buttons.Width());
            const auto opposite = sizing.Clamp(far, work, dpi, 112, 122, buttons.Width());
            Check(corner.x + inset >= work.left && corner.y + 132 * dpi >= work.top);
            Check(opposite.x + inset + barWidth <= work.right && opposite.y + (132 + sizing.ToolbarHeight()) * dpi <= work.bottom);
        }
    }
}

void TestTrayPlacement() {
    using Mode = TrayPlacement;
    Check(Settings{}.trayPlacement == Mode::Auto);
    const RectI work{0, -1200, 1920, 0};
    const auto layout = [&](Mode mode, float y, std::optional<bool> previous = {}, bool cards = true) {
        return ResolveTrayLayout(mode, previous, y, 300, work, 1.5f, cards);
    };
    for (auto y : {-1000.f, -500.f}) {
        const bool lower = y > -750;
        Check(layout(Mode::Auto, y).above == lower);
        Check(layout(Mode::Above, y).above);
        Check(!layout(Mode::Below, y).above);
        Check(layout(Mode::Inverted, y).above != lower);
    }

    Check(!layout(Mode::Auto, -750).above);
    Check(layout(Mode::Inverted, -750).above);
    const auto fixed = layout(Mode::Below, -760, true);
    Check(!fixed.above && fixed.autoAbove);
    Check(layout(Mode::Auto, -785, fixed.autoAbove).above);
    Check(!layout(Mode::Inverted, -785, fixed.autoAbove).above);
    Check(layout(Mode::Inverted, -786, true).above);
    Check(layout(Mode::Inverted, -715, false).above);
    Check(!layout(Mode::Inverted, -714, false).above);

    const auto top = layout(Mode::Above, work.top);
    const auto bottom = layout(Mode::Inverted, -300);
    Check(top.petTop == -1068 && top.maxExpanded == 1);
    Check(bottom.petTop == -441 && bottom.maxExpanded == 1);
    Check(layout(Mode::Below, -520).maxExpanded == 2);
    Check(layout(Mode::Below, -900).maxExpanded == metrics::kMaxExpanded);
    Check(layout(Mode::Below, -300, {}, false).petTop == -300);
    Check(layout(Mode::Auto, work.top).petTop == work.top);
    const auto tall = ResolveTrayLayout(Mode::Above, {}, work.top, 300, work, 1.5f, true, 112);
    Check(tall.petTop == -984 && tall.maxExpanded == 1);
    const auto center = ResolveTrayLayout(Mode::Auto, {}, -750, 300, work, 1.5f, true, 112);
    Check(center.petTop == -750 && center.maxExpanded == 2);
    const auto hidden = ResolveTrayLayout(Mode::Auto, {}, -1440, 300, work, 1.5f, true, 112);
    Check(!hidden.above && hidden.petTop == -1440 && hidden.maxExpanded == 4);
}

void TestCodexRoutes() {
    SessionView view;
    view.sessionId = "01980932-c845-7123-abcd-000000000001";
    Check(view.Key() == view.sessionId);
    view.harness = Harness::Codex;
    const auto local = view.Key();
    Check(local == "codex:" + view.sessionId);
    Check(CodexThreadRoute(view.sessionId, view.hostId) == "threads/" + view.sessionId);
    view.hostId = "ssh:build-1.example_~ +&=%?#/\xD0\xAF";
    const auto remote = view.Key();
    Check(local != remote);
    Check(CodexThreadRoute(view.sessionId, view.hostId) ==
          "threads/" + view.sessionId + "?hostId=ssh%3Abuild-1.example_~%20%2B%26%3D%25%3F%23%2F%D0%AF");
    view.hostId = "other";
    Check(view.Key() != remote && view.Key() != local);
}

void TestToolbar() {
    using Button = ToolbarButton;
    constexpr Harnesses both{true, true};
    constexpr Harnesses codex{false, true};
    Check(!Settings{}.showDotsButton);
    Check(!Settings{}.dictateInDots);
    Check(IsDictateButton(L"Dictate") && IsDictateButton(L"Начать диктовку"));
    Check(!IsDictateButton(L"Stop dictation") && !IsDictateButton(L"Остановить диктовку"));
    Check(!IsDictateButton(L"Voice mode") && !IsDictateButton(L"Send"));
    Check(HasClassToken(L"messaging-root messaging-embedded", L"messaging-embedded"));
    Check(HasClassToken(L"layout conversation-footer visible", L"conversation-footer"));
    Check(!HasClassToken(L"conversation-footer-placeholder", L"conversation-footer"));
    Check(ToolbarButtons({}, true) == ToolbarButtons{});
    Check(ToolbarButtons{}.Width() == 80);
    Check(ToolbarButtons(codex).ButtonAt(40) == Button::Activity);
    Check(ToolbarButtons(both).ButtonAt(80) == Button::Activity);

    ToolbarVisual bar;
    bar.buttons = ToolbarButtons(both, true);
    bar.hovered = Button::Dots;
    Check(bar.buttons.Width() == 160);
    Check(bar.buttons.ButtonAt(0) == Button::NewBB);
    Check(bar.buttons.ButtonAt(40) == Button::NewCodex);
    Check(bar.buttons.ButtonAt(80) == Button::Dots);
    Check(bar.buttons.ButtonAt(119.99f) == Button::Dots);
    Check(bar.buttons.ButtonAt(120) == Button::Activity);
    Check(bar.buttons.ButtonAt(160) == Button::None);
    const toolbar::Parts parts(bar, 10, 0);
    Check(parts.shortcuts[0].logo == Harness::BB && parts.shortcuts[1].logo == Harness::Codex);
    Check(parts.shortcuts[2].icon == ToolbarIcon::Dots && parts.shortcuts[2].center.x == 110);
    Check(parts.highlight.left == 94 && parts.highlight.right == 126 && parts.activity.x == 150);

    bar.buttons = ToolbarButtons(codex, true);
    Check(bar.buttons.Width() == ToolbarButtons(both).Width() && bar.buttons != ToolbarButtons(both));
    Check(bar.buttons.ButtonAt(0) == Button::NewCodex);
    Check(bar.buttons.ButtonAt(40) == Button::Dots);
    Check(bar.buttons.ButtonAt(80) == Button::Activity);
    bar.badge = L"99+";
    const toolbar::Parts solo(bar, 0, 0);
    Check(solo.shortcuts[0].logo == Harness::Codex && solo.shortcuts[1].icon == ToolbarIcon::Dots);
    Check(solo.badge.left >= 80 && solo.badge.right <= bar.buttons.Width());
}

void TestLayout() {
    const auto v1 = ResolveSpriteLayout(1536, 1872, SpriteVersion::V1);
    Check(v1 && v1->Columns() == 8 && v1->Rows() == 9);
    Check(!v1->LookFrameToward(10, 0));
    const auto v2 = ResolveSpriteLayout(1536, 2288, SpriteVersion::V1);
    Check(v2 && v2->Columns() == 8 && v2->Rows() == 11);
    Check(ResolveSpriteLayout(1536, 2080, SpriteVersion::V2).value().version == SpriteVersion::V2);
    Check(ResolveSpriteLayout(1536, 2080, SpriteVersion::V1).value().version == SpriteVersion::V1);
    for (auto declared : {SpriteVersion::V1, SpriteVersion::V2, SpriteVersion::V2Plus}) {
        const auto plus = ResolveSpriteLayout(4608, 2288, declared);
        Check(plus && plus->version == SpriteVersion::V2Plus);
        Check(plus->Columns() == 24 && plus->Rows() == 11);
        Check(plus->cellWidth == 192 && plus->cellHeight == 208);
    }
    const auto scaled = ResolveSpriteLayout(1152, 572, SpriteVersion::V1);
    Check(scaled && scaled->version == SpriteVersion::V2Plus && scaled->cellWidth == 48 && scaled->cellHeight == 52);
    Check(!ResolveSpriteLayout(4607, 2288, SpriteVersion::V2Plus));
    Check(!ResolveSpriteLayout(4608, 2287, SpriteVersion::V2Plus));
    Check(!ResolveSpriteLayout(1536, 2288, SpriteVersion::V2Plus));
    Check(!ResolveSpriteLayout(0, 0, SpriteVersion::V2Plus));
}

void TestLook(SpriteVersion version, int columns) {
    const SpriteLayout layout{version};
    Check(!layout.LookFrameToward(0, 0));
    Check(!layout.LookFrameToward(1, 0));
    for (int i = 0; i < columns * 2; ++i) {
        for (double offset : {-0.49, 0.0, 0.49}) {
            const double angle = (i + offset) * std::numbers::pi / columns;
            const auto frame = layout.LookFrameToward(static_cast<float>(100 * std::sin(angle)), static_cast<float>(-100 * std::cos(angle)));
            Check(frame == SpriteFrame{9 + i / columns, i % columns, 0});
        }
    }
}

void TestPlusTiming(int durationMs) {
    const std::array animations = {PetAnim::Idle, PetAnim::RunningRight, PetAnim::RunningLeft, PetAnim::Waving,
                                   PetAnim::Jumping, PetAnim::Failed, PetAnim::Waiting, PetAnim::Running, PetAnim::Review};
    SpriteAnimator animator;
    if (durationMs == 3000) {
        animator.Configure(SpriteVersion::V2Plus, 0);
    } else {
        animator.Configure(SpriteVersion::V2Plus, 0, durationMs);
    }
    int64_t start = 0;
    for (int row = 0; row < 9; ++row) {
        animator.Play(animations[row], start);
        for (int ms = 0; ms <= 2 * durationMs; ++ms) {
            animator.Tick(start + ms);
            const auto frame = animator.Frame();
            Check(frame.row == (ms < durationMs ? row : 0));
            Check(frame.column == ms % durationMs * 24 / durationMs);
            Check(animator.NextDeadlineMs() > start + ms);
            Check(animator.NextDeadlineMs() <= start + ms + (durationMs + 23) / 24);
        }
        start += 3 * durationMs;
    }
    animator.Restart(start);
    animator.Tick(start + durationMs - 1);
    Check(animator.Frame().row == 8 && animator.Frame().column == 23);
    animator.Tick(start + 3600LL * durationMs + durationMs / 2);
    Check(animator.Frame().row == 0 && animator.Frame().column == 12);
    Check(animator.NextDeadlineMs() == start + 3600LL * durationMs + (durationMs * 13 + 23) / 24);
}

void TestDefaultDuration() {
    SpriteAnimator animator;
    animator.Configure(SpriteVersion::V2, 0);
    for (int i = 0; i < 6; ++i) animator.Tick(animator.NextDeadlineMs());
    Check(animator.Frame().column == 0 && animator.NextDeadlineMs() - animator.Frame().durationMs == 6600);
    for (int64_t invalid : {0LL, 399LL, 10001LL, LLONG_MAX}) {
        animator.Configure(SpriteVersion::V2Plus, 0, invalid);
        animator.Play(PetAnim::Waiting, 0);
        Check(animator.Frame() == SpriteFrame{6, 0, 125});
        animator.Tick(2999);
        Check(animator.Frame() == SpriteFrame{6, 23, 125});
        animator.Tick(3000);
        Check(animator.Frame() == SpriteFrame{0, 0, 125});
    }
}

void TestSwitching() {
    SpriteAnimator animator;
    animator.Play(PetAnim::Waving, 0);
    Check(animator.Frame() == SpriteFrame{3, 0, 140});
    animator.Configure(SpriteVersion::V2Plus, 100, 1000);
    animator.Tick(1059);
    Check(animator.Frame().column == 23);
    animator.SetReducedMotion(true, 1100);
    Check(!animator.Tick(5100));
    Check(animator.Frame().row == 3 && animator.Frame().column == 0);
    Check(animator.NextDeadlineMs() == LLONG_MAX);
    animator.SetReducedMotion(false, 5200);
    animator.Tick(5700);
    Check(animator.Frame().column == 12);
    animator.Configure(SpriteVersion::V2, 6000, 3000);
    Check(animator.Frame() == SpriteFrame{3, 0, 140});
    animator.Tick(6420);
    Check(animator.Frame() == SpriteFrame{3, 3, 280});
    animator.Tick(8100);
    Check(animator.Frame() == SpriteFrame{0, 0, 1680});
}

void TestModeSelection() {
    Settings settings;
    Check(!settings.v2Plus);
    settings.petKey = L"codex:regular";
    settings.petsFolder = L"codex";
    PetCatalog catalog;
    for (const auto* key : {L"builtin:ardelia-plus", L"bb:second", L"bb:third"}) {
        catalog.pets.emplace_back().key = key;
    }
    const auto select = [&] {
        const auto* pet = catalog.FirstAvailable(settings.petKey, [](const PetInfo&) { return true; });
        return pet ? pet->key : std::wstring();
    };
    settings.ToggleV2Plus();
    Check(settings.v2Plus && settings.petsFolder == L"auto");
    Check(select() == L"builtin:ardelia-plus");
    settings.petKey = L"bb:second";
    settings.petsFolder = L"bb";
    settings.ToggleV2Plus();
    Check(!settings.v2Plus && settings.petKey == L"codex:regular" && settings.petsFolder == L"codex");
    settings.ToggleV2Plus();
    Check(settings.v2Plus && settings.petsFolder == L"bb" && select() == L"bb:second");
    std::vector<std::wstring> attempts;
    const auto* next = catalog.FirstAvailable(settings.petKey, [&](const PetInfo& pet) {
        attempts.push_back(pet.key);
        return pet.key == L"bb:third";
    });
    Check(next && next->key == L"bb:third");
    Check(attempts == std::vector<std::wstring>{L"bb:second", L"builtin:ardelia-plus", L"bb:third"});
    catalog.pets.erase(catalog.pets.begin() + 1);
    Check(select() == L"builtin:ardelia-plus");
    catalog.pets.clear();
    Check(select().empty() && settings.v2Plus);
    settings.ToggleV2Plus();
    Check(settings.petKey == L"codex:regular");
}

}

int main() {
    TestScale();
    TestOverlaySizing();
    TestTrayPlacement();
    TestCodexRoutes();
    TestToolbar();
    TestLayout();
    TestLook(cp::SpriteVersion::V2, 8);
    TestLook(cp::SpriteVersion::V2Plus, 24);
    for (const int duration : {400, 1000, 1220, 3000, 3660, 6600, 10000}) TestPlusTiming(duration);
    TestDefaultDuration();
    TestSwitching();
    TestModeSelection();
}
