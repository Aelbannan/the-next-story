#pragma once
#ifndef ATN_RENDERLISTS_H
#define ATN_RENDERLISTS_H

#include "atn/IRenderLayer.h"
#include "atn/RenderManager.h"

// The memory of the host, see tns/sys/host_alloc.hpp
#include "../../src/tns/sys/host_alloc.hpp"

namespace atn {

// Not in the game: a copy of what the RenderManager is going to draw. Drawing changes the lists, so whoever draws them
// more than once needs one (PictureMotion and RenderManager::DrawViews).
struct RenderLists {
    void Save(const RenderManager* render);
    // Without LAYER_COMPOSITE: the textures that are put together for the update are ready after the first time.
    void Restore(RenderManager* render);

    tns::HostVector<char> mCommands;
    tns::HostVector<char> mShapeCommands;
    RenderCommand* mLists[RenderManager::LAYER_NUM];
    int mListSizes[RenderManager::LAYER_NUM];
    int mReflectionEnabled;
    int mHelperLayer;
    int mEffectDrawGroup;
};

}  // namespace atn

#endif  // ATN_RENDERLISTS_H
