#pragma once

// The setting "aspect" for the code of the game: how a picture that shows more than that of the Wii version
// (tns::config::getViewExtent) is made. The frame buffer keeps its 640x448 pixels and covers the whole
// window.
//
//   Perspective pictures  C_MTXPerspective and atn::Frustum show more of the world.
//   2D layers             Their 640x448 units, the layout, keep the shape and the place in the middle that
//                         they have on the Wii. The window goes on beyond them, on one pair of sides.
//
// Without the setting the extent is exactly 1, and each function gives exactly what the game had before.

#include "tns/config.hpp"

namespace tns {
namespace widescreen {

inline bool isExtended() {
    const config::ViewExtent extent = config::getViewExtent();
    return extent.x != 1.0f || extent.y != 1.0f;
}

struct Edges {
    float left, top, right, bottom;
};

// Of the window, in units of a layout with this size.
inline Edges getWindowEdges(float width, float height) {
    const config::ViewExtent extent = config::getViewExtent();
    const float x = 0.5f * width, y = 0.5f * height;
    return {x - x * extent.x, y - y * extent.y, x + x * extent.x, y + y * extent.y};
}

// A point of the frame buffer in the layout.
inline void toLayout(float& x, float& y, float width, float height) {
    const config::ViewExtent extent = config::getViewExtent();
    if (extent.x != 1.0f) {
        x = 0.5f * width + (x - 0.5f * width) * extent.x;
    }
    if (extent.y != 1.0f) {
        y = 0.5f * height + (y - 0.5f * height) * extent.y;
    }
}

// A rectangle of the layout in the frame buffer, for what does not go through a projection.
template <typename T>
void toFrameBuffer(T& x, T& y, T& w, T& h, float width, float height) {
    const config::ViewExtent extent = config::getViewExtent();
    if (extent.x != 1.0f) {
        x = static_cast<T>(0.5f * width + (static_cast<float>(x) - 0.5f * width) / extent.x);
        w = static_cast<T>(static_cast<float>(w) / extent.x);
    }
    if (extent.y != 1.0f) {
        y = static_cast<T>(0.5f * height + (static_cast<float>(y) - 0.5f * height) / extent.y);
        h = static_cast<T>(static_cast<float>(h) / extent.y);
    }
}

// Fades, filters and bars are as wide or as high as the layout. Where they touch its edges they go on to
// those of the window. Other rectangles stay.
inline void extendRect(float& x, float& y, float& w, float& h, float width, float height) {
    if (!isExtended()) {
        return;
    }
    constexpr float tolerance = 1.0f;
    const bool isLeft = x <= tolerance, isRight = x + w >= width - tolerance;
    const bool isTop = y <= tolerance, isBottom = y + h >= height - tolerance;
    if (!(isLeft && isRight) && !(isTop && isBottom)) {
        return;
    }
    const Edges edges = getWindowEdges(width, height);
    const float left = isLeft && edges.left < x ? edges.left : x;
    const float top = isTop && edges.top < y ? edges.top : y;
    const float right = isRight && edges.right > x + w ? edges.right : x + w;
    const float bottom = isBottom && edges.bottom > y + h ? edges.bottom : y + h;
    x = left;
    y = top;
    w = right - left;
    h = bottom - top;
}

} // namespace widescreen
} // namespace tns
