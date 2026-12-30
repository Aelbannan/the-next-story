#pragma once

// The settings "lod_distance" and "draw_distance" for the code of the game. They only choose what is drawn, and how
// detailed: whatever moves, thinks or collides must not ask for them. With the defaults each function gives exactly
// what the game had before.

#include "tns/config.hpp"

namespace tns {
namespace draw_distance {

// From where on a simpler model is used, for a distance of the game.
constexpr float scaleLodDistance(float distance, float factor) {
    return factor > 1.0f ? distance * factor : distance;
}
inline float scaleLodDistance(float distance) { return scaleLodDistance(distance, config::getLodDistance()); }

// The far plane of what is drawn (atn::RenderManager::GetDrawCamera); the camera of the game keeps its own. No less precision of the depth buffer than it has with
// `MAX_CLIP`, which is the largest that the debug menu of the game allows, unless the game itself wants more.
constexpr float MAX_CLIP = 10000.0f;
constexpr float scaleFarClip(float clip, float factor) {
    const float scaled = factor > 1.0f ? clip * factor : clip;
    return scaled <= MAX_CLIP ? scaled : clip > MAX_CLIP ? clip : MAX_CLIP;
}
inline float scaleFarClip(float clip) { return scaleFarClip(clip, config::getDrawDistance()); }

// Of the square of a distance.
constexpr float scaleSquareDistance(float squareDistance, float factor) {
    return factor > 1.0f ? squareDistance * factor * factor : squareDistance;
}
inline float scaleSquareDistance(float squareDistance) {
    return scaleSquareDistance(squareDistance, config::getDrawDistance());
}

} // namespace draw_distance
} // namespace tns
