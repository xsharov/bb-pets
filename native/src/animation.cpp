#include "animation.h"

#include <climits>
#include <cmath>

namespace cp {

namespace {

constexpr int kSlowIdleFactor = 6;
constexpr int kLegacyRepeatCount = 3;

std::vector<SpriteFrame> PlusFrames(PetAnim anim, int durationMs) {
    std::vector<SpriteFrame> frames;
    frames.reserve(kSpriteColumnsV2Plus);
    int startMs = 0;
    for (int column = 0; column < kSpriteColumnsV2Plus; ++column) {
        const int endMs = ((column + 1) * durationMs + kSpriteColumnsV2Plus - 1) / kSpriteColumnsV2Plus;
        frames.push_back({static_cast<int>(anim), column, endMs - startMs});
        startMs = endMs;
    }
    return frames;
}

std::vector<SpriteFrame> Strip(int row, int count, int durationMs, int lastDurationMs) {
    std::vector<SpriteFrame> frames;
    frames.reserve(static_cast<size_t>(count));
    for (int column = 0; column < count; ++column) {
        frames.push_back({row, column, column == count - 1 ? lastDurationMs : durationMs});
    }
    return frames;
}

std::vector<SpriteFrame> SlowIdleFrames() {
    std::vector<SpriteFrame> frames = {{0, 0, 280}, {0, 1, 110}, {0, 2, 110}, {0, 3, 140}, {0, 4, 140}, {0, 5, 320}};
    for (SpriteFrame& frame : frames) {
        frame.durationMs *= kSlowIdleFactor;
    }
    return frames;
}

std::vector<SpriteFrame> LegacyFrames(PetAnim anim) {
    switch (anim) {
    case PetAnim::Idle:
        return SlowIdleFrames();
    case PetAnim::RunningRight:
        return Strip(1, 8, 120, 220);
    case PetAnim::RunningLeft:
        return Strip(2, 8, 120, 220);
    case PetAnim::Waving:
        return Strip(3, 4, 140, 280);
    case PetAnim::Jumping:
        return Strip(4, 5, 140, 280);
    case PetAnim::Failed:
        return Strip(5, 8, 140, 240);
    case PetAnim::Waiting:
        return Strip(6, 6, 150, 260);
    case PetAnim::Running:
        return Strip(7, 6, 120, 220);
    case PetAnim::Review:
        return Strip(8, 6, 150, 280);
    }
    return SlowIdleFrames();
}

}

std::optional<SpriteLayout> ResolveSpriteLayout(size_t width, size_t height, SpriteVersion declaredVersion) {
    if (width < kSpriteColumns || height == 0) {
        return std::nullopt;
    }
    SpriteLayout layout;
    const bool plusGrid = width % kSpriteColumnsV2Plus == 0 && height % kSpriteRowsV2 == 0 &&
                          width / kSpriteColumnsV2Plus * kCellHeight == height / kSpriteRowsV2 * kCellWidth;
    if (plusGrid) {
        layout.version = SpriteVersion::V2Plus;
    } else if (declaredVersion == SpriteVersion::V2Plus) {
        return std::nullopt;
    } else {
        const float expectedCell = static_cast<float>(width) / kSpriteColumns / kCellAspect;
        const auto rows = std::lround(static_cast<float>(height) / expectedCell);
        if (rows >= kSpriteRowsV2 || (declaredVersion == SpriteVersion::V2 && rows > kSpriteRowsV1)) {
            layout.version = SpriteVersion::V2;
        }
    }
    layout.cellWidth = static_cast<float>(width) / layout.Columns();
    layout.cellHeight = static_cast<float>(height) / layout.Rows();
    return layout;
}

void SpriteAnimator::Build() {
    frames_.clear();
    index_ = 0;
    loopStart_ = 0;
    loopDurationMs_ = 0;
    if (reducedMotion_) {
        frames_.push_back({static_cast<int>(anim_), 0, 0});
        return;
    }
    const bool plus = version_ == SpriteVersion::V2Plus;
    if (anim_ != PetAnim::Idle) {
        const auto cycle = plus ? PlusFrames(anim_, plusDurationMs_) : LegacyFrames(anim_);
        const int repeats = plus ? 1 : kLegacyRepeatCount;
        for (int i = 0; i < repeats; ++i) {
            frames_.insert(frames_.end(), cycle.begin(), cycle.end());
        }
    }
    loopStart_ = frames_.size();
    const auto idle = plus ? PlusFrames(PetAnim::Idle, plusDurationMs_) : SlowIdleFrames();
    for (const auto& frame : idle) {
        loopDurationMs_ += frame.durationMs;
    }
    frames_.insert(frames_.end(), idle.begin(), idle.end());
}

void SpriteAnimator::Configure(SpriteVersion version, int64_t nowMs, int64_t animationDurationMs) {
    version_ = version;
    plusDurationMs_ = animationDurationMs >= 400 && animationDurationMs <= 10000 ? static_cast<int>(animationDurationMs) : kDefaultPlusDurationMs;
    Restart(nowMs);
}

void SpriteAnimator::Play(PetAnim anim, int64_t nowMs) {
    if (started_ && anim == anim_) {
        return;
    }
    anim_ = anim;
    Restart(nowMs);
}

void SpriteAnimator::Restart(int64_t nowMs) {
    started_ = true;
    Build();
    frameStartMs_ = nowMs;
}

void SpriteAnimator::SetReducedMotion(bool reduced, int64_t nowMs) {
    if (reduced == reducedMotion_) {
        return;
    }
    reducedMotion_ = reduced;
    Restart(nowMs);
}

bool SpriteAnimator::Tick(int64_t nowMs) {
    if (frames_.size() <= 1) {
        return false;
    }
    bool changed = false;
    while (nowMs - frameStartMs_ >= frames_[index_].durationMs) {
        frameStartMs_ += frames_[index_].durationMs;
        if (++index_ == frames_.size()) {
            index_ = loopStart_;
            frameStartMs_ = nowMs - (nowMs - frameStartMs_) % loopDurationMs_;
        }
        changed = true;
    }
    return changed;
}

SpriteFrame SpriteAnimator::Frame() const {
    if (frames_.empty()) {
        return {};
    }
    return frames_[index_];
}

int64_t SpriteAnimator::NextDeadlineMs() const {
    if (frames_.size() <= 1) {
        return LLONG_MAX;
    }
    return frameStartMs_ + frames_[index_].durationMs;
}

std::optional<SpriteFrame> SpriteLayout::LookFrameToward(float dx, float dy) const {
    if (version == SpriteVersion::V1 || std::hypot(dx, dy) <= 1.0f) {
        return std::nullopt;
    }
    constexpr double kPi = 3.14159265358979323846;
    double degrees = std::atan2(static_cast<double>(dx), static_cast<double>(-dy)) * 180.0 / kPi;
    degrees = std::fmod(degrees + 360.0, 360.0);
    const int directions = (Rows() - kSpriteRowsV1) * Columns();
    const int index = static_cast<int>(std::lround(degrees * directions / 360.0)) % directions;
    return SpriteFrame{kSpriteRowsV1 + index / Columns(), index % Columns(), 0};
}

}
