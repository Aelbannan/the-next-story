#ifndef ATN_FADECOLOR_H
#define ATN_FADECOLOR_H

#include "atn/FadeCommon.h"

namespace atn {

// sizeof 0x80 (0x8006A278).
// Member names without a source in their comment are descriptive.
class FadeColor : public FadeCommon {
public:
    FadeColor(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd)
        : FadeCommon(parent, duration, colorStart, colorEnd), mDrawOnTop(0) {}
    virtual ~FadeColor();
    virtual void Draw();

    // Creates the task; the parameters are those of FadeCapture::SetTask. The name is descriptive.
    static FadeColor* SetTask(Task* parent, int duration, unsigned int colorStart,
                              unsigned int colorEnd);  // 0x8006A250

    int mDrawOnTop;  // +0x78, 0; if it is set, it is drawn in LAYER_DEBUG
    int mUnk7C;  // +0x7C, not set by FadeColor::SetTask, never used
};

} // namespace atn

#endif // ATN_FADECOLOR_H
