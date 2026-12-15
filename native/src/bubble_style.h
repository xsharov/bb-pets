#pragma once

#include "geometry.h"
#include "overlay_metrics.h"
#include "session_model.h"

namespace cp::bubble {

inline constexpr float kTitleSize = 13.0f;
inline constexpr float kSubtitleSize = 12.0f;
inline constexpr float kBadgeTextSize = 11.5f;
inline constexpr float kLineHeight = 16.0f;
inline constexpr float kLineGap = 2.0f;
inline constexpr float kPaddingX = 12.0f;
inline constexpr float kPaddingY = (metrics::kPillHeight - 2 * kLineHeight - kLineGap) * 0.5f;
inline constexpr float kIconSize = 16.0f;
inline constexpr float kIconGap = 10.0f;
inline constexpr float kButtonRadius = 6.0f;
inline constexpr float kDismissSize = 22.0f;
inline constexpr float kDismissInset = 8.0f;
inline constexpr float kTextInsetRight = kDismissSize + kDismissInset + 4.0f;
inline constexpr float kShadowWeights[] = {0.15f, 0.06f, 0.025f, 0.012f};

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

    Color Tone(SessionStatus status) const {
        switch (status) {
        case SessionStatus::Running: return blue;
        case SessionStatus::Waiting: return orange;
        case SessionStatus::Failed: return red;
        case SessionStatus::Review: return green;
        default: return text;
        }
    }

    static constexpr Palette For(bool dark) {
        auto rgb = [](uint32_t value, float alpha = 1.0f) {
            return Color{((value >> 16) & 255) / 255.0f, ((value >> 8) & 255) / 255.0f, (value & 255) / 255.0f, alpha};
        };
        if (dark) {
            return {rgb(0x151515), rgb(0x313131), rgb(0x000000), rgb(0xC1C1C1), rgb(0x989898), rgb(0xE2E2E2),
                    rgb(0x4BC680), rgb(0xFC8C45), rgb(0xE06062), rgb(0x79A9DB), rgb(0xC1C1C1, 0.10f)};
        }
        return {rgb(0xFFFFFF), rgb(0xDFDFDF), rgb(0x333333), rgb(0x333333), rgb(0x636363), rgb(0x252525),
                rgb(0x008246), rgb(0xB0540E), rgb(0xA5000F), rgb(0x4075AA), rgb(0x333333, 0.059f)};
    }
};

}
