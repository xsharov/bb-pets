#pragma once

#include "geometry.h"
#include "overlay_metrics.h"
#include "session_model.h"

#include <array>
#include <cstdint>
#include <string>

namespace cp {

enum class ToolbarButton : uint8_t { None, NewBB, NewCodex, Activity };
enum class ToolbarIcon : uint8_t { NewThread, Bell, Up, Down };

struct ToolbarVisual {
    RectF rect = {};
    Harnesses harnesses;
    ToolbarButton hovered = ToolbarButton::None;
    ToolbarIcon activity = ToolbarIcon::Down;
    std::wstring badge;
};

namespace toolbar {

inline constexpr float kStroke = 1.5f;
inline constexpr float kBadgeRadius = 7.0f;
inline constexpr float kBBWidth = 56;
inline constexpr float kCodexWidth = 76;
inline constexpr float kActivityWidth = 40;

inline float Width(Harnesses sources) {
    return (sources.bb ? kBBWidth : 0) + (sources.codex ? kCodexWidth : 0) + kActivityWidth;
}

inline ToolbarButton ButtonAt(Harnesses sources, float x) {
    if (sources.bb && x < kBBWidth) return ToolbarButton::NewBB;
    if (sources.codex && x < Width(sources) - kActivityWidth) return ToolbarButton::NewCodex;
    return ToolbarButton::Activity;
}

struct Compose {
    Harness harness = Harness::None;
    PointF pencil;
    RectF label;
    RectF divider;
};

struct Parts {
    RectF highlight;
    std::array<Compose, 2> compose = {};
    PointF activity;
    RectF badge;

    Parts(const ToolbarVisual& bar, float x, float y) {
        const float middle = y + metrics::kToolbarHeight * 0.5f;
        size_t index = 0;
        auto add = [&](Harness source, ToolbarButton button, float width) {
            const float edge = x + width;
            compose[index++] = {source, {x + 18, middle}, {x + 30, middle - 8, edge - 8, middle + 8},
                                {edge, middle - 8, edge + 1, middle + 8}};
            if (bar.hovered == button) highlight = {x + 4, y + 4, edge - 4, y + metrics::kToolbarHeight - 4};
            x = edge;
        };
        if (bar.harnesses.bb) add(Harness::BB, ToolbarButton::NewBB, kBBWidth);
        if (bar.harnesses.codex) add(Harness::Codex, ToolbarButton::NewCodex, kCodexWidth);
        if (bar.hovered == ToolbarButton::Activity) highlight = {x + 4, y + 4, x + kActivityWidth - 4, y + metrics::kToolbarHeight - 4};
        activity = {x + kActivityWidth * 0.5f, middle};
        const float right = x + kActivityWidth - 3;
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
