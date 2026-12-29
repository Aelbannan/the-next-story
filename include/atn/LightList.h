#pragma once
#ifndef ATN_LIGHTLIST_H
#define ATN_LIGHTLIST_H

#include "atn/Light.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace atn {

class Scene;

// The lights that are used for an object, sizeof 0x24, sorted by the distance. The name is descriptive.
struct NearLights {
    NearLights();  // 0x80079ECC

    // 0x80079EFC, name descriptive: adds one if there is room or it is nearer
    void Add(const Light* light, float distance);

    int mCount;               // +0x00
    const Light* mLights[4];  // +0x04
    float mDistances[4];      // +0x14: distances, 1e16 if there is none
};

// Lights that are added to those of the scene, sizeof 0xC (0x8007A100). The name is descriptive.
class LightList {
public:
    static LightList* instance_;  // 0x8087EEF8, name descriptive as in the sister classes

    static void CreateInstance();  // 0x8007A100, name descriptive: creates atn::LightList::instance_

    // Inlined in Event::Manager::AddPointLight; the name is descriptive.
    void Add(Light light) { mLights.push_back(light); }

    void Remove(int index);  // 0x8007A154, name descriptive: removes one
    // Lights of the list for an object or for all. Both take the first four; the arguments are not used.
    NearLights FindNearLights(Vector3 center, float radius, const Scene* scene);  // 0x8007A36C, name descriptive
    NearLights FindNearLights();                                               // 0x8007A41C, name descriptive
    void DrawDebug();  // 0x8007A4CC, name descriptive: draws them for the debug menu

    std::vector<Light> mLights;  // +0x00
};

}  // namespace atn

#endif  // ATN_LIGHTLIST_H
