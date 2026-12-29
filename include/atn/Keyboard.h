#pragma once
#ifndef ATN_KEYBOARD_H
#define ATN_KEYBOARD_H

namespace atn {

// USB keyboard for debugging, instance pointer 0x8087EEF0. The names of the class, KeyState, CheckKeyState, On and
// Press are in LastWorld_tools.rso; that mPress belongs to Press is inferred from the actions that it starts once.
class Keyboard {
public:
    enum Port { PORT_0 = 0, PORT_MAX = 4 };

    // sizeof 0x1A.
    struct KeyState {
        unsigned char mValid;       // +0x00, one bit per element of mKey
        unsigned char mUnk01[9];    // +0x01, never used
        unsigned short mKey[8];     // +0x0A
    };

    static Keyboard* Order() { return instance_; }  // 0x802A49BC, name in LastWorld_tools.rso, assigned by elimination

    // 0x802A4968
    bool Press(Port port, unsigned short key) const {
        bool result = false;
        if (mActive != 0) {
            if (CheckKeyState(mPress[port], key) != 0) {
                result = true;
            }
        }
        return result;
    }
    // Inlined in GameTask::EndTutorial and MP::IsKeyboardOn: is the key held.
    bool On(Port port, unsigned short key) const {
        bool result = false;
        if (mActive != 0) {
            if (CheckKeyState(mOn[port], key) != 0) {
                result = true;
            }
        }
        return result;
    }
    // The same for mRepeat, inlined in AIManager::Draw; the name is descriptive.
    bool Repeat(Port port, unsigned short key) const {
        bool result = false;
        if (mActive != 0) {
            if (CheckKeyState(mRepeat[port], key) != 0) {
                result = true;
            }
        }
        return result;
    }
    int CheckKeyState(const KeyState& state, unsigned short key) const;  // 0x8007708C

    static Keyboard* instance_;  // 0x8087EEF0

    KeyState mOn[2];                // +0x000, held; only the first is used (0x804D00DC), the number follows from the
                                    // offset of mPress
    KeyState mPress[PORT_MAX];      // +0x034
    KeyState mRepeat[PORT_MAX];     // +0x09C, name descriptive, used by the debug menu (0x80088E58)
    // +0x104, never used. The load of mActive in Press, which is const, shows that the class has a mutable member; that
    // it is in this part is a guess.
    mutable unsigned char mUnk104[0xC8C];  // never used
    int mActive;                    // +0xD90
};

}  // namespace atn

#endif  // ATN_KEYBOARD_H
