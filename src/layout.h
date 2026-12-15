#pragma once

struct Rect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;

    bool Contains(float x, float y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
    float Width() const { return x1 - x0; }
    float Height() const { return y1 - y0; }
};

// Screen regions of the carousel menu. Designed on a 1920x1080 (landscape) or
// 1080x1920 (portrait, chosen when height > width) reference canvas, scaled
// uniformly to fit the screen and centered.
struct CarouselLayout {
    bool  portrait = false;
    float scale = 1.0f;   // screen pixels per reference pixel
    Rect  title;          // title image, or the game name drawn as text
    Rect  name;           // lowest place of the name row under a title image (see PlaceTitleWithName)
    Rect  dots;           // page indicator row
    Rect  start;          // GAME START button
    Rect  prev;           // previous game
    Rect  next;           // next game
    Rect  settings;       // long-press to open settings
};

constexpr float kReferenceLong = 1920.0f;
constexpr float kReferenceShort = 1080.0f;

CarouselLayout ComputeCarouselLayout(float width, float height);

// Largest rectangle with the image aspect ratio centered inside `box`.
Rect FitContain(float image_width, float image_height, const Rect& box);

// A title image and the name row right under it. The image is fitted into
// `layout.title`; the image + gap + name row block is centered vertically in the
// area from `layout.title` to `layout.name`, so a wide image does not leave a gap
// between itself and its name. The name row spans the full `layout.name` width.
struct TitleWithName {
    Rect image;
    Rect name;
};
TitleWithName PlaceTitleWithName(float image_width, float image_height, const CarouselLayout& layout);

// UV rectangle that fills the screen with the image while keeping its aspect
// ratio (excess is cropped evenly from both sides).
Rect CoverUV(float image_width, float image_height, float screen_width, float screen_height);
