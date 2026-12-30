#pragma once
#ifndef ATN_PICTUREMOTION_H
#define ATN_PICTUREMOTION_H

namespace atn {

class RenderManager;
class Sphere;
class AABB;

// Not in the game: what is drawn between two updates with the setting "frame_rate" (tns/frame_rate.hpp). It keeps where
// the camera, the models, the effects and the 2D shapes were with the last update. For an additional picture it puts them on
// their way to where the lists of the RenderManager have them now, and then puts them back.
//
// Rain, lights, the heads of the dialogs and the model on the map keep their 30 steps a second.
class PictureMotion {
public:
    // With the lists of a new update. False if nothing may be drawn before it: after a cut, for a movie, or if there is
    // no update before it.
    static bool Begin(RenderManager* render);
    // Puts everything on its way, from 0 to 1.
    static void Apply(RenderManager* render, float rate);
    // Puts everything back, also what drawing has changed.
    static void Restore(RenderManager* render);
    // Remembers the update, before it is drawn itself.
    static void Record(RenderManager* render);
    // Forgets everything. Free of cost if there is nothing.
    static void Clear();

    // Whether the last picture showed the place. An object that has just left the view is still drawn on its way out.
    static bool WasInView(const Sphere& sphere);
    static bool WasInView(const AABB& box);
};

}  // namespace atn

#endif  // ATN_PICTUREMOTION_H
