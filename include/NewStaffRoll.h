#pragma once
#ifndef NEWSTAFFROLL_H
#define NEWSTAFFROLL_H

#include "atn/Task.h"
#include "atn/Texture.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/static_string.h"

namespace atn {
class FadeColor;
}  // namespace atn

// sizeof 0xB0. Creator 0x8048FE88, constructor 0x80531090, destructor 0x8053121C, vtable 0x80793888.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class NewStaffRoll : public atn::Task {
public:
    // One parsed line of the staff roll CSV, sizeof 0x110. The names are descriptive.
    struct Line {
        // Values of mAlign. Names from the words of the file.
        enum { ALIGN_CENTER = 0, ALIGN_LEFT = 1, ALIGN_RIGHT = 2, ALIGN_LEFT_R = 3, ALIGN_RIGHT_L = 4 };
        // Values of mKind. Names from the words of the file.
        enum { KIND_NONE = 0, KIND_FONT = 1, KIND_COPYRIGHT = 2, KIND_BRAKE = 3, KIND_END = 4 };
        int mKind;                              // +0x00: KIND_
        float mPos;                             // +0x04
        float mFontSize;                        // +0x08
        int mAlign;                             // +0x0C: ALIGN_
        atn::static_string<128, wchar_t> mText; // +0x10
    };

    // Inlined in Event::Manager::CreateStaffRoll; the name is descriptive.
    static NewStaffRoll* SetTask(atn::Task* parent) {
        return new (MEMORY_TAG_1, "", "", 0) NewStaffRoll(parent);
    }

    explicit NewStaffRoll(atn::Task* parent);
    virtual ~NewStaffRoll();     // slot 0, 0x8053121C
    virtual bool Query();        // slot 1, 0x8053133C
    virtual void Execute();  // slot 2, 0x80531820
    virtual void Draw();         // slot 3, 0x805319C8

    void ParseFile();            // 0x80531398, name descriptive: parses the staff roll CSV
    bool IsEndReached() const;   // 0x80531E84, name descriptive: has the last line, the END mark, been reached

    float mScrollPos;               // +0x48, 0x805310CC: how far the text has moved
    float mSpeed;                   // +0x4C, debug label "Speed"
    float mBrakePos;                // +0x50, 0x805310D4: word "BRAKE" of the file
    float mStartWaitTime;           // +0x54, 0x805310D8: frames until it starts to move
    float mStopPos;                 // +0x58, 0x805310DC
    float mStopTime;                // +0x5C, 0x805310E0
    float mEndTime;                 // +0x60, 0x805310E4: frames after the end
    atn::LH_Binary mFile;           // +0x64, constructed at 0x805310E8
    atn::SimpleArray<Line> mLines;  // +0x6C, freed at 0x805312D0, elements destroyed by NewStaffRoll::Line::~Line
    int mDrawOff;                   // +0x74, debug label "DrawOff"
    atn::MindowsScopePtr mMindows;  // +0x78, destroyed at 0x805312C4
    atn::Texture mLogoTexture;  // +0x7C, constructed at 0x80531110: file "ui_logo_nm.texture"
    atn::FadeColor* mFade;           // +0xAC, 0x80531114
};

#endif  // NEWSTAFFROLL_H
