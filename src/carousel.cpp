#include "carousel.h"

#include <cmath>

void Carousel::Reset(int page_count, int page)
{
    *this = Carousel{};
    count_ = page_count > 0 ? page_count : 0;
    target_ = count_ > 0 ? Wrap(page) : 0;
    scroll_ = static_cast<float>(target_);
}

int Carousel::Wrap(int page) const
{
    if (count_ <= 0) {
        return 0;
    }
    const int m = page % count_;
    return m < 0 ? m + count_ : m;
}

int Carousel::current() const
{
    return Wrap(target_);
}

int Carousel::scroll_base() const
{
    return static_cast<int>(std::floor(scroll_));
}

void Carousel::Step(int delta)
{
    if (count_ > 1) {
        target_ += delta;
    }
}

CarouselRegion Carousel::HitTest(const CarouselLayout& layout, float x, float y) const
{
    if (layout.settings.Contains(x, y)) {
        return CarouselRegion::Settings;
    }
    if (layout.start.Contains(x, y)) {
        return CarouselRegion::Start;
    }
    if (count_ > 1 && layout.prev.Contains(x, y)) {
        return CarouselRegion::Prev;
    }
    if (count_ > 1 && layout.next.Contains(x, y)) {
        return CarouselRegion::Next;
    }
    return CarouselRegion::Page;
}

CarouselRegion Carousel::pressed() const
{
    return (was_down_ && press_inside_ && !dragging_) ? press_region_ : CarouselRegion::None;
}

float Carousel::settings_progress() const
{
    if (pressed() != CarouselRegion::Settings) {
        return 0.0f;
    }
    const float p = hold_ / kSettingsHold;
    return p > 1.0f ? 1.0f : p;
}

CarouselAction Carousel::Update(const CarouselLayout& layout, float screen_width, const Pointer& pointer, float dt)
{
    CarouselAction action = CarouselAction::None;
    const float width = screen_width > 0.0f ? screen_width : 1.0f;

    if (!pointer.down) {
        armed_ = true;
    }
    const bool pressed_now = armed_ && pointer.down && !was_down_;
    const bool released_now = !pointer.down && was_down_;

    if (pressed_now) {
        interacted_ = true;
        press_region_ = HitTest(layout, pointer.x, pointer.y);
        press_inside_ = true;
        press_x_ = last_x_ = pointer.x;
        press_y_ = last_y_ = pointer.y;
        drag_origin_ = scroll_;
        drag_target_ = target_;
        dragging_ = false;
        hold_ = 0.0f;
    }

    if (was_down_ && pointer.down) {
        last_x_ = pointer.x;
        last_y_ = pointer.y;
        const float dx = pointer.x - press_x_;
        if (!dragging_ && count_ > 1 && press_region_ != CarouselRegion::Settings &&
            std::fabs(dx) > kDragStart * width) {
            dragging_ = true;
        }
        if (dragging_) {
            scroll_ = drag_origin_ - dx / width;
        } else {
            press_inside_ = HitTest(layout, pointer.x, pointer.y) == press_region_;
            if (press_region_ == CarouselRegion::Settings && press_inside_) {
                hold_ += dt;
                if (hold_ >= kSettingsHold) {
                    action = CarouselAction::OpenSettings;
                    press_region_ = CarouselRegion::None;
                }
            }
        }
    }

    if (released_now) {
        if (dragging_) {
            const float dx = last_x_ - press_x_;
            if (dx <= -kSwipe * width) {
                target_ = drag_target_ + 1;
            } else if (dx >= kSwipe * width) {
                target_ = drag_target_ - 1;
            } else {
                target_ = static_cast<int>(std::lround(scroll_));
            }
        } else if (press_inside_) {
            switch (press_region_) {
                case CarouselRegion::Prev: Step(-1); break;
                case CarouselRegion::Next: Step(+1); break;
                case CarouselRegion::Start:
                    if (count_ > 0) {
                        action = CarouselAction::Launch;
                    }
                    break;
                default: break;
            }
        }
        dragging_ = false;
        press_region_ = CarouselRegion::None;
        press_inside_ = false;
        hold_ = 0.0f;
    }

    if (!dragging_) {
        const float diff = static_cast<float>(target_) - scroll_;
        if (std::fabs(diff) < 0.001f) {
            // Settled: fold the unwrapped position back into [0, count).
            target_ = Wrap(target_);
            scroll_ = static_cast<float>(target_);
        } else {
            const float k = dt * kSnapRate;
            scroll_ += diff * (k >= 1.0f ? 1.0f : k);
        }
    }

    was_down_ = armed_ && pointer.down;
    return action;
}
