#pragma once
#ifndef ATN_D2A_VAR_H
#define ATN_D2A_VAR_H

#include "atn/Crc.h"
#include "atn/SimpleVector.h"
#include "std/basic_string.h"

namespace atn {

namespace d2a {

// Animated variables of a layout. The class names, the template arguments, GetKeyValue and the six lists with their
// order come from LastWorld_tools.rso.

// Value of a variable at one frame. The member names are descriptive.
template <typename T>
struct Key {
    int mFrame;  // +0x00
    T mValue;    // +0x04
};

// Interpolate gives the value between two keys. It is inlined in the three versions of KeyList::GetKeyValue; the name
// is descriptive. Texts are not mixed.
struct KeyFloat : public Key<float> {
    KeyFloat() {  // 0x80201DD4
        mFrame = 0;
        mValue = 0.0f;
    }

    static void Interpolate(float& value, const KeyFloat* previous, const KeyFloat* next, int frame) {
        value = 0.0f;
        if (previous != 0 && next == 0) {
            value = previous->mValue;
        } else if (previous == 0 && next != 0) {
            value = next->mValue;
        } else if (previous != 0 && next != 0) {
            float rate = (float)(frame - previous->mFrame) / (float)(next->mFrame - previous->mFrame);
            value = previous->mValue + rate * (next->mValue - previous->mValue);
        }
    }
};
struct KeyInt : public Key<int> {
    KeyInt() {  // 0x80201DC4
        mFrame = 0;
        mValue = 0;
    }

    static void Interpolate(int& value, const KeyInt* previous, const KeyInt* next, int frame) {
        value = 0;
        if (previous != 0 && next == 0) {
            value = previous->mValue;
        } else if (previous == 0 && next != 0) {
            value = next->mValue;
        } else if (previous != 0 && next != 0) {
            float rate = (float)(frame - previous->mFrame) / (float)(next->mFrame - previous->mFrame);
            value = previous->mValue + (int)(rate * (next->mValue - previous->mValue));
        }
    }
};
struct KeyWstr : public Key<std::wstring> {
    KeyWstr() {  // 0x80201DE8
        mFrame = 0;
        mValue.clear();
    }

    static void Interpolate(std::wstring& value, const KeyWstr* previous, const KeyWstr* next, int) {
        value.clear();
        if (previous != 0) {
            value = previous->mValue;
        } else if (next != 0) {
            value = next->mValue;
        }
    }
};

// Empty base class of the curves; the name and that it is one come from the debug symbols of LastWorld_tools.rso.
class IKeyList {};

// Curve of one value, sizeof 8. The keys belong to the file of the layout.
template <typename T, typename K>
class KeyList : public IKeyList {
public:
    KeyList() : mKeys(0), mSize(0) {}

    // Changes the key of that frame, if there is one. The other argument is always 1. The name is descriptive.
    void SetKeyValue(int frame, T value, int unused);  // 0x801F04FC float, 0x801F0364 int
    T GetKeyValue(int frame);  // 0x801F0544 float, 0x801F03AC int, 0x801F0758 text

    // Inlined in atn::ReadLayout; the names are descriptive.
    void SetKeys(K* keys, int size) {
        mKeys = keys;
        mSize = size;
    }
    int GetSize() const { return mSize; }
    K& GetKey(int index) { return mKeys[index]; }

private:
    K* mKeys;    // +0x00
    int mSize;   // +0x04
};

class KeyFloatList : public KeyList<float, KeyFloat> {};
class KeyIntList : public KeyList<int, KeyInt> {};
class KeyWstrList : public KeyList<std::wstring, KeyWstr> {};

class IVarBase {
public:
    IVarBase() : mCrc(0) {}

    unsigned int mCrc;  // +0x00: CRC-32 of the name
};

// N curves and their values at the current frame. LIST is the number of the list in VarManager.
template <typename T, typename K, typename List, int N, int LIST>
class VarBase : public IVarBase {
public:
    // Inlined in 0x801FEF40; the name is descriptive.
    void Update(int frame) {
        for (int i = 0; i < N; i++) {
            mValues[i] = mKeys[i].GetKeyValue(frame);
        }
    }

    // Value of one curve. Weak in the game for texts (0x800A4450); the name is descriptive.
    T GetValue(int frame, int index) { return mKeys[index].GetKeyValue(frame); }

    List mKeys[N];  // +0x04
    T mValues[N];
};

struct VarFloat : public VarBase<float, KeyFloat, KeyFloatList, 1, 0> {};               // sizeof 0x10
struct VarPos : public VarBase<float, KeyFloat, KeyFloatList, 5, 1> {};                 // sizeof 0x40: x, y, w, h, z
struct VarUv : public VarBase<float, KeyFloat, KeyFloatList, 4, 2> {};                  // sizeof 0x34: u, v, w, h
struct VarColor : public VarBase<float, KeyFloat, KeyFloatList, 4, 3> {};               // sizeof 0x34: a, r, g, b
// sizeof 0x18
struct VarString : public VarBase<std::wstring, KeyWstr, KeyWstrList, 1, 4> {
    VarString() {}

