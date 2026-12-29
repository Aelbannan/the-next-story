#pragma once
#ifndef COSTUMEEDITPARAM_H
#define COSTUMEEDITPARAM_H

#include "atn/Color.h"
#include "atn/static_string.h"

// What the player has changed on one piece of armor, sizeof 0x2C8. The names of the three types are in
// LastWorld_tools.rso (__ct__9Protector..., GetProtectorEditParam__9InventoryFi); member names are descriptive.
struct CostumeEditParam {
    // Colour of one line of db::CostumeEditInfo::mColors, sizeof 0x14.
    struct ColorEditParam {
        // Inlined in MP::PlayerInfo::PlayerInfo, like the next one.
        ColorEditParam() : mColorNo(-1), mEffectNo(0), mColor(-1.0f, 1.0f, 1.0f, -1.0f) {}

        short mColorNo;     // +0x00, number of the palette; negative: the colour of the file
        short mEffectNo;    // +0x02, db::ColorPalette::mNo
        atn::Color mColor;  // +0x04
    };

    CostumeEditParam() : mOptions(-1), mUnk284(0) {}

    // Inlined in CosEditProtector::ExecPartsSelect; the name is descriptive.
    void ToggleOption(int no) {
        unsigned int mask = 1 << no;
        if ((mOptions & mask) == mask) {
            mOptions &= ~mask;
        } else {
            mOptions |= mask;
        }
    }

    unsigned int mOptions;        // +0x000, one bit for every option part that is visible, -1
    ColorEditParam mColors[32];   // +0x004
    int mUnk284;                  // +0x284, 0, only set by the constructor
    atn::static_string<32, wchar_t> mName;  // +0x288
};

// The same with its place in the inventory, sizeof 0x2D4.
class CostumeEditParamSet {
public:
    CostumeEditParamSet();   // 0x803BB3C0
    ~CostumeEditParamSet() {}  // 0x80119ECC, weak

    int mUnk000;              // +0x000, -1, only set by the constructor
    int mUnk004;              // +0x004, -1, only set by the constructor
    int mUnk008;              // +0x008, -1, only set by the constructor
    CostumeEditParam mParam;  // +0x00C
};

// The colours of the clothes of one member, or a saved set of them: eight numbers of the palette and eight more
// numbers. sizeof 0x40; db 0x8020C000 has the first values. The name is in LastWorld_tools.rso, whose debug symbols
// have it behind CostumeEditParamSet and before the type of Inventory::mUnappraisedItems.
struct CostumeEditParamEx {
    CostumeEditParamEx() {
        for (int i = 0; i < 8; i++) {
            mColorNos[i] = -1;
        }
        memset(mUnk20, 0, sizeof(mUnk20));
    }

    int mColorNos[8];
    int mUnk20[8];  // never read
};

#endif  // COSTUMEEDITPARAM_H
