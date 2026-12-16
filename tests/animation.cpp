#include "animation.h"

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

void TestPlusTiming() {
    const std::array animations = {PetAnim::Idle, PetAnim::RunningRight, PetAnim::RunningLeft, PetAnim::Waving,
                                   PetAnim::Jumping, PetAnim::Failed, PetAnim::Waiting, PetAnim::Running, PetAnim::Review};
    SpriteAnimator animator;
    animator.SetSpriteVersion(SpriteVersion::V2Plus, 0);
    int64_t start = 0;
    for (int row = 0; row < 9; ++row) {
        animator.Play(animations[row], start);
        for (int ms = 0; ms <= 4000; ++ms) {
            animator.Tick(start + ms);
            const auto frame = animator.Frame();
            Check(frame.row == (ms < 3000 ? row : 0));
            Check(frame.column == ms % 1000 * 24 / 1000);
            Check(animator.NextDeadlineMs() > start + ms);
            Check(animator.NextDeadlineMs() <= start + ms + 42);
        }
        start += 5000;
    }
    animator.Restart(start);
    animator.Tick(start + 2959);
    Check(animator.Frame().row == 8 && animator.Frame().column == 23);
    animator.Tick(start + 3600500);
    Check(animator.Frame().row == 0 && animator.Frame().column == 12);
    Check(animator.NextDeadlineMs() == start + 3600542);
}

void TestSwitching() {
    SpriteAnimator animator;
    animator.Play(PetAnim::Waving, 0);
    Check(animator.Frame() == SpriteFrame{3, 0, 140});
    animator.SetSpriteVersion(SpriteVersion::V2Plus, 100);
    animator.Tick(1059);
    Check(animator.Frame().column == 23);
    animator.SetReducedMotion(true, 1100);
    Check(!animator.Tick(5100));
    Check(animator.Frame().row == 3 && animator.Frame().column == 0);
    Check(animator.NextDeadlineMs() == LLONG_MAX);
    animator.SetReducedMotion(false, 5200);
    animator.Tick(5700);
    Check(animator.Frame().column == 12);
    animator.SetSpriteVersion(SpriteVersion::V2, 6000);
    Check(animator.Frame() == SpriteFrame{3, 0, 140});
    animator.Tick(6420);
    Check(animator.Frame() == SpriteFrame{3, 3, 280});
    animator.Tick(8100);
    Check(animator.Frame() == SpriteFrame{0, 0, 1680});
}

}

int main() {
    TestLayout();
    TestLook(cp::SpriteVersion::V2, 8);
    TestLook(cp::SpriteVersion::V2Plus, 24);
    TestPlusTiming();
    TestSwitching();
}
