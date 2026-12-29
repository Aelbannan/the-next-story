#pragma once
#ifndef LOGMESSAGETASK_H
#define LOGMESSAGETASK_H

#include "atn/Task.h"
#include "atn/ptr_string.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

// sizeof 0x958. Creator 0x80478714 with the constructor inlined in it, destructor 0x8047882C, vtable 0x80790028.
// The name LogMessage is from LastWorld_tools.rso.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members without another source are descriptive.
class LogMessageTask : public atn::Task {
public:
    // sizeof 0x90, constructor 0x804787CC, destructor 0x804787EC.
    struct LogMessage {
        // Bits of mFlags. Names descriptive.
        enum {
            FLAG_BLINK = 1,  // blinks red with a sound; without it: one flash in sNewColor
            FLAG_NO_REPEAT = 2  // not twice in a row
        };
        LogMessage() : mFrame(0), mColor(-1), mFlags(0), mUnk8C(0) {}  // 0x804787CC

        // Inlined in LogMessageTask::AddMessage; the name is descriptive.
        bool IsSameText(const wchar_t* text) const {
            return atn::ptr_string_base<wchar_t, 0>(atn::static_string<64, wchar_t>(text).c_str()) == mText.c_str();
        }

        int mFrame;                          // +0x00, 0x804788E8: frames since the message was added
        atn::static_string<64, wchar_t> mText;   // +0x04
        unsigned int mColor;                 // +0x84, 0x8047897C: color of the text
        unsigned int mFlags;                 // +0x88, 0x80478988: bit flags, see above
        int mUnk8C;                          // +0x8C, 0x80478990, only set by the constructor
    };

    explicit LogMessageTask(atn::Task* parent);
    virtual ~LogMessageTask();   // slot 0, 0x8047882C
    virtual bool Query();        // slot 1, 0x804788B4
    virtual void Execute();  // slot 2, 0x804788BC
    virtual void Draw();         // slot 3, 0x80478A70

    static LogMessageTask* SetTask(atn::Task* parent);  // 0x80478714
    void AddMessage(const wchar_t* text, int color, unsigned int flags, int level);  // 0x8047961C, name descriptive

    static LogMessageTask* instance_;  // 0x8087F528

    atn::static_vector<LogMessage, 16> mMessages;  // +0x48, count and elements of 0x90 bytes: the messages
    float mAlpha;                               // +0x94C, 0x804787A4: 1 shown to 0 hidden
    int mFrame;                                 // +0x950, 0x804787A8: frames since the last message
    unsigned char mUnk954[0x4];                 // +0x954, never used
};

#endif  // LOGMESSAGETASK_H
