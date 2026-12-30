// The view that the effects over the picture get (src/tns/gfx_aurora/normalized_view.hpp).

#include "test.hpp"

#include "../src/tns/gfx_aurora/normalized_view.hpp"

using tns::host::NormalizedView;
using tns::host::ViewUniforms;

void tns_tests::testNormalizedView() {
    const NormalizedView full = {1.5f, 2.0f, -0.25f, -1.25f, 0.0f, 0.0f, 1.0f, 1.0f};
    CHECK(!full.isEmpty());
    const ViewUniforms uniforms = toUniforms(full, 1280, 720);
    CHECK(uniforms.rect[0] == 0.0f && uniforms.rect[1] == 0.0f);
    CHECK(uniforms.rect[2] == 1280.0f && uniforms.rect[3] == 720.0f);
    CHECK(uniforms.projection[0] == 1.5f && uniforms.projection[1] == 2.0f);
    CHECK(uniforms.projection[2] == -0.25f && uniforms.projection[3] == -1.25f);

    const NormalizedView part = {1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.25f, 0.5f, 0.75f};
    const ViewUniforms half = toUniforms(part, 640, 448);
    CHECK(half.rect[0] == 320.0f && half.rect[1] == 112.0f);
    CHECK(half.rect[2] == 320.0f && half.rect[3] == 336.0f);

    CHECK((NormalizedView{1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}.isEmpty()));
    CHECK((NormalizedView{1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, -1.0f}.isEmpty()));
}
