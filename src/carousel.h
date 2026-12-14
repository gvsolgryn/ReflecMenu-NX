#pragma once

#include "layout.h"

// Pointer state for one frame (touch panel or mouse), in screen pixels.
struct Pointer {
    bool  down = false;
    float x = 0.0f;
    float y = 0.0f;
};

enum class CarouselAction { None, Launch, OpenSettings };

enum class CarouselRegion { None, Prev, Next, Start, Settings, Page };

// Page switching and button logic of the carousel menu, without drawing.
//
// - Pages wrap around. `scroll` is a continuous page position used for the
//   slide animation; the settled page is round(scroll) modulo the page count.
// - Buttons fire on release inside the button (so a swipe that starts on a
//   button does not launch). Settings fires after a long press.
// - Input is ignored until the pointer has been seen released once, so a finger
//   left on the panel when the menu appears does nothing.
class Carousel {
public:
    static constexpr float kDragStart = 0.03f;      // of screen width: movement before a drag starts
    static constexpr float kSwipe = 0.12f;          // of screen width: drag that switches page
    static constexpr float kSettingsHold = 1.5f;    // seconds
    static constexpr float kSnapRate = 14.0f;       // 1/s, exponential approach to the target page

    void Reset(int page_count, int page);

    CarouselAction Update(const CarouselLayout& layout, float screen_width, const Pointer& pointer, float dt);

    // Keyboard / programmatic page change (wraps).
    void Step(int delta);

    int page_count() const { return count_; }
    int current() const;             // page being settled on (target)
    float scroll() const { return scroll_; }
    int scroll_base() const;         // floor(scroll)
    bool interacted() const { return interacted_; }
    CarouselRegion pressed() const;  // button highlighted under the pointer
    float settings_progress() const; // 0..1 while long-pressing settings

private:
    int Wrap(int page) const;
    CarouselRegion HitTest(const CarouselLayout& layout, float x, float y) const;

    int   count_ = 0;
    int   target_ = 0;         // unwrapped
    float scroll_ = 0.0f;      // unwrapped
    bool  armed_ = false;
    bool  was_down_ = false;
    bool  interacted_ = false;
    bool  dragging_ = false;
    CarouselRegion press_region_ = CarouselRegion::None;
    bool  press_inside_ = false;
    float press_x_ = 0.0f;
    float press_y_ = 0.0f;
    float last_x_ = 0.0f;
    float last_y_ = 0.0f;
    float drag_origin_ = 0.0f;   // scroll when the press started
    int   drag_target_ = 0;      // target when the press started
    float hold_ = 0.0f;
};
