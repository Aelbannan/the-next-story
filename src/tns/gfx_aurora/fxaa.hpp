#pragma once

// Blends jagged edges by the brightness around each pixel: fast approximate anti-aliasing. Only for the files that see Aurora's
// headers.

#include "normalized_view.hpp"

namespace tns {
namespace fxaa {

// Once, after aurora_initialize.
void start();
// Once the render thread is done.
void shutdown();

// Of what the current pass has drawn so far.
void draw(const host::NormalizedView& view);

} // namespace fxaa
} // namespace tns
