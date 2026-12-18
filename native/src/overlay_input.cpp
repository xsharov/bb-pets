#include "overlay.h"

#include "log.h"
#include "overlay_metrics.h"
#include "util.h"

#include <algorithm>
#include <cmath>

namespace cp {

using namespace metrics;

namespace {

bool Contains(const RectF& rect, PointF point) {
    return point.x >= rect.left && point.x < rect.right && point.y >= rect.top && point.y < rect.bottom;
}

bool ContainsRounded(const RectF& rect, PointF point, float radius = kPillRadius) {
    if (!Contains(rect, point)) {
        return false;
    }
    radius = std::min(radius, (rect.bottom - rect.top) * 0.5f);
    const float cx = std::clamp(point.x, rect.left + radius, rect.right - radius);
    const float cy = std::clamp(point.y, rect.top + radius, rect.bottom - radius);
    const float dx = point.x - cx;
    const float dy = point.y - cy;
    return dx * dx + dy * dy <= radius * radius;
}

int64_t Ticks() {
    return static_cast<int64_t>(MonotonicMs());
}

}

Overlay::Hit Overlay::HitTest(PointI clientPx) const {
    if (!layoutValid_) {
        return {};
    }
    const PointF point = {clientPx.x / layout_.scale, clientPx.y / layout_.scale};
    if (ContainsRounded(layout_.toolbar, point, kToolbarRadius * sizing_.ToolbarScale())) {
        return {HitPart::Toolbar, -1, toolbarButtons_.ButtonAt(point.x - layout_.toolbar.left, sizing_.ToolbarScale())};
    }
    if ((hover_.part == HitPart::Pill || hover_.part == HitPart::Dismiss) && hover_.pill >= 0 && hover_.pill < static_cast<int>(pills_.size())) {
        const PillState& pill = pills_[static_cast<size_t>(hover_.pill)];
        const RectF dismiss = Renderer::DismissRect(PillRect(pill));
        if (!pill.leaving && pill.depth == 0 && Contains(dismiss, point)) {
            return {HitPart::Dismiss, hover_.pill};
        }
    }
    for (int depth = 0; depth <= kMaxPeeks; ++depth) {
        for (size_t i = 0; i < pills_.size(); ++i) {
            const PillState& pill = pills_[i];
            if (pill.leaving || pill.depth != depth || pill.opacity < 0.3f || pill.targetOpacity <= 0.0f) {
                continue;
            }
            if (ContainsRounded(PillRect(pill), point)) {
                return {pill.contentVisible && depth == 0 ? HitPart::Pill : HitPart::Peek, static_cast<int>(i)};
            }
        }
    }
    if (Contains(MascotHitRect(), point)) {
        return {HitPart::Mascot, -1};
    }
    return {};
}

void Overlay::UpdateHover(const Hit& hit) {
    const int64_t now = Ticks();
    if (LogEnabled() && !(hit == hover_)) {
        LogLine("hover " + std::to_string(static_cast<int>(hover_.part)) + ":" + std::to_string(hover_.pill) + " -> " + std::to_string(static_cast<int>(hit.part)) + ":" +
                std::to_string(hit.pill) + " expanded=" + std::to_string(expanded_));
    }
    const bool mascotHover = hit.part == HitPart::Mascot;
    bool changed = false;
    if (mascotHover != hoverMascot_) {
        hoverMascot_ = mascotHover;
        if (hoverMascot_ && lookFrame_.has_value()) {
            lookFrame_.reset();
        }
        RefreshAnim(now);
        changed = true;
    }
    if (hit.IsTray()) {
        if (collapsePending_) {
            window_.KillTimer(kCollapseTimer);
            collapsePending_ = false;
        }
        if (!expanded_ && VisibleNoticeCount() > 1) {
            hover_ = hit;
            SetExpanded(true);
            return;
        }
    } else if (expanded_ && !collapsePending_) {
        collapsePending_ = true;
        window_.SetTimer(kCollapseTimer, kCollapseDelayMs);
    }
    if (!(hit == hover_)) {
        hover_ = hit;
        changed = true;
    }
    if (changed) {
        Render(true);
        ScheduleTimer();
    }
}

void Overlay::PollHover() {
    if (pressed_ || !layoutValid_ || (hover_.part == HitPart::None && !hoverMascot_ && !expanded_)) {
        return;
    }
    const PointI cursor = CursorPosition();
    const RectI& window = layout_.window;
    Hit hit;
    if (cursor.x >= window.left && cursor.x < window.right && cursor.y >= window.top && cursor.y < window.bottom) {
        hit = HitTest(PointI{cursor.x - window.left, cursor.y - window.top});
    }
    const bool collapseNeeded = expanded_ && !hit.IsTray() && !collapsePending_;
    if (!(hit == hover_) || (hit.part == HitPart::Mascot) != hoverMascot_ || collapseNeeded) {
        UpdateHover(hit);
    }
}

void Overlay::FinishPressIfReleased() {
    if (!pressed_) {
        return;
    }
    if (PrimaryButtonDown()) {
        return;
    }
    const PointI cursor = window_.ScreenToClient(CursorPosition());
    LogLine("button released without WM_LBUTTONUP");
    OnPrimaryUp(cursor);
}

void Overlay::OnPointerMove(PointI clientPx, bool primaryDown) {
    if (pressed_ && !primaryDown) {
        LogLine("mouse move without button during press");
        OnPrimaryUp(clientPx);
        return;
    }
    window_.TrackPointerLeave();
    if (pressed_ && (pressHit_.part == HitPart::Mascot || (sizing_.allowOffscreen && pressHit_.part == HitPart::Toolbar))) {
        const PointI cursor = CursorPosition();
        const int32_t dx = cursor.x - pressCursor_.x;
        const int32_t dy = cursor.y - pressCursor_.y;
        if (!dragging_ && (std::abs(dx) >= kDragThresholdPx || std::abs(dy) >= kDragThresholdPx)) {
            dragging_ = true;
            snapping_ = false;
            lookFrame_.reset();
            hoverMascot_ = false;
            lastDragX_ = pressCursor_.x;
            ScheduleTimer();
        }
        return;
    }
    UpdateHover(HitTest(clientPx));
}

void Overlay::OnPointerLeave() {
    LogLine("mouse leave");
    if (pressed_) {
        return;
    }
    UpdateHover(Hit{});
}

void Overlay::OnPrimaryDown(PointI clientPx) {
    const Hit hit = HitTest(clientPx);
    if (LogEnabled()) {
        LogLine("left down at " + std::to_string(clientPx.x) + "," + std::to_string(clientPx.y) + " part=" + std::to_string(static_cast<int>(hit.part)));
    }
    if (hit.part == HitPart::None) {
        return;
    }
    pressed_ = true;
    dragging_ = false;
    pressHit_ = hit;
    pressCursor_ = CursorPosition();
    if (hit.part == HitPart::Mascot || (sizing_.allowOffscreen && hit.part == HitPart::Toolbar)) {
        const float scale = layout_.scale;
        const float mascotW = mascotWidth_ * scale;
        const float mascotH = MascotHeightDip() * scale;
        const float petTop = layout_.window.top + layout_.mascot.top * scale;
        grabFractionX_ = (pressCursor_.x - anchor_.x) / mascotW;
        grabFractionY_ = (pressCursor_.y - petTop) / mascotH;
        transientAnim_.reset();
        snapping_ = false;
    }
    window_.Capture();
    ScheduleTimer();
}

void Overlay::OnPrimaryUp(PointI clientPx) {
    if (LogEnabled()) {
        LogLine("left up at " + std::to_string(clientPx.x) + "," + std::to_string(clientPx.y) + " pressed=" + std::to_string(pressed_) + " dragging=" + std::to_string(dragging_));
    }
    if (!pressed_) {
        return;
    }
    const bool wasDragging = dragging_;
    const Hit pressed = pressHit_;
    pressed_ = false;
    dragging_ = false;
    window_.ReleaseCapture();
    const int64_t now = Ticks();
    if (wasDragging) {
        const PointI cursor = CursorPosition();
        MoveAnchor(DragAnchor(cursor));
        transientAnim_.reset();
        RefreshAnim(now);
        if (AltKeyDown()) {
            StartSnap(cursor);
        } else {
            PersistPosition();
        }
        Render(true);
        ScheduleTimer();
        UpdateHover(HitTest(clientPx));
        return;
    }
    const Hit released = HitTest(clientPx);
    if (pressed.part != HitPart::Mascot && released != pressed) {
        return;
    }
    switch (pressed.part) {
    case HitPart::Mascot:
        if (callbacks_.mascotClicked) {
            callbacks_.mascotClicked();
        }
        break;
    case HitPart::Toolbar:
        if (pressed.button == ToolbarButton::Activity) {
            if (callbacks_.activityVisibilityRequested) callbacks_.activityVisibilityRequested(!activityVisible_);
        } else if (callbacks_.shortcutClicked) {
            callbacks_.shortcutClicked(pressed.button);
        }
        break;
    case HitPart::Peek:
        SetExpanded(true);
        break;
    case HitPart::Pill:
        if (pressed.pill >= 0 && pressed.pill < static_cast<int>(pills_.size()) && callbacks_.openNotice) {
            const Notice notice = pills_[static_cast<size_t>(pressed.pill)].notice;
            callbacks_.openNotice(notice);
        }
        break;
    case HitPart::Dismiss:
        if (pressed.pill >= 0 && pressed.pill < static_cast<int>(pills_.size()) && callbacks_.dismissNotice) {
            const Notice notice = pills_[static_cast<size_t>(pressed.pill)].notice;
            hover_ = Hit{};
            callbacks_.dismissNotice(notice);
        }
        break;
    case HitPart::None:
        break;
    }
}

void Overlay::OnSecondaryUp(PointI clientPx) {
    const Hit hit = HitTest(clientPx);
    const PointI screen = window_.ClientToScreen(clientPx);
    if ((hit.part == HitPart::Pill || hit.part == HitPart::Dismiss) && hit.pill >= 0 && hit.pill < static_cast<int>(pills_.size())) {
        if (callbacks_.noticeMenu) {
            const Notice notice = pills_[static_cast<size_t>(hit.pill)].notice;
            callbacks_.noticeMenu(notice, screen);
        }
        return;
    }
    if (callbacks_.contextMenu) {
        callbacks_.contextMenu(screen);
    }
}

void Overlay::OnWheel(int delta) {
    if (!Expanded()) {
        return;
    }
    const int count = VisibleNoticeCount();
    const int capacity = ExpandedCapacity();
    if (count <= capacity) {
        return;
    }
    const int direction = (delta > 0) == layout_.trayAbove ? 1 : -1;
    const int next = std::clamp(scrollOffset_ + direction, 0, count - capacity);
    if (next == scrollOffset_) {
        return;
    }
    scrollOffset_ = next;
    lastAnimationMs_ = MonotonicMs();
    UpdatePillTargets();
    Render(true);
    ScheduleTimer();
}

void Overlay::OnCaptureLost() {
    if (LogEnabled()) {
        LogLine("capture lost pressed=" + std::to_string(pressed_) + " dragging=" + std::to_string(dragging_));
    }
    if (!pressed_) {
        return;
    }
    const bool wasDragging = dragging_;
    pressed_ = false;
    dragging_ = false;
    if (wasDragging) {
        const PointI cursor = CursorPosition();
        MoveAnchor(DragAnchor(cursor));
        transientAnim_.reset();
        RefreshAnim(Ticks());
        PersistPosition();
        Render(true);
        ScheduleTimer();
    }
}

CursorShape Overlay::CursorAt(PointI client) {
    if (dragging_) {
        return CursorShape::Move;
    }
    return HitTest(client).part == HitPart::None ? CursorShape::Arrow : CursorShape::Hand;
}

bool Overlay::Interactive(PointI client) {
    return pressed_ || HitTest(client).part != HitPart::None;
}

void Overlay::StartSnap(PointI cursor) {
    const RectI work = DisplayFromPoint(cursor).work;
    const float scale = layout_.scale;
    const float width = mascotWidth_ * scale;
    const float height = PetHeightDip() * scale;
    const float workWidth = static_cast<float>(work.right - work.left);
    const float fraction = (cursor.x - work.left) / std::max(1.0f, workWidth);
    const float margin = kSnapMargin * scale;
    const float snapWidth = sizing_.allowOffscreen ? toolbarButtons_.Width() * sizing_.ToolbarScale() * scale : width;
    const float span = std::min(snapWidth, workWidth - 2.0f * margin);
    float centerX = (work.left + work.right) * 0.5f;
    if (fraction < 1.0f / 3.0f) {
        centerX = work.left + margin + span * 0.5f;
    } else if (fraction >= 2.0f / 3.0f) {
        centerX = work.right - margin - span * 0.5f;
    }
    const bool top = cursor.y < (work.top + work.bottom) * 0.5f;
    const float centerY = top ? work.top + margin + height * 0.5f : work.bottom - margin - height * 0.5f;
    snapTarget_ = PointI{static_cast<int32_t>(std::lround(centerX - width * 0.5f)), static_cast<int32_t>(std::lround(centerY - height * 0.5f))};
    snapTarget_ = ClampAnchor(snapTarget_, work, scale);
    snapX_ = static_cast<float>(anchor_.x);
    snapY_ = static_cast<float>(anchor_.y);
    snapVx_ = 0.0f;
    snapVy_ = 0.0f;
    snapStartMs_ = MonotonicMs();
    snapLastMs_ = snapStartMs_;
    snapping_ = true;
}

void Overlay::PersistPosition() {
    if (callbacks_.positionChanged) {
        callbacks_.positionChanged(MonitorKey(), anchor_);
    }
}

}
