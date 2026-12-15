#pragma once

#include "geometry.h"
#include "overlay_metrics.h"

#include <cstdint>
#include <string>

namespace cp {

enum class ToolbarButton : uint8_t { None, NewThread, Activity };
enum class ToolbarIcon : uint8_t { NewThread, Bell, Up, Down };

struct ToolbarVisual {
    RectF rect = {};
    ToolbarButton hovered = ToolbarButton::None;
    ToolbarIcon activity = ToolbarIcon::Down;
    std::wstring badge;
};

namespace toolbar {

inline constexpr float kStroke = 1.5f;
inline constexpr float kBadgeRadius = 7.0f;

struct Parts {
    RectF highlight;
    RectF divider;
    PointF compose;
    PointF activity;
    RectF badge;

    Parts(const ToolbarVisual& bar, float x, float y) {
        const float half = metrics::kToolbarWidth * 0.5f;
        const float middle = y + metrics::kToolbarHeight * 0.5f;
        const float left = bar.hovered == ToolbarButton::Activity ? x + half : x;
        highlight = {left + 4, y + 4, left + half - 4, y + metrics::kToolbarHeight - 4};
        divider = {x + half, middle - 8, x + half + 1, middle + 8};
        compose = {x + half * 0.5f, middle};
        activity = {x + half * 1.5f, middle};
        const float right = x + metrics::kToolbarWidth - 3;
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
