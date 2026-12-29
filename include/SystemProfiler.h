#pragma once
#ifndef SYSTEMPROFILER_H
#define SYSTEMPROFILER_H

#include <revolution/os/OSTime.h>

// Times of the parts of a frame and the used memory, sizeof 0x98. Created by InitSystem, the parts are measured by main
// and GameTask. The type name is descriptive.
// The names of the members are descriptive, unless a comment says something else.
class SystemProfiler {
public:
    // One part, sizeof 0x18.
    struct Record {
        Record() {
            mStart = mEnd = 0;
            mTime = 0;
        }
        // Inlined in main (0x80479C04) and 0x80366E54, the names are descriptive.
        void Start() { mStart = OSGetTime(); }
        void End() {
            mEnd = OSGetTime();
            s64 time = mEnd - mStart;
            mTime = time;
        }
        double GetMicroSeconds() const { return OS_TICKS_TO_USEC(static_cast<u32>(mTime)); }

        s64 mStart;  // +0x00
        s64 mEnd;    // +0x08
        s64 mTime;   // +0x10
    };

    SystemProfiler();           // 0x805A6B58
    // The start of the game, inlined in GameTask::Query and GameTask::Execute; the names are descriptive.
    void StartLoad() { mLoad.Start(); }
    void EndLoad() { mLoad.End(); }
    void fn_805A6BD8();         // 0x805A6BD8, empty; called at the start of a frame
    void CalcTimes();           // 0x805A6BDC, name descriptive: converts the times, called at the end of a frame
    float GetFps() const;       // 0x805A6D14, name descriptive: frames in one second

    Record mFrame;               // +0x00, the whole frame
    Record mTask;                // +0x18
    Record mDraw;                // +0x30, the drawing (callbacks 0x80479998 and 0x804799CC)
    Record mSound;               // +0x48
    Record mLoad;                // +0x60, the start of the game (GameTask::Query)
    float mFrameTime;            // +0x78, mFrame in microseconds
    float mTaskTime;             // +0x7C, mTask
    float mDrawTime;             // +0x80, mDraw
    float mSoundTime;            // +0x84, mSound
    unsigned int mMem1Used;      // +0x88, used bytes of MEM1
    unsigned int mMem2Used;      // +0x8C, used bytes of MEM2
    unsigned int mOverflowUsed;  // +0x90, used bytes of the spare heap
    int mUnk94;                  // +0x94, never used
};

extern SystemProfiler* gSystemProfiler;

#endif  // SYSTEMPROFILER_H
