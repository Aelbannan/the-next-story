#pragma once

// The last changes to the picture of the scene, before the menus are drawn over it: glow around what is bright, colors
// and sharpening. Only for the files that see Aurora's headers.

#include "normalized_view.hpp"

namespace tns {
namespace picture_finish {

// Once, after aurora_initialize.
void start();
// Once the render thread is done.
void shutdown();

// Of what the current pass has drawn so far. Only the viewport of `view` is used.
void draw(const host::NormalizedView& view);

} // namespace picture_finish
} // namespace tns
