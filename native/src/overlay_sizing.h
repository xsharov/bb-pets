#pragma once

#include "geometry.h"
#include "overlay_metrics.h"

#include <algorithm>
#include <cmath>

namespace cp {

struct OverlaySizing {
    int cardWidth = 100;
    int cardHeight = 100;
    int toolbar = 100;
    bool allowOffscreen = false;

    bool operator==(const OverlaySizing&) const = default;
    float CardWidth() const { return metrics::kTrayWidth * cardWidth / 100.f; }
    float CardHeight() const { return metrics::kPillHeight * cardHeight / 100.f; }
    float ToolbarScale() const { return toolbar / 100.f; }
    float ToolbarHeight() const { return metrics::kToolbarHeight * ToolbarScale(); }

    struct CardSpan {
        float left;
        float width;
    };

    CardSpan PlaceCards(float center, const RectI& work, float scale) const {
        const float margin = metrics::kScreenMargin * scale;
        const float width = std::min(CardWidth() * scale, std::max(0.f, work.Width() - 2 * margin));
        const float left = work.left + margin;
        return {std::clamp(center - width * 0.5f, left, std::max(left, work.right - margin - width)), width};
    }

    PointI Clamp(PointI anchor, const RectI& area, float scale, float mascotWidth, float mascotHeight, float buttonSpan) const {
        const float barTop = mascotHeight + metrics::kToolbarGap;
        const float width = mascotWidth * scale;
        const float inset = allowOffscreen ? (width - buttonSpan * ToolbarScale() * scale) * 0.5f : 0.f;
        const float reserve = allowOffscreen ? 0.f : metrics::kBottomReserve;
        const int32_t left = area.left - static_cast<int32_t>(std::floor(inset));
        const int32_t right = area.right - static_cast<int32_t>(std::ceil(width - inset));
        const int32_t top = allowOffscreen ? area.top - static_cast<int32_t>(std::floor(barTop * scale)) : area.top;
        const int32_t bottom = area.bottom - static_cast<int32_t>(std::ceil((barTop + ToolbarHeight() + reserve) * scale));
        return {std::clamp(anchor.x, left, std::max(left, right)), std::clamp(anchor.y, top, std::max(top, bottom))};
    }
};

}
