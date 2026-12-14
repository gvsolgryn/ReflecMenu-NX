#include "carousel.h"
#include "check.h"
#include "layout.h"

namespace {

constexpr float kW = 1920.0f;
constexpr float kH = 1080.0f;
constexpr float kDt = 1.0f / 60.0f;

struct Driver {
    CarouselLayout layout = ComputeCarouselLayout(kW, kH);
    Carousel       carousel;

    CarouselAction Frame(bool down, float x = 0.0f, float y = 0.0f, float dt = kDt)
    {
        return carousel.Update(layout, kW, Pointer{down, x, y}, dt);
    }

    // Press and release at the center of `r`; returns the first non-None action.
    CarouselAction Tap(const Rect& r)
    {
        const float x = (r.x0 + r.x1) / 2;
        const float y = (r.y0 + r.y1) / 2;
        CarouselAction a = Frame(true, x, y);
        const CarouselAction b = Frame(false, x, y);
        return a != CarouselAction::None ? a : b;
    }

    void Settle()
    {
        for (int i = 0; i < 120; ++i) {
            Frame(false);
        }
    }

    // Drags horizontally from x0 to x1 over `steps` frames at mid height, then releases.
    void Drag(float x0, float x1, int steps = 10)
    {
        const float y = (layout.title.y0 + layout.title.y1) / 2;
        for (int i = 0; i <= steps; ++i) {
            Frame(true, x0 + (x1 - x0) * static_cast<float>(i) / static_cast<float>(steps), y);
        }
        Frame(false, x1, y);
    }
};

void TestStartsOnInitialPageAndWraps()
{
    Driver d;
    d.carousel.Reset(4, 6);
    CHECK(d.carousel.current() == 2);
    CHECK_NEAR(d.carousel.scroll(), 2);

    d.carousel.Reset(3, -1);
    CHECK(d.carousel.current() == 2);

    d.carousel.Step(+1);
    CHECK(d.carousel.current() == 0);
    d.carousel.Step(-1);
    CHECK(d.carousel.current() == 2);
}

void TestButtonsFireOnRelease()
{
    Driver d;
    d.carousel.Reset(3, 0);
    d.Frame(false);

    CHECK(d.Tap(d.layout.next) == CarouselAction::None);
    CHECK(d.carousel.current() == 1);
    CHECK(d.Tap(d.layout.prev) == CarouselAction::None);
    CHECK(d.Tap(d.layout.prev) == CarouselAction::None);
    CHECK(d.carousel.current() == 2);

    // Pressing GAME START does nothing until the finger lifts.
    const float x = (d.layout.start.x0 + d.layout.start.x1) / 2;
    const float y = (d.layout.start.y0 + d.layout.start.y1) / 2;
    CHECK(d.Frame(true, x, y) == CarouselAction::None);
    CHECK(d.carousel.pressed() == CarouselRegion::Start);
    CHECK(d.Frame(false, x, y) == CarouselAction::Launch);
    CHECK(d.carousel.interacted());
}

void TestReleaseOutsideCancels()
{
    Driver d;
    d.carousel.Reset(3, 0);
    d.Frame(false);
    const float x = (d.layout.start.x0 + d.layout.start.x1) / 2;
    const float y = (d.layout.start.y0 + d.layout.start.y1) / 2;
    d.Frame(true, x, y);
    d.Frame(true, x, d.layout.start.y0 - 50);   // slide off vertically (not a horizontal drag)
    CHECK(d.carousel.pressed() == CarouselRegion::None);
    CHECK(d.Frame(false, x, d.layout.start.y0 - 50) == CarouselAction::None);
}

void TestFingerHeldAtStartIsIgnored()
{
    // Coming back from a game with a finger on GAME START must not relaunch.
    Driver d;
    d.carousel.Reset(3, 0);
    const float x = (d.layout.start.x0 + d.layout.start.x1) / 2;
    const float y = (d.layout.start.y0 + d.layout.start.y1) / 2;
    CHECK(d.Frame(true, x, y) == CarouselAction::None);
    CHECK(d.Frame(true, x, y) == CarouselAction::None);
    CHECK(d.Frame(false, x, y) == CarouselAction::None);
    CHECK(!d.carousel.interacted());
    // After the release, a normal tap works.
    CHECK(d.Tap(d.layout.start) == CarouselAction::Launch);
}

void TestSwipe()
{
    Driver d;
    d.carousel.Reset(3, 0);
    d.Frame(false);

    // Swipe left by 20% of the width -> next page.
    d.Drag(1200, 1200 - 0.2f * kW);
    CHECK(d.carousel.current() == 1);
    d.Settle();
    CHECK_NEAR(d.carousel.scroll(), 1);

    // Swipe right -> previous page, wrapping from 0 to the last page.
    d.Drag(600, 600 + 0.2f * kW);
    d.Drag(600, 600 + 0.2f * kW);
    CHECK(d.carousel.current() == 2);

    // Short drag (below the swipe threshold) snaps back.
    d.Settle();
    d.Drag(1000, 1000 - 0.08f * kW);
    CHECK(d.carousel.current() == 2);

    // While dragging, the page follows the finger.
    d.Settle();
    const float before = d.carousel.scroll();   // unwrapped page position
    const float y = (d.layout.title.y0 + d.layout.title.y1) / 2;
    d.Frame(true, 1500, y);
    d.Frame(true, 1500 - 0.5f * kW, y);
    CHECK_NEAR(d.carousel.scroll() - before, 0.5);
    d.Frame(false, 1500 - 0.5f * kW, y);
}

void TestSwipeStartingOnStartDoesNotLaunch()
{
    Driver d;
    d.carousel.Reset(3, 0);
    d.Frame(false);
    const float x = (d.layout.start.x0 + d.layout.start.x1) / 2;
    const float y = (d.layout.start.y0 + d.layout.start.y1) / 2;
    CarouselAction last = CarouselAction::None;
    for (int i = 0; i <= 10; ++i) {
        last = d.Frame(true, x - 40.0f * static_cast<float>(i), y);
        CHECK(last == CarouselAction::None);
    }
    last = d.Frame(false, x - 400, y);
    CHECK(last == CarouselAction::None);
    CHECK(d.carousel.current() == 1);
}

void TestSinglePage()
{
    Driver d;
    d.carousel.Reset(1, 0);
    d.Frame(false);
    d.Drag(1200, 400);
    CHECK(d.carousel.current() == 0);
    CHECK_NEAR(d.carousel.scroll(), 0);
    CHECK(d.Tap(d.layout.next) == CarouselAction::None);   // arrows are hidden
    CHECK(d.carousel.current() == 0);
    CHECK(d.Tap(d.layout.start) == CarouselAction::Launch);
}

void TestSettingsLongPress()
{
    Driver d;
    d.carousel.Reset(2, 0);
    d.Frame(false);
    const float x = (d.layout.settings.x0 + d.layout.settings.x1) / 2;
    const float y = (d.layout.settings.y0 + d.layout.settings.y1) / 2;

    // A short tap does nothing.
    CHECK(d.Tap(d.layout.settings) == CarouselAction::None);

    CarouselAction action = CarouselAction::None;
    int frames = 0;
    while (action == CarouselAction::None && frames < 200) {
        action = d.Frame(true, x, y, 0.1f);
        ++frames;
        if (frames == 5) {
            CHECK(d.carousel.settings_progress() > 0.2f && d.carousel.settings_progress() < 0.5f);
        }
    }
    CHECK(action == CarouselAction::OpenSettings);
    CHECK(frames >= 15 && frames <= 17);   // ~1.5 s at 0.1 s per frame
    // Holding longer or releasing does not fire again.
    CHECK(d.Frame(true, x, y, 1.0f) == CarouselAction::None);
    CHECK(d.Frame(false, x, y) == CarouselAction::None);
}

}  // namespace

int main()
{
    TestStartsOnInitialPageAndWraps();
    TestButtonsFireOnRelease();
    TestReleaseOutsideCancels();
    TestFingerHeldAtStartIsIgnored();
    TestSwipe();
    TestSwipeStartingOnStartDoesNotLaunch();
    TestSinglePage();
    TestSettingsLongPress();
    return Finish("carousel_test");
}
