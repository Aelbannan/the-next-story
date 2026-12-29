#pragma once

// The scale for Aurora's frame buffer that res_scale asks for. Only needs the standard library, so that the
// tests can include it.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tns {
namespace aurora_host {

struct Size {
    uint32_t width, height;
};

// For VISetFrameBufferScale: gives a frame buffer of `multiple` times the size of the window, or of the largest
// size whose sides are not over `maxSize`. No side of the sizes may be 0.
//
// Aurora takes the scale relative to the render mode (calculate_size in extern/aurora/lib/gfx/efb.cpp). It scales
// and rounds the side of the render mode that needs less, and derives the other from that and the aspect of the
// window, which rounds again. So the limit is for the first side in whole pixels, where the second one fits too.
inline float getFrameBufferScale(Size window, Size renderMode, int multiple, uint32_t maxSize) {
    const double aspect = static_cast<double>(window.width) / window.height;
    const bool isHeightFirst = aspect >= static_cast<double>(renderMode.width) / renderMode.height;
    const double base = isHeightFirst ? renderMode.height : renderMode.width;
    const double wanted = static_cast<double>(multiple) * (isHeightFirst ? window.height : window.width);
    const double secondPerFirst = isHeightFirst ? aspect : 1.0 / aspect;

    const double limit = std::max(1.0, std::floor(maxSize / std::max(secondPerFirst, 1.0)));
    return static_cast<float>(std::min(wanted, limit) / base);
}

// The size of the frame buffer that Aurora makes from that scale: calculate_size in
// extern/aurora/lib/gfx/efb.cpp.
inline Size getFrameBufferSize(Size window, Size renderMode, float scale) {
    const auto toPixels = [](double value) { return static_cast<uint32_t>(std::max(std::round(value), 1.0)); };
    Size size = {toPixels(renderMode.width * static_cast<double>(scale)),
                 toPixels(renderMode.height * static_cast<double>(scale))};
    const double aspect = static_cast<double>(window.width) / window.height;
    if (aspect >= static_cast<double>(renderMode.width) / renderMode.height) {
        size.width = toPixels(size.height * aspect);
    } else {
        size.height = toPixels(size.width / aspect);
    }
    return size;
}

} // namespace aurora_host
} // namespace tns
