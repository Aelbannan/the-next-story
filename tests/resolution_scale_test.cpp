// The size of the frame buffer that res_scale leads to (src/tns/gfx_aurora/resolution_scale.hpp).

#include "test.hpp"

#include "../src/tns/gfx_aurora/resolution_scale.hpp"

using tns::aurora_host::getFrameBufferScale;
using tns::aurora_host::Size;

namespace {

uint32_t extent(double value) { return static_cast<uint32_t>(std::max(std::round(value), 1.0)); }

// As calculate_size in extern/aurora/lib/gfx/efb.cpp
Size getFrameBufferSize(Size window, Size base, float scale) {
    Size size = {extent(base.width * static_cast<double>(scale)), extent(base.height * static_cast<double>(scale))};
    const double aspect = static_cast<double>(window.width) / window.height;
    if (aspect >= static_cast<double>(base.width) / base.height) {
        size.width = extent(size.height * aspect);
    } else {
        size.height = extent(size.width / aspect);
    }
    return size;
}

const Size MODE = {640, 448};

bool gives(Size window, int multiple, uint32_t maxSize, Size expected) {
    const Size size = getFrameBufferSize(window, MODE, getFrameBufferScale(window, MODE, multiple, maxSize));
    return size.width == expected.width && size.height == expected.height;
}

} // namespace

void tns_tests::testResolutionScale() {
    // Exact multiples of the window
    CHECK(gives({1280, 720}, 2, 16384, {2560, 1440}));
    CHECK(gives({1280, 720}, 3, 16384, {3840, 2160}));
    CHECK(gives({3840, 2160}, 4, 16384, {15360, 8640}));
    CHECK(gives({720, 1280}, 2, 16384, {1440, 2560}));
    CHECK(gives({800, 600}, 4, 16384, {3200, 2400}));

    // Up to the limit of the device
    CHECK(gives({1280, 720}, 4, 4096, {4096, 2304}));
    CHECK(gives({3840, 2160}, 4, 8192, {8192, 4608}));

    // Never over it, whatever the window's aspect is, and not far below it
    int overshoots = 0;
    int undershoots = 0;
    for (uint32_t maxSize : {4096u, 8192u, 16384u}) {
        for (Size mode : {Size{640, 448}, Size{640, 480}, Size{608, 456}}) {
            for (uint32_t width = 200; width < maxSize; width += 37) {
                for (uint32_t height = 200; height < maxSize; height += 41) {
                    const Size window = {width, height};
                    const Size size =
                        getFrameBufferSize(window, mode, getFrameBufferScale(window, mode, 4, maxSize));
                    const uint32_t side = std::max(size.width, size.height);
                    const uint32_t wanted = std::min(maxSize, 4 * std::max(width, height));
                    // A pixel of the shorter side is worth this many of the longer one
                    const uint32_t step = std::max(width, height) / std::min(width, height) + 1;
                    overshoots += side > maxSize;
                    undershoots += side + step < wanted;
                }
            }
        }
    }
    CHECK(overshoots == 0);
    CHECK(undershoots == 0);
}
