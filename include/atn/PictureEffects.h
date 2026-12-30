#pragma once
#ifndef ATN_PICTUREEFFECTS_H
#define ATN_PICTUREEFFECTS_H

// Effects that the Wii version does not have, for the 3D world but not for the menus over it. The host has them and
// decides by the settings of the player: while they are off, these functions draw nothing and change no state.
namespace atn {

class Camera;

typedef void (*PictureEffectFn)(const Camera& camera);
typedef void (*SetSmoothLightingFn)(bool smooth);
typedef void (*FinishViewFn)(int player);

// Set by the host's GX. Without one there are no effects. All of them work on what the frame buffer has so far.
inline PictureEffectFn gHostDrawAmbientOcclusion = nullptr;  // with the depth of everything that is not transparent
inline PictureEffectFn gHostAntiAlias = nullptr;
inline PictureEffectFn gHostFinishPicture = nullptr;  // glow, sharpening and colors
inline SetSmoothLightingFn gHostSetSmoothLighting = nullptr;

// For a split screen: the frame buffer has the whole picture of player 0 or 1. After that of player 1 it gets both,
// each in its part.
inline FinishViewFn gHostFinishView = nullptr;

inline void DrawPictureEffect(PictureEffectFn effect, const Camera& camera) {
    if (effect != nullptr) {
        effect(camera);
    }
}

// Whether the next draws may be lit for each pixel instead of each vertex.
inline void SetSmoothLighting(bool smooth) {
    if (gHostSetSmoothLighting != nullptr) {
        gHostSetSmoothLighting(smooth);
    }
}

}  // namespace atn

#endif  // ATN_PICTUREEFFECTS_H
