#pragma once
#ifndef ATN_POSTFXMANAGER_H
#define ATN_POSTFXMANAGER_H

#include "atn/LinearAllocator.h"
#include "atn/PostFxBloom.h"
#include "atn/PostFxColorMatrix.h"
#include "atn/PostFxDamage.h"
#include "atn/PostFxDof.h"
#include "atn/PostFxGamma.h"
#include "atn/PostFxGodRay.h"
#include "atn/PostFxMotionBlur.h"
#include "atn/PostFxRain.h"
#include "atn/Task.h"

namespace atn {

// Owns the effects that change the finished picture, sizeof 0x780 (0x800A8FF0).
// The type information (0x80778C88) says that the base class is not public.
// Member names without a source in their comment are descriptive.
class PostFxManager : private Task {
public:
    static PostFxManager* GetInstance();  // 0x804ABF20, name descriptive
    // 0x800A8FF0, name descriptive: creates atn::PostFxManager::instance_
    static PostFxManager* CreateInstance(Task* parent);

    static PostFxManager* instance_;  // 0x8087EF8C, name descriptive as in the sister classes

    PostFxManager(Task* parent);  // inlined in PostFxManager::CreateInstance
    virtual ~PostFxManager();     // 0x800A9450
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    void AddEffects();  // 0x800A9558, name descriptive: adds the effects that are enabled to the layers
    // 0x800A96AC, name descriptive: temporary buffer for a texture. All of them are freed at once.
    unsigned char* AllocTextureBuffer(int width, int height, int format);
    void ClearBuffers();  // 0x800A9788, name descriptive: frees the temporary buffers
    void EndBuffers();    // 0x800A9794, name descriptive: the same behind an effect, updates sMaxUsedSize before
    void Reset();        // 0x800A97C4, name descriptive: called by the camp menu

    PostFxMotionBlur* GetMotionBlur() { return &mMotionBlur; }

    // Weak at 0x804ABF14, the code of ClearBuffers again, for the users outside of the layer; name descriptive.
    void FreeBuffers() { mAllocator.Clear(); }

    LinearAllocator mAllocator;      // +0x048: temporary buffers
    PostFxBloom mBloom;              // +0x058
    PostFxDof mDof;                  // +0x09C
    PostFxMotionBlur mMotionBlur;    // +0x118
    PostFxColorMatrix mColorMatrix;  // +0x1C8
    PostFxGodRay mGodRay;            // +0x2C4
    PostFxDamage mDamage;            // +0x33C
    PostFxRain mRain;                // +0x340
    PostFxGamma mGamma;              // +0x428
    int mLayer;  // +0x778: layer of the bloom and of the color matrix, set to 17 in Event::Dialog::Start, 14 in End
    int mUnk77C;  // +0x77C: not set by the constructor, never used
};

}  // namespace atn

namespace atn {

// Weak function at 0x804ABF20; the name is descriptive.
inline PostFxManager* PostFxManager::GetInstance() { return instance_; }

}  // namespace atn

#endif  // ATN_POSTFXMANAGER_H
