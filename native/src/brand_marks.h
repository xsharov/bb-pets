#pragma once

#include "geometry.h"
#include "session_model.h"

namespace cp::brand {

enum class Mark { BB, CodexIcon, CodexWord };

inline Mark Word(Harness harness) {
    return harness == Harness::Codex ? Mark::CodexWord : Mark::BB;
}

inline Mark Icon(Harness harness) {
    return harness == Harness::Codex ? Mark::CodexIcon : Mark::BB;
}

inline float IconHeight(Harness harness) {
    return harness == Harness::Codex ? 21.0f : 16.0f;
}

template<class Move, class Line, class Curve>
void Trace(Mark mark, PointF center, float height, Move move, Line line, Curve curve) {
    const RectF bounds = mark == Mark::BB ? RectF{34.5f, 25.3f, 94.5f, 72.7f}
                       : mark == Mark::CodexIcon ? RectF{27, 34, 139, 146} : RectF{6, 11, 62.5f, 25};
    const float scale = height / (bounds.bottom - bounds.top);
    auto point = [&](float x, float y) {
        return PointF{center.x + (x - (bounds.left + bounds.right) * 0.5f) * scale,
                      center.y + (y - (bounds.top + bounds.bottom) * 0.5f) * scale};
    };
    auto m = [&](float x, float y) { move(point(x, y)); };
    auto l = [&](float x, float y) { line(point(x, y)); };
    auto c = [&](float ax, float ay, float bx, float by, float x, float y) { curve(point(ax, ay), point(bx, by), point(x, y)); };

    if (mark == Mark::BB) {
        m(34.9f, 57);
        l(42.4f, 28.8f);
        c(44, 22.9f, 52.9f, 24.9f, 51.3f, 31);
        l(48.5f, 41.3f);
        c(53, 38.6f, 59.7f, 38.4f, 64.2f, 41.3f);
        l(67.6f, 28.8f);
        c(69.2f, 22.9f, 78.1f, 24.9f, 76.5f, 31);
        l(73.7f, 41.3f);
        c(83, 36.2f, 94.5f, 41, 94.5f, 52.3f);
        c(94.5f, 63.6f, 82.4f, 72.7f, 73.1f, 72.7f);
        c(68.1f, 72.7f, 64, 71, 61.5f, 67.7f);
        c(57.7f, 70.7f, 52.6f, 72.7f, 47.9f, 72.7f);
        c(38.1f, 72.7f, 33.2f, 65.6f, 34.9f, 57);
        for (const float x : {0.0f, 25.2f}) {
            m(x + 43.8f, 56.9f);
            c(x + 44.9f, 50.8f, x + 50.7f, 46, x + 55, 46);
            c(x + 59.4f, 46, x + 61.8f, 49.6f, x + 60.9f, 54.2f);
            c(x + 59.7f, 59.7f, x + 54.7f, 64.5f, x + 49.9f, 64.5f);
            c(x + 45.4f, 64.5f, x + 43.1f, 61.5f, x + 43.8f, 56.9f);
        }
        return;
    }
    if (mark == Mark::CodexIcon) {
        m(47, 54);
        c(54, 34, 77, 28, 95, 41.5f);
        c(117, 37, 135, 55, 131.8f, 76.5f);
        c(145.5f, 93, 139.3f, 117, 119, 126);
        c(111.9f, 146.4f, 88, 152.5f, 70.5f, 138.5f);
        c(48.7f, 143.1f, 30, 125.8f, 34.2f, 103.4f);
        c(20.3f, 86.6f, 26.9f, 62.6f, 47, 54);
        m(52.5f, 62.2f);
        c(44, 65.1f, 36.2f, 73.4f, 36.2f, 83.8f);
        c(36.2f, 90, 38, 94.3f, 42.6f, 99.4f);
        c(45.2f, 102.6f, 42.8f, 104.5f, 42.8f, 108.5f);
        c(42.8f, 122.6f, 55, 132.4f, 69.5f, 129.2f);
        c(72.5f, 128.5f, 73.5f, 129.8f, 76, 131.8f);
        c(89.5f, 142.1f, 106.3f, 135.2f, 110.8f, 121.2f);
        c(111.7f, 118.4f, 113, 118.4f, 116.8f, 116.8f);
        c(131.1f, 110.5f, 133.6f, 92.4f, 123.5f, 81.1f);
        c(121.2f, 78.6f, 123.1f, 76.2f, 123.1f, 71.9f);
        c(123.1f, 57.8f, 109.9f, 47, 96.4f, 50.6f);
        c(93, 51.5f, 92, 50.1f, 89.2f, 48);
        c(76.4f, 38, 59.9f, 44.5f, 55.7f, 58.8f);
        c(55.1f, 60.7f, 54.5f, 61.5f, 52.5f, 62.2f);
        m(59.3f, 78.2f);
        c(56.3f, 72.9f, 64.2f, 68.2f, 67.3f, 73.5f);
        l(75.6f, 87.6f);
        c(76.5f, 89.1f, 76.5f, 91, 75.6f, 92.5f);
        l(67.3f, 106.5f);
        c(64.2f, 111.8f, 56.3f, 107.2f, 59.3f, 102);
        l(66.3f, 90);
        m(88.6f, 99.5f);
        l(105.5f, 99.5f);
        c(111.7f, 99.5f, 111.7f, 108.8f, 105.5f, 108.8f);
        l(88.6f, 108.8f);
        c(82.4f, 108.8f, 82.4f, 99.5f, 88.6f, 99.5f);
        return;
    }

    m(19.2f, 15.9f);
    l(16.2f, 15.9f);
    c(15.7f, 14.4f, 14.6f, 13.6f, 12.9f, 13.6f);
    c(7.7f, 13.6f, 7.7f, 22.4f, 12.9f, 22.4f);
    c(14.5f, 22.4f, 15.8f, 21.5f, 16.2f, 20.1f);
    l(19.2f, 20.1f);
    c(18.5f, 23.1f, 16.2f, 25, 12.9f, 25);
    c(3.9f, 25, 3.9f, 11, 12.9f, 11);
    c(16.2f, 11, 18.6f, 13, 19.2f, 15.9f);

    auto oval = [&](float x, float rx, float ry) {
        const float dx = rx * 0.5523f;
        const float dy = ry * 0.5523f;
        m(x, 20 - ry);
        c(x + dx, 20 - ry, x + rx, 20 - dy, x + rx, 20);
        c(x + rx, 20 + dy, x + dx, 20 + ry, x, 20 + ry);
        c(x - dx, 20 + ry, x - rx, 20 + dy, x - rx, 20);
        c(x - rx, 20 - dy, x - dx, 20 - ry, x, 20 - ry);
    };
    oval(25.2f, 5, 5);
    oval(25.2f, 2.45f, 2.8f);
    m(39, 11);
    l(41.6f, 11);
    l(41.6f, 24.8f);
    l(39, 24.8f);
    l(39, 23.7f);
    c(36.5f, 26.5f, 31.4f, 24.7f, 31.4f, 20);
    c(31.4f, 15.3f, 36.5f, 13.5f, 39, 16.3f);
    oval(36.55f, 2.55f, 2.8f);

    m(52.7f, 20.7f);
    l(45.6f, 20.7f);
    c(45.9f, 23.1f, 49.1f, 23.6f, 50.1f, 21.8f);
    l(52.6f, 21.8f);
    c(52.1f, 23.8f, 50.3f, 25, 48, 25);
    c(41.2f, 25, 41.3f, 15, 48, 15);
    c(51, 15, 53.1f, 17.1f, 52.7f, 20.7f);
    m(45.7f, 19);
    c(46, 16.4f, 49.9f, 16.4f, 50.2f, 19);
    m(53, 15.2f);
    l(56, 15.2f);
    l(57.6f, 18);
    l(59.4f, 15.2f);
    l(62.2f, 15.2f);
    l(59.1f, 19.8f);
    l(62.5f, 24.8f);
    l(59.5f, 24.8f);
    l(57.6f, 21.7f);
    l(55.7f, 24.8f);
    l(52.8f, 24.8f);
    l(56.2f, 19.8f);
}

}
