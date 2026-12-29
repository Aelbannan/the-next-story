#pragma once
#ifndef ATN_ITEXTURECOMPOSITOR_H
#define ATN_ITEXTURECOMPOSITOR_H

#include "atn/CompositedTextureHandle.h"

namespace atn {

class Color;

// Interface of the texture compositors. It has RTTI but no vtable of its own in the game; the slots are those of
// CompositeIntensityTintMulti, their names are descriptive where no name is known.
class ITextureCompositor {
public:
    ITextureCompositor() : mHasStarted(0) {}
    virtual ~ITextureCompositor() {}
    virtual int IsLoading() = 0;           // slot 1
    virtual int IsComposited() = 0;        // slot 2
    virtual void Composite() = 0;          // slot 3
    virtual Color* GetColor(int index) = 0;  // slot 4

    // Inlined in ModelBase::AddTextureOverride and IsLoading; the names are descriptive.
    int HasStarted() const { return mHasStarted; }

    CompositedTextureHandle mResult;  // +0x04, read directly at 0x80095750
    int mHasStarted;                  // +0x08: set by Composite; IsComposited tells whether it is done
};

}  // namespace atn

#endif  // ATN_ITEXTURECOMPOSITOR_H
