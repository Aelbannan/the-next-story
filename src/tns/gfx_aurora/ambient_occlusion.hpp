#pragma once

// Screen-space ambient occlusion, from nothing but the depth buffer. Only for the files that see
// Aurora's headers.

#include "normalized_view.hpp"

#include <aurora/gfx.hpp>

namespace tns {
namespace ambient_occlusion {

// Once, after aurora_initialize.
void start();
// Once the render thread is done.
void shutdown();

// Darkens what the current pass has drawn so far, of which `scene` has the depth buffer.
void draw(const host::NormalizedView& view, const aurora::gfx::ResolvedTargets& scene);

} // namespace ambient_occlusion
} // namespace tns
