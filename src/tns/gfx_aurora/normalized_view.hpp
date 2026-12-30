#pragma once

#include <cstdint>

namespace tns {
namespace host {

// The view that the depth buffer was drawn with.
struct NormalizedView {
    float scaleX, scaleY;          // [0][0] and [1][1] of its GX perspective projection
    float depthScale, depthOffset; // [2][2] and [2][3]
    float x, y, width, height;     // of the viewport, from 0 to 1 of the frame buffer

    bool isEmpty() const { return !(width > 0.0f && height > 0.0f); }
};

// The same for shaders, as the first of their uniforms.
struct ViewUniforms {
    float rect[4]; // the viewport: x, y, width and height in pixels of the frame buffer
    float projection[4];
};

inline ViewUniforms toUniforms(const NormalizedView& view, uint32_t width, uint32_t height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    return {{view.x * w, view.y * h, view.width * w, view.height * h},
            {view.scaleX, view.scaleY, view.depthScale, view.depthOffset}};
}

} // namespace host
} // namespace tns
