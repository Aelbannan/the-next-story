#ifndef ATN_FADECAPTURE_H
#define ATN_FADECAPTURE_H

#include "atn/FadeCommon.h"
#include "atn/Texture.h"

namespace atn {

// sizeof 0xB0 (0x8006A5DC). SetTask is in LastWorld_tools.rso.
// Member names without a source in their comment are descriptive.
class FadeCapture : public FadeCommon {
public:
    // With isOwnBuffer the texture gets a buffer of its own in the size of the screen,
    // else the one for all screen copies.
    FadeCapture(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd, int isOwnBuffer);
    virtual ~FadeCapture();
    virtual bool Query();
    virtual void Draw();

    static FadeCapture* SetTask(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd,
                                int isOwnBuffer);  // 0x8006A5A8
    void CaptureScreen();  // 0x8006A900, name in LastWorld_tools.rso: captures the screen
    void SetLayer(int value) { mLayer = value; }               // inlined in 0x8051F7D4, name descriptive

    // Public: GameTask sets it (0x8036E430).
    int mLayer;           // +0x78, 0xE
    Texture mTexture;     // +0x7C
    int mIsCaptured;      // +0xAC, 0
};

} // namespace atn

#endif // ATN_FADECAPTURE_H
