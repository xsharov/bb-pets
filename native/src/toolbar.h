#pragma once

#include "geometry.h"
#include "overlay_metrics.h"
#include "session_model.h"

#include <array>
#include <cstdint>
#include <string>

namespace cp {

enum class ToolbarButton : uint8_t { None, NewBB, NewCodex, Dots, Activity };
enum class ToolbarIcon : uint8_t { NewThread, Dots, Bell, Up, Down };

struct ToolbarButtons {
    static constexpr float kButtonWidth = 40;
    static constexpr size_t kMaxShortcuts = 3;
    std::array<ToolbarButton, kMaxShortcuts> shortcuts = {};
    size_t count = 0;

    ToolbarButtons(Harnesses sources = {}, bool showDots = false) {
        if (sources.bb) shortcuts[count++] = ToolbarButton::NewBB;
        if (sources.codex) shortcuts[count++] = ToolbarButton::NewCodex;
        if (sources.codex && showDots) shortcuts[count++] = ToolbarButton::Dots;
    }

    bool operator==(const ToolbarButtons&) const = default;
    float Width() const { return static_cast<float>(count + 1) * kButtonWidth; }

    ToolbarButton ButtonAt(float x, float scale = 1.f) const {
        x /= scale;
        if (x < 0 || x >= Width()) return ToolbarButton::None;
        const auto index = static_cast<size_t>(x / kButtonWidth);
        return index < count ? shortcuts[index] : ToolbarButton::Activity;
    }
};

struct ToolbarVisual {
    RectF rect = {};
    ToolbarButtons buttons;
    ToolbarButton hovered = ToolbarButton::None;
    ToolbarIcon activity = ToolbarIcon::Down;
    std::wstring badge;

    float Scale() const { return (rect.bottom - rect.top) / metrics::kToolbarHeight; }
};

namespace toolbar {

inline constexpr float kStroke = 1.5f;
inline constexpr float kBadgeRadius = 7.0f;

struct Shortcut {
    Harness logo = Harness::None;
    ToolbarIcon icon = ToolbarIcon::NewThread;
    PointF center;
    RectF divider;
};

struct Parts {
    RectF highlight;
    std::array<Shortcut, ToolbarButtons::kMaxShortcuts> shortcuts = {};
    size_t count;
    PointF activity;
    RectF badge;

    Parts(const ToolbarVisual& bar, float x, float y) : count(bar.buttons.count) {
        constexpr float kButtonWidth = ToolbarButtons::kButtonWidth;
        const float middle = y + metrics::kToolbarHeight * 0.5f;
        for (size_t index = 0; index < count; ++index) {
            const auto button = bar.buttons.shortcuts[index];
            const float edge = x + kButtonWidth;
            auto& shortcut = shortcuts[index];
            shortcut.center = {x + kButtonWidth * 0.5f, middle};
            shortcut.divider = {edge, middle - 8, edge + 1, middle + 8};
            if (button == ToolbarButton::Dots) shortcut.icon = ToolbarIcon::Dots;
            else if (count > 1) shortcut.logo = button == ToolbarButton::NewBB ? Harness::BB : Harness::Codex;
            if (bar.hovered == button) highlight = {x + 4, y + 4, edge - 4, y + metrics::kToolbarHeight - 4};
            x = edge;
        }
        if (bar.hovered == ToolbarButton::Activity) highlight = {x + 4, y + 4, x + kButtonWidth - 4, y + metrics::kToolbarHeight - 4};
        activity = {x + kButtonWidth * 0.5f, middle};
        const float right = x + kButtonWidth - 3;
        const float width = bar.badge.size() <= 1 ? 2 * kBadgeRadius : bar.badge.size() == 2 ? 18.0f : 23.0f;
        badge = {right - width, y + 3, right, y + 3 + 2 * kBadgeRadius};
        if (!bar.badge.empty()) {
            activity.x -= 2.0f * static_cast<float>(bar.badge.size());
            activity.y += bar.badge.size() > 2 ? 3.0f : 2.0f;
        }
    }
};

template<class Move, class Line, class Curve>
void TraceIcon(ToolbarIcon icon, Move move, Line line, Curve curve) {
    switch (icon) {
    case ToolbarIcon::NewThread:
        move(-1, -6.5f);
        line(-4, -6.5f);
        curve(-5.7f, -6.5f, -7, -5.2f, -7, -3.5f);
        line(-7, 4);
        curve(-7, 5.7f, -5.7f, 7, -4, 7);
        line(3.5f, 7);
        curve(5.2f, 7, 6.5f, 5.7f, 6.5f, 4);
        line(6.5f, 1);
        move(-2.5f, 2.5f);
        line(-1.9f, -0.5f);
        line(4.5f, -6.9f);
        curve(6.1f, -8.5f, 8.5f, -6.1f, 6.9f, -4.5f);
        line(0.5f, 1.9f);
        line(-2.5f, 2.5f);
        break;
    case ToolbarIcon::Dots:
        move(-1.3f, -8);
        curve(0.1f, -8, 0.9f, -6.9f, 2.4f, -6.8f);
        curve(5.5f, -6.6f, 6.7f, -5.4f, 6.7f, -2.5f);
        curve(6.7f, -1, 8, 0.1f, 8, 1.5f);
        curve(8, 3.6f, 6.5f, 4.2f, 5.2f, 5.2f);
        curve(4, 6.2f, 3.6f, 8, 1.3f, 8);
        curve(-0.1f, 8, -0.9f, 6.9f, -2.4f, 6.8f);
        curve(-5.5f, 6.6f, -6.7f, 5.4f, -6.7f, 2.5f);
        curve(-6.7f, 1, -8, -0.1f, -8, -1.5f);
        curve(-8, -3.6f, -6.5f, -4.2f, -5.2f, -5.2f);
        curve(-4, -6.2f, -3.6f, -8, -1.3f, -8);
        for (const PointF eye : {PointF{-3, -0.8f}, PointF{2.6f, -1.75f}}) {
            move(eye.x - 0.65f, eye.y);
            curve(eye.x - 0.9f, eye.y - 1.4f, eye.x + 0.4f, eye.y - 1.6f, eye.x + 0.65f, eye.y);
            curve(eye.x + 0.9f, eye.y + 1.4f, eye.x - 0.4f, eye.y + 1.6f, eye.x - 0.65f, eye.y);
        }
        break;
    case ToolbarIcon::Bell:
        move(-5.5f, 4);
        curve(-8.5f, 4, -5, 1.5f, -5, -1.5f);
        curve(-5, -8.5f, 5, -8.5f, 5, -1.5f);
        curve(5, 1.5f, 8.5f, 4, 5.5f, 4);
        line(-5.5f, 4);
        move(-1.7f, 6.5f);
        curve(-1.1f, 7.8f, 1.1f, 7.8f, 1.7f, 6.5f);
        break;
    case ToolbarIcon::Up:
    case ToolbarIcon::Down: {
        const float y = icon == ToolbarIcon::Up ? 2.5f : -2.5f;
        move(-5, y);
        line(0, -y);
        line(5, y);
        break;
    }
    }
}

}
}
