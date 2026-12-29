#pragma once
#ifndef ATN_ERRORMESSAGE_H
#define ATN_ERRORMESSAGE_H

#include "atn/static_string.h"
#include "atn/static_vector.h"

namespace atn {

// Messages drawn on the screen if Config::mDrawErrorMessage is set, sizeof 0x2204.
class ErrorMessage {
public:
    // sizeof 0x88. The type name is in LastWorld_tools.rso.
    struct MessageInfo {
        static_string<128, char> mText;  // +0x00
        int mTime;                       // +0x80, frames until it goes away
        unsigned int mColor;             // +0x84, ARGB
    };

    static void Create();  // 0x800696C8, name descriptive: creates the instance

    // Red, for 300 frames. All users report errors.
    void AddError(const char* text);      // 0x800697D8
    void AddLoadError(const char* name);  // 0x800698DC, called by LoadCore::SetState(4) with the name of the file
    void AddMessage(const char* text);    // 0x80069D48: the same in cyan
    // 0x80069E50, name descriptive, called every frame: draws the messages and removes the old ones
    void Update(int isDraw);

    static ErrorMessage* Order() { return instance_; }  // name in LastWorld_tools.rso, assigned by elimination
    static ErrorMessage* instance_;  // 0x8087EEB8

    static_vector<MessageInfo, 64> mMessages;  // +0x00
};

}  // namespace atn

#endif  // ATN_ERRORMESSAGE_H
