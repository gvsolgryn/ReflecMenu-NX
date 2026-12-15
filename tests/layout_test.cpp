#include "check.h"
#include "layout.h"

namespace {

bool Inside(const Rect& r, float w, float h)
{
    return r.x0 >= -1e-3f && r.y0 >= -1e-3f && r.x1 <= w + 1e-3f && r.y1 <= h + 1e-3f && r.x0 < r.x1 && r.y0 < r.y1;
}

bool Overlap(const Rect& a, const Rect& b)
{
    return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}

void CheckSane(float w, float h)
{
    const CarouselLayout l = ComputeCarouselLayout(w, h);
    CHECK(l.portrait == (h > w));
    const Rect all[] = {l.title, l.name, l.dots, l.start, l.prev, l.next, l.settings};
    for (const Rect& r : all) {
        CHECK(Inside(r, w, h));
    }
    // Touch targets must not overlap each other or the title.
    const Rect buttons[] = {l.start, l.prev, l.next, l.settings};
    for (int i = 0; i < 4; ++i) {
        CHECK(!Overlap(buttons[i], l.title));
        for (int j = i + 1; j < 4; ++j) {
            CHECK(!Overlap(buttons[i], buttons[j]));
        }
    }
    CHECK(!Overlap(l.title, l.name));
    // Buttons stay large enough for a finger (the panel has ~22 px per sensor at 1080 wide).
    CHECK(l.start.Height() >= 100.0f * l.scale);
    CHECK(l.prev.Width() >= 100.0f * l.scale);
}

void TestReferenceLandscape()
{
    const CarouselLayout l = ComputeCarouselLayout(1920, 1080);
    CHECK(!l.portrait);
    CHECK_NEAR(l.scale, 1.0);
    // Prev/next sit at the left/right edges, vertically centered on the title.
    CHECK(l.prev.x1 < l.title.x0);
    CHECK(l.next.x0 > l.title.x1);
    CHECK_NEAR((l.prev.y0 + l.prev.y1) / 2, (l.title.y0 + l.title.y1) / 2);
    // GAME START is centered below the title.
    CHECK_NEAR((l.start.x0 + l.start.x1) / 2, 960);
    CHECK(l.start.y0 > l.dots.y1);
    CHECK(l.start.y1 <= 1080);
}

void TestReferencePortrait()
{
    const CarouselLayout l = ComputeCarouselLayout(1080, 1920);
    CHECK(l.portrait);
    CHECK_NEAR(l.scale, 1.0);
    CHECK_NEAR((l.start.x0 + l.start.x1) / 2, 540);
    // Prev / start / next share one row below the title.
    CHECK(l.prev.y0 > l.title.y1 && l.next.y0 > l.title.y1);
    CHECK(l.prev.x1 < l.start.x0 && l.start.x1 < l.next.x0);
}

void TestScalesAndCenters()
{
    const CarouselLayout half = ComputeCarouselLayout(960, 540);
    CHECK_NEAR(half.scale, 0.5);
    CHECK_NEAR(half.start.x0, 305);

    // 4:3 landscape: limited by width, centered vertically.
    const CarouselLayout four_three = ComputeCarouselLayout(1024, 768);
    CHECK_NEAR(four_three.scale, 1024.0 / 1920.0);
    const float used = 1080.0f * four_three.scale;
    CHECK_NEAR(four_three.title.y0, (768 - used) / 2 + 70 * four_three.scale);

    const float sizes[][2] = {{1920, 1080}, {1080, 1920}, {1280, 720}, {1024, 768},
                              {768, 1024},  {800, 1280},  {1366, 768}};
    for (const auto& size : sizes) {
        CheckSane(size[0], size[1]);
    }
}

void TestFitContain()
{
    const Rect box{100, 100, 500, 300};   // 400 x 200
    const Rect wide = FitContain(1600, 400, box);   // 4:1 -> 400 x 100, centered vertically
    CHECK_NEAR(wide.x0, 100);
    CHECK_NEAR(wide.x1, 500);
    CHECK_NEAR(wide.y0, 150);
    CHECK_NEAR(wide.y1, 250);

    const Rect tall = FitContain(100, 200, box);    // 1:2 -> 100 x 200, centered horizontally
    CHECK_NEAR(tall.x0, 250);
    CHECK_NEAR(tall.x1, 350);
    CHECK_NEAR(tall.y0, 100);
    CHECK_NEAR(tall.y1, 300);

    const Rect bad = FitContain(0, 10, box);
    CHECK_NEAR(bad.x0, box.x0);
    CHECK_NEAR(bad.y1, box.y1);
}

void TestTitleWithName()
{
    // Landscape reference: title 70..750, gap 10, name row 70 tall, area 70..830.
    const CarouselLayout l = ComputeCarouselLayout(1920, 1080);

    // Wide 1400x340 image: block 340 + 10 + 70 = 420 centered in 760 -> starts at 240.
    const TitleWithName wide = PlaceTitleWithName(1400, 340, l);
    CHECK_NEAR(wide.image.y0, 240);
    CHECK_NEAR(wide.image.y1, 580);
    CHECK_NEAR(wide.name.y0, 590);
    CHECK_NEAR(wide.name.y1, 660);
    CHECK_NEAR(wide.name.x0, l.name.x0);
    CHECK_NEAR(wide.name.x1, l.name.x1);

    // Image filling the title height keeps the fixed name row.
    const TitleWithName tall = PlaceTitleWithName(500, 1000, l);
    CHECK_NEAR(tall.image.y0, l.title.y0);
    CHECK_NEAR(tall.image.y1, l.title.y1);
    CHECK_NEAR(tall.name.y0, l.name.y0);
    CHECK_NEAR(tall.name.y1, l.name.y1);

    // Every shape and screen: name under the image, inside the title..name area.
    const float sizes[][2] = {{1920, 1080}, {1080, 1920}, {1280, 720}, {768, 1024}};
    const float images[][2] = {{1600, 200}, {1400, 680}, {680, 1400}, {100, 100}};
    for (const auto& size : sizes) {
        const CarouselLayout s = ComputeCarouselLayout(size[0], size[1]);
        for (const auto& image : images) {
            const TitleWithName p = PlaceTitleWithName(image[0], image[1], s);
            CHECK(p.image.y0 >= s.title.y0 - 1e-3f);
            CHECK(p.name.y1 <= s.name.y1 + 1e-3f);
            CHECK(p.image.y1 < p.name.y0);
            CHECK(p.image.x0 >= s.title.x0 - 1e-3f && p.image.x1 <= s.title.x1 + 1e-3f);
            CHECK_NEAR(p.name.Height(), s.name.Height());
        }
    }
}

void TestCoverUV()
{
    const Rect same = CoverUV(1920, 1080, 1280, 720);
    CHECK_NEAR(same.x0, 0);
    CHECK_NEAR(same.x1, 1);
    CHECK_NEAR(same.y0, 0);
    CHECK_NEAR(same.y1, 1);

    // Landscape image on a portrait screen: crop the sides, keep full height.
    const Rect portrait = CoverUV(1920, 1080, 1080, 1920);
    const double visible = (1080.0 / 1920.0) / (1920.0 / 1080.0);
    CHECK_NEAR(portrait.x1 - portrait.x0, visible);
    CHECK_NEAR(portrait.x0, (1 - visible) / 2);
    CHECK_NEAR(portrait.y0, 0);
    CHECK_NEAR(portrait.y1, 1);

    // Square image on a landscape screen: crop top and bottom.
    const Rect square = CoverUV(100, 100, 200, 100);
    CHECK_NEAR(square.x0, 0);
    CHECK_NEAR(square.y0, 0.25);
    CHECK_NEAR(square.y1, 0.75);
}

}  // namespace

int main()
{
    TestReferenceLandscape();
    TestReferencePortrait();
    TestScalesAndCenters();
    TestFitContain();
    TestTitleWithName();
    TestCoverUV();
    return Finish("layout_test");
}
