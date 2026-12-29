#pragma once
#ifndef ATN_VIDEO_H
#define ATN_VIDEO_H

#include "atn/IRender.h"
#include "atn/Vector2.h"

namespace atn {

// Base of the movie players; the name is that of the type information 0x80779948. Its vtable is not in the game, only
// VideoTHP is derived from it, so the split of the members follows from the constructor 0x800DCA70: these are set
// before the vtable of VideoTHP.
// Member names without a source in their comment are descriptive.
class Video : public IRender {
public:
    // Values of mState; the names are descriptive.
    enum State {
        STATE_CLOSED = 0,
        STATE_STOP = 1,   // stops in the next Render
        STATE_READY = 2,  // open, nothing is drawn
        STATE_START = 3,  // starts in the next Render
        STATE_PLAY = 4,
        STATE_PAUSE = 5,  // the current frame is drawn
    };

    // Values of mLayout: how the picture is placed (0x800DCE20); the names are descriptive.
    enum Layout {
        LAYOUT_LETTERBOX = 0,  // over the whole width, with bars above and below
        LAYOUT_CENTER = 1,     // in its own size around mPosition
        LAYOUT_FIT = 2,        // 32 lines smaller on each side unless the screen is wide
        LAYOUT_FULL = 3,       // the full height
    };

    Video() : mLayout(0), mState(0), mLoop(0), mDepth(0.0f), mPosition(0.0f, 0.0f), mEnded(0) {}

    // The names of the slots are descriptive.
    virtual void Open() = 0;                            // opens the movie
    virtual void Close() = 0;                           // closes it
    virtual void DrawRegister() = 0;                    // queues it for drawing
    virtual float GetFrameRate() = 0;                   // frames per second
    virtual int GetFrame() = 0;                         // current frame
    virtual int GetFrameNum() = 0;                      // number of frames
    virtual int GetVolume() = 0;                        // volume
    virtual void SetVolume(int frame, float volume) = 0;  // sets the volume over that many frames

    int mLayout;        // +0x04: Layout
    int mState;         // +0x08: State
    int mLoop;          // +0x0C: 1 to loop
    float mDepth;       // +0x10
    Vector2 mPosition;  // +0x14: center on the screen (TutorialTask::StartPage), name descriptive
    int mEnded;         // +0x1C: 1 once the last frame was reached
};

}  // namespace atn

#endif  // ATN_VIDEO_H
