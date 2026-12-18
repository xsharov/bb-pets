#pragma once

#include "geometry.h"
#include "overlay_metrics.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace cp {

enum class TrayPlacement { Auto, Above, Below, Inverted };

struct TrayLayout {
    bool autoAbove;
    bool above;
    float petTop;
    int maxExpanded;
};

inline TrayLayout ResolveTrayLayout(TrayPlacement placement, std::optional<bool> previousAutoAbove,
                                    float petTop, float petHeight, const RectI& work, float scale, bool hasCards,
                                    float cardHeight = metrics::kPillHeight) {
    using namespace metrics;
    const float offset = petTop + petHeight * 0.5f - (work.top + work.bottom) * 0.5f;
    const bool autoAbove = previousAutoAbove && std::fabs(offset) < kTrayFlipHysteresis * scale
        ? *previousAutoAbove : offset > 0.0f;
    bool above = autoAbove;
    switch (placement) {
    case TrayPlacement::Auto: break;
    case TrayPlacement::Above: above = true; break;
    case TrayPlacement::Below: above = false; break;
    case TrayPlacement::Inverted: above = !autoAbove; break;
    }
    if (!hasCards) {
        return {autoAbove, above, petTop, kMaxExpanded};
    }

    const float inset = kScreenMargin + (above ? kTrayGapAbove : kTrayGapBelow);
    const float reserve = (inset + cardHeight + kMaxPeeks * kPeekOffset) * scale;
    if (above) {
        petTop = std::max(petTop, std::min(work.top + reserve, work.bottom - petHeight));
    } else {
        petTop = std::min(petTop, std::max(float(work.top), work.bottom - petHeight - reserve));
    }
    const float room = (above ? petTop - work.top : work.bottom - petTop - petHeight) / scale - inset;
    const int slots = static_cast<int>((room + kPillGap) / (cardHeight + kPillGap));
    return {autoAbove, above, petTop, std::clamp(slots, 1, kMaxExpanded)};
}

}
