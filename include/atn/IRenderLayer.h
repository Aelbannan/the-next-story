#pragma once
#ifndef ATN_IRENDERLAYER_H
#define ATN_IRENDERLAYER_H

#include "atn/MindowsFolder.h"

namespace atn {

class IRender;

// Entry of the per-layer lists built by RenderManager::AddRender (0x800BDB58). The name is in LastWorld_tools.rso,
// assigned by elimination next to DeferredMeshCommand and ResolveCommand.
struct RenderCommand {
    IRender* mRender;   // +0x00, may be null
    float mDepth;       // +0x04
    RenderCommand* mNext;  // +0x08
    // +0x0C, never used by the game. Of the port: RenderManager::VIEW_, for whom it is drawn while the screen is split.
    int mViews;
};

// Base of the 20 layers created by the RenderManager constructor (0x800BC874), sizeof 0x14 (allocations of Layer2D).
// RenderManager (0x800BE81C) skips a layer when mEnabled is 0, then calls slots 5, 3, 4 and 6 in this order.
// Member names without a source in their comment are descriptive.
class IRenderLayer {
public:
    IRenderLayer(const char* name, int passMask, int flagMask)
        : mEnabled(1), mName(name), mPassMask(passMask), mFlagMask(flagMask) {}
    virtual ~IRenderLayer() {}
    // slot 1 0x800B320C: adds a check box to the "Layers" debug folder
    virtual void AddMindows(MindowsFolder* folder) { folder->AddBool(mName, &mEnabled, 0, 0); }
    // The names of slots 2 to 6 are descriptive.
    virtual void Prepare(RenderCommand* list) = 0;  // slot 2: called for every layer before the first one is drawn
    virtual void Render(RenderCommand* list) = 0;  // slot 3: draws the list
    virtual void RenderDeferred(RenderCommand* list) {}  // slot 4 0x800B3208: second pass over the list
    virtual void Begin() = 0;                   // slot 5: sets the render states up before slot 3
    virtual void End() = 0;                     // slot 6: clean-up after slot 4

    // Inlined in MapTask::ReadMapFile, LoadAreaFromFlags and SaveAreaToFlags; the names are descriptive.
    void SetEnabled(int enabled) { mEnabled = enabled; }
    int IsEnabled() const { return mEnabled; }
    unsigned int GetPassMask() const { return mPassMask; }  // 0x804ABEF8, flags; unsigned as in ModelDraw::DrawMesh
    void SetPassMask(int value) { mPassMask = value; }  // 0x804ABF00
    int GetFlagMask() const { return mFlagMask; }  // inlined in ModelDraw::DrawMesh

protected:
    int mEnabled;       // +0x04
    const char* mName;  // +0x08
    int mPassMask;      // +0x0C, -1 for most layers
    int mFlagMask;      // +0x10, -1 for most layers
};

}  // namespace atn

#endif  // ATN_IRENDERLAYER_H
