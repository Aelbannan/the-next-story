#pragma once

// Blends jagged edges by their shape: SMAA 1x by Jimenez and others, 2012 (extern/smaa). Only for the files that see
// Aurora's headers.

#include "normalized_view.hpp"

namespace tns {
namespace smaa {

// Once, after aurora_initialize.
void start();
// Once the render thread is done.
void shutdown();

// Of what the current pass has drawn so far.
void draw(const host::NormalizedView& view);

} // namespace smaa
} // namespace tns
