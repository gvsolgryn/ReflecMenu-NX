#include "layout.h"

#include <algorithm>

namespace {

// Reference geometry, in reference pixels. Changing these changes the look on
// every screen size; keep tests/layout_test.cpp in sync.
constexpr Rect kLandscapeTitle{260, 70, 1660, 750};
constexpr Rect kLandscapeName{260, 760, 1660, 830};
constexpr Rect kLandscapeDots{260, 840, 1660, 880};
constexpr Rect kLandscapeStart{610, 900, 1310, 1040};
constexpr Rect kLandscapePrev{40, 290, 200, 530};
constexpr Rect kLandscapeNext{1720, 290, 1880, 530};
constexpr Rect kLandscapeSettings{1800, 20, 1900, 120};

constexpr Rect kPortraitTitle{100, 150, 980, 1250};
constexpr Rect kPortraitName{100, 1270, 980, 1350};
constexpr Rect kPortraitDots{100, 1380, 980, 1420};
constexpr Rect kPortraitStart{190, 1480, 890, 1640};
constexpr Rect kPortraitPrev{30, 1480, 170, 1640};
constexpr Rect kPortraitNext{910, 1480, 1050, 1640};
constexpr Rect kPortraitSettings{960, 20, 1060, 120};

Rect Map(const Rect& r, float scale, float dx, float dy)
{
    return Rect{dx + r.x0 * scale, dy + r.y0 * scale, dx + r.x1 * scale, dy + r.y1 * scale};
}

}  // namespace

CarouselLayout ComputeCarouselLayout(float width, float height)
{
    CarouselLayout layout;
    layout.portrait = height > width;
    const float ref_w = layout.portrait ? kReferenceShort : kReferenceLong;
    const float ref_h = layout.portrait ? kReferenceLong : kReferenceShort;
    const float scale = std::max(0.0f, std::min(width / ref_w, height / ref_h));
    const float dx = (width - ref_w * scale) * 0.5f;
    const float dy = (height - ref_h * scale) * 0.5f;
    layout.scale = scale;

    if (layout.portrait) {
        layout.title = Map(kPortraitTitle, scale, dx, dy);
        layout.name = Map(kPortraitName, scale, dx, dy);
        layout.dots = Map(kPortraitDots, scale, dx, dy);
        layout.start = Map(kPortraitStart, scale, dx, dy);
        layout.prev = Map(kPortraitPrev, scale, dx, dy);
        layout.next = Map(kPortraitNext, scale, dx, dy);
        layout.settings = Map(kPortraitSettings, scale, dx, dy);
    } else {
        layout.title = Map(kLandscapeTitle, scale, dx, dy);
        layout.name = Map(kLandscapeName, scale, dx, dy);
        layout.dots = Map(kLandscapeDots, scale, dx, dy);
        layout.start = Map(kLandscapeStart, scale, dx, dy);
        layout.prev = Map(kLandscapePrev, scale, dx, dy);
        layout.next = Map(kLandscapeNext, scale, dx, dy);
        layout.settings = Map(kLandscapeSettings, scale, dx, dy);
    }
    return layout;
}

Rect FitContain(float image_width, float image_height, const Rect& box)
{
    if (image_width <= 0 || image_height <= 0 || box.Width() <= 0 || box.Height() <= 0) {
        return box;
    }
    const float scale = std::min(box.Width() / image_width, box.Height() / image_height);
    const float w = image_width * scale;
    const float h = image_height * scale;
    const float x = box.x0 + (box.Width() - w) * 0.5f;
    const float y = box.y0 + (box.Height() - h) * 0.5f;
    return Rect{x, y, x + w, y + h};
}

TitleWithName PlaceTitleWithName(float image_width, float image_height, const CarouselLayout& layout)
{
    const Rect fit = FitContain(image_width, image_height, layout.title);
    const float gap = layout.name.y0 - layout.title.y1;
    const float block = fit.Height() + gap + layout.name.Height();
    const float top = layout.title.y0 + (layout.name.y1 - layout.title.y0 - block) * 0.5f;
    TitleWithName placed;
    placed.image = Rect{fit.x0, top, fit.x1, top + fit.Height()};
    const float name_top = placed.image.y1 + gap;
    placed.name = Rect{layout.name.x0, name_top, layout.name.x1, name_top + layout.name.Height()};
    return placed;
}

Rect CoverUV(float image_width, float image_height, float screen_width, float screen_height)
{
    Rect uv{0.0f, 0.0f, 1.0f, 1.0f};
    if (image_width <= 0 || image_height <= 0 || screen_width <= 0 || screen_height <= 0) {
        return uv;
    }
    const float image_aspect = image_width / image_height;
    const float screen_aspect = screen_width / screen_height;
    if (image_aspect > screen_aspect) {
        const float visible = screen_aspect / image_aspect;
        uv.x0 = (1.0f - visible) / 2.0f;
        uv.x1 = 1.0f - uv.x0;
    } else if (image_aspect < screen_aspect) {
        const float visible = image_aspect / screen_aspect;
        uv.y0 = (1.0f - visible) / 2.0f;
        uv.y1 = 1.0f - uv.y0;
    }
    return uv;
}
