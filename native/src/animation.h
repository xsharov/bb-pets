#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace cp {

enum class SpriteVersion : uint8_t { V1, V2, V2Plus };

enum class PetAnim : uint8_t {
    Idle,
    RunningRight,
    RunningLeft,
    Waving,
    Jumping,
    Failed,
    Waiting,
    Running,
    Review,
};

struct SpriteFrame {
    int row = 0;
    int column = 0;
    int durationMs = 0;
    bool operator==(const SpriteFrame&) const = default;
};

constexpr int kSpriteColumns = 8;
constexpr int kSpriteColumnsV2Plus = kSpriteColumns * 3;
constexpr int kSpriteRowsV1 = 9;
constexpr int kSpriteRowsV2 = 11;
constexpr int kDefaultPlusDurationMs = 6600;
constexpr int kCellWidth = 192;
constexpr int kCellHeight = 208;
constexpr float kCellAspect = static_cast<float>(kCellWidth) / kCellHeight;

struct SpriteLayout {
    SpriteVersion version = SpriteVersion::V1;
    float cellWidth = kCellWidth;
    float cellHeight = kCellHeight;

    int Columns() const { return version == SpriteVersion::V2Plus ? kSpriteColumnsV2Plus : kSpriteColumns; }
    int Rows() const { return version == SpriteVersion::V1 ? kSpriteRowsV1 : kSpriteRowsV2; }
    std::optional<SpriteFrame> LookFrameToward(float dx, float dy) const;
};

std::optional<SpriteLayout> ResolveSpriteLayout(size_t width, size_t height, SpriteVersion declaredVersion);

class SpriteAnimator {
public:
    void Configure(SpriteVersion version, int64_t nowMs, int64_t animationDurationMs = kDefaultPlusDurationMs);
    void Play(PetAnim anim, int64_t nowMs);
    void Restart(int64_t nowMs);
    bool Tick(int64_t nowMs);
    SpriteFrame Frame() const;
    int64_t NextDeadlineMs() const;
    PetAnim Anim() const { return anim_; }
    void SetReducedMotion(bool reduced, int64_t nowMs);

private:
    void Build();

    SpriteVersion version_ = SpriteVersion::V1;
    int plusDurationMs_ = kDefaultPlusDurationMs;
    PetAnim anim_ = PetAnim::Idle;
    bool started_ = false;
    bool reducedMotion_ = false;
    std::vector<SpriteFrame> frames_;
    size_t loopStart_ = 0;
    int loopDurationMs_ = 0;
    size_t index_ = 0;
    int64_t frameStartMs_ = 0;
};

}
