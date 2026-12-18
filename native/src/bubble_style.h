#pragma once

#include "geometry.h"
#include "overlay_metrics.h"
#include "session_model.h"

#include <algorithm>

namespace cp::bubble {

inline constexpr float kTitleSize = 13.0f;
inline constexpr float kSubtitleSize = 12.0f;
inline constexpr float kBadgeTextSize = 10.0f;
inline constexpr float kPatternHeight = 20.0f;
inline constexpr float kPatternAngle = -12.0f;
inline constexpr float kLineHeight = 16.0f;
inline constexpr float kLineGap = 2.0f;
inline constexpr float kPaddingX = 12.0f;
inline constexpr float kPatternWidth = metrics::kTrayWidth * metrics::kMaxScale / 100.f;
inline constexpr float kPatternCanvasHeight = metrics::kPillHeight * metrics::kMaxScale / 100.f;

inline float PaddingY(float height) {
    return (height - 2 * kLineHeight - kLineGap) * 0.5f;
}

inline constexpr float kIconSize = 16.0f;
inline constexpr float kIconGap = 10.0f;
inline constexpr float kButtonRadius = 6.0f;
inline constexpr float kDismissSize = 22.0f;
inline constexpr float kDismissInset = 8.0f;
inline constexpr float kTextInsetRight = kDismissSize + kDismissInset + 4.0f;
inline constexpr float kShadowWeights[] = {0.15f, 0.06f, 0.025f, 0.012f};

inline float PatternOpacity(bool dark) {
    return dark ? 0.035f : 0.0836f;
}

template<class Draw>
void Pattern(Harness source, Draw draw) {
    const float step = source == Harness::Codex ? 135.0f : 72.0f;
    const float reach = kPatternWidth * 0.5f + step;
    for (int row = -4; row <= 4; ++row) {
        const float offset = step * (row % 2 == 0 ? 0.625f : 0.125f);
        for (float x = offset - step * static_cast<int>(reach / step); x <= reach; x += step) {
            const float strength = std::clamp(0.65f + x / kPatternWidth, 0.42f, 1.0f);
            draw(PointF{x, row * 40.5f + 12.0f}, strength);
        }
    }
}

inline RectF DismissRect(const RectF& pill) {
    const float top = (pill.top + pill.bottom - kDismissSize) * 0.5f;
    const float right = pill.right - kDismissInset;
    return {right - kDismissSize, top, right, top + kDismissSize};
}

template<class Color>
struct Palette {
    Color material;
    Color border;
    Color shadow;
    Color text;
    Color secondary;
    Color shimmer;
    Color green;
    Color orange;
    Color red;
    Color blue;
    Color hoverOverlay;
    Color bb;
    Color codex;

    Color Brand(Harness source) const { return source == Harness::Codex ? codex : bb; }

    static constexpr Palette For(bool dark) {
        auto rgb = [](uint32_t value, float alpha = 1.0f) {
            return Color{((value >> 16) & 255) / 255.0f, ((value >> 8) & 255) / 255.0f, (value & 255) / 255.0f, alpha};
        };
        if (dark) {
            return {rgb(0x151515), rgb(0x313131), rgb(0x000000), rgb(0xC1C1C1), rgb(0x989898), rgb(0xE2E2E2),
                    rgb(0x4BC680), rgb(0xFC8C45), rgb(0xE06062), rgb(0x79A9DB), rgb(0xC1C1C1, 0.10f), rgb(0x93BAFF), rgb(0x71D8C0)};
        }
        return {rgb(0xFFFFFF), rgb(0xDFDFDF), rgb(0x333333), rgb(0x333333), rgb(0x636363), rgb(0x252525),
                rgb(0x008246), rgb(0xB0540E), rgb(0xA5000F), rgb(0x4075AA), rgb(0x333333, 0.059f), rgb(0x315CA5), rgb(0x076C5D)};
    }
};

}
