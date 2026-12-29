#ifndef ATN_FADECOMMON_H
#define ATN_FADECOMMON_H

#include "atn/Task.h"

namespace atn {

// Common base of the screen fades, sizeof 0x78. The class name is in the RTTI at 0x80777BB8; the constructor is
// inline (0x8006A250, 0x8006A5A8). Per-frame update at 0x8006A0F4. The member names are descriptive.
class FadeCommon : public Task {
public:
    FadeCommon(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd)
        : Task(parent), mActive(0), mTime(0), mStep(1), mDuration(duration), mStart(0), mHold(0), mPauseAtEnd(0),
          mFreezeAtEnd(0), mDeleteAtEnd(0), mColorStart(colorStart), mColorEnd(colorEnd), mDepth(-100.0f) {}
    virtual ~FadeCommon();                         // slot 0, 0x8006A09C
    virtual bool Query() { return true; }          // slot 1, 0x8006A944
    virtual void Execute() { UpdateFade(); }       // slot 2, 0x8006A940
    virtual void Draw() {}                         // slot 3, 0x8006A94C

    void UpdateFade();        // 0x8006A0F4, name descriptive, advances the time
    int IsEnd() const;        // 0x8006A204, name descriptive, is it over

    // The color at this time. Inlined in FadeColor::Draw and FadeCapture::Draw, the name is descriptive.
    unsigned int GetColor() const {
        if (mTime < mStart) {
            return mColorStart;
        }
        if (mTime >= mDuration + mStart) {
            return mColorEnd;
        }
        float rate = (float)(mTime - mStart) / (float)mDuration;
        unsigned int color = 0;
        unsigned int end = mColorEnd;
        unsigned int start = mColorStart;
        for (int shift = 24; shift >= 0; shift -= 8) {
            color <<= 8;
            color |= (unsigned int)((1.0f - rate) * (start >> shift & 0xFF) + rate * (end >> shift & 0xFF));
        }
        return color;
    }
    // Does the picture appear or vanish: compares the alpha values. Inlined in GameSoundControl::Execute,
    // the names are descriptive.
    bool IsFadeIn() const { return mColorStart >> 24 > mColorEnd >> 24; }
    bool IsFadeOut() const { return !IsFadeIn(); }
    void SetActive(int active) { mActive = active; }
    void SetTime(int time) { mTime = time; }
    void SetDuration(int duration) { mDuration = duration; }
    void SetStart(int start) { mStart = start; }
    void SetPauseAtEnd(int pauseAtEnd) { mPauseAtEnd = pauseAtEnd; }
    void SetDeleteAtEnd(int deleteAtEnd) { mDeleteAtEnd = deleteAtEnd; }
    void SetColorStart(unsigned int colorStart) { mColorStart = colorStart; }
    void SetColorEnd(unsigned int colorEnd) { mColorEnd = colorEnd; }
    void SetDepth(float depth) { mDepth = depth; }
    void SetHold(int hold) { mHold = hold; }  // 0x804D6370
    int GetHold() const { return mHold; }  // 0x804D6380

    int mActive;               // +0x48, 0 = finished or not started: nothing is drawn
    int mTime;                 // +0x4C, frames since the start, plus mStep per frame
    int mStep;                 // +0x50, 1; a negative step runs the fade backwards
    int mDuration;             // +0x54, frames from mColorStart to mColorEnd
    int mStart;                // +0x58, frames before the fade starts
    int mHold;                 // +0x5C, frames to stay after the end
    int mPauseAtEnd;           // +0x60, pauses the task at the end
    int mFreezeAtEnd;          // +0x64, freezes the task at the end
    int mDeleteAtEnd;          // +0x68, deletes the task at the end
    unsigned int mColorStart;  // +0x6C, ARGB
    unsigned int mColorEnd;    // +0x70, ARGB
    float mDepth;              // +0x74, z of the rectangle
};

} // namespace atn

#endif // ATN_FADECOMMON_H