    // Changes the key of that frame, if there is one. index is the number of the curve.
    void SetKeyValue(int frame, std::wstring value, int index, int unused) {  // 0x801F25E0, name descriptive
        mKeys[index].SetKeyValue(frame, value, unused);
    }
};
struct VarInt : public VarBase<int, KeyInt, KeyIntList, 1, 5> {};                       // sizeof 0x10

// Numbers of the variables of a layout file, argument of d2a::VarManager::Reserve. The name is descriptive.
struct VarCounts {
    unsigned int mFloats;     // +0x00
    unsigned int mPositions;  // +0x04
    unsigned int mUvs;        // +0x08
    unsigned int mColors;     // +0x0C
    unsigned int mStrings;    // +0x10
    unsigned int mInts;       // +0x14
};

// sizeof 0x48. Names inside a layout are stored as the CRC-32 of the text.
class VarManager {
public:
    VarManager();                               // 0x801FDE94
    ~VarManager();                              // 0x801FDEE4
    void Reserve(VarCounts* counts);  // 0x801FE090, name descriptive: reserves the memory of the lists

    // Take a variable out of its list.
    void RemoveVariable(VarFloat* variable);  // 0x801FE89C, name descriptive
    void RemoveVariable(VarPos* variable);  // 0x801FE91C, name descriptive
    void RemoveVariable(VarUv* variable);   // 0x801FE99C, name descriptive
    void RemoveVariable(VarColor* variable);  // 0x801FEA1C, name descriptive
    void RemoveVariable(VarString* variable);  // 0x801FEA9C, name descriptive
    void RemoveVariable(VarInt* variable);  // 0x801FEB1C, name descriptive

    VarFloat* GetVariableFloat(const char* name);    // 0x801FEB9C, searches mFloats
    VarPos* GetVariablePos(const char* name);        // 0x801FEC08, searches mPositions
    VarString* GetVariableString(const char* name);  // 0x801FEC74, name descriptive

    // The index selects a component: x or y, or r, g, b, a. Unknown names are ignored.
    void SetVariableFloatCrc(unsigned int crc, float value);             // 0x801FECE0
    void SetVariablePosCrc(unsigned int crc, float value, int index);    // 0x801FED24
    void SetVariableUvCrc(unsigned int crc, float value, int index);     // 0x801FED70
    void SetVariableColorCrc(unsigned int crc, float value, int index);  // 0x801FEDBC
    void SetVariableStringCrc(unsigned int crc, const wchar_t* text);    // 0x801FEE08
    void SetVariableIntCrc(unsigned int crc, int value);                 // 0x801FEEFC
    void Update(int frame);  // 0x801FEF40, name descriptive: evaluates the curves of the variables

    // Inlined everywhere; the names are descriptive.
    void SetVariableFloat(const char* name, float value) { SetVariableFloatCrc(atn::crc32(name), value); }
    void SetVariablePos(const char* name, float value, int index) {
        SetVariablePosCrc(atn::crc32(name), value, index);
    }
    void SetVariableUv(const char* name, float value, int index) { SetVariableUvCrc(atn::crc32(name), value, index); }
    void SetVariableColor(const char* name, float value, int index) {
        SetVariableColorCrc(atn::crc32(name), value, index);
    }
    void SetVariableInt(const char* name, int value) { SetVariableIntCrc(atn::crc32(name), value); }
    void SetVariableString(const char* name, const wchar_t* text) {
        SetVariableStringCrc(atn::crc32(name), text);
    }

    // Inlined in the parts (0x801EC784, 0x801F9860, 0x801F275C); the names are descriptive.
    void AddVariable(VarFloat* variable) { mFloats.push_back(variable); }
    void AddVariable(VarPos* variable) { mPositions.push_back(variable); }
    void AddVariable(VarUv* variable) { mUvs.push_back(variable); }
    void AddVariable(VarColor* variable) { mColors.push_back(variable); }
    void AddVariable(VarString* variable) { mStrings.push_back(variable); }
    void AddVariable(VarInt* variable) { mInts.push_back(variable); }

private:
    SimpleVector<VarFloat*> mFloats;    // +0x00
    SimpleVector<VarPos*> mPositions;   // +0x0C, searched by d2a::VarManager::SetVariablePosCrc
    SimpleVector<VarUv*> mUvs;          // +0x18, searched by d2a::VarManager::SetVariableUvCrc
    SimpleVector<VarColor*> mColors;    // +0x24, searched by d2a::VarManager::SetVariableColorCrc
    SimpleVector<VarString*> mStrings;  // +0x30, searched by 0x801FEC74 and 0x801FEE08
    SimpleVector<VarInt*> mInts;        // +0x3C
};

}  // namespace d2a

}  // namespace atn

#endif  // ATN_D2A_VAR_H
